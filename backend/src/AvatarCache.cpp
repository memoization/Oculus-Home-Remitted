#include "Probe.h"
#include "BackendLogger.h"
#include "MinHook.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>

// Point libovravatar's asset cache at the store\avatar-assets folder
//
// The Avatar SDK builds its cache dir once at load, from GetTempPath() then "Oculus\Avatars", and reads each asset there by file id.
// Hook the Win32 path calls and rewrite any path that runs through "Oculus\Avatars" to "store\avatar-assets"
namespace home2backend {

    // Absolute store\avatar-assets with no trailing slash
    static std::wstring GRedirDirW;

    typedef HANDLE (WINAPI* CreateFileWFn)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
    typedef DWORD  (WINAPI* GetFileAttrWFn)(LPCWSTR);
    typedef BOOL   (WINAPI* GetFileAttrExWFn)(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
    typedef HANDLE (WINAPI* FindFirstExWFn)(LPCWSTR, FINDEX_INFO_LEVELS, LPVOID, FINDEX_SEARCH_OPS, LPVOID, DWORD);
    typedef BOOL   (WINAPI* CreateDirWFn)(LPCWSTR, LPSECURITY_ATTRIBUTES);

    static CreateFileWFn    GOrigCreateFileW = nullptr;
    static GetFileAttrWFn   GOrigGetFileAttrW = nullptr;
    static GetFileAttrExWFn GOrigGetFileAttrExW = nullptr;
    static FindFirstExWFn   GOrigFindFirstExW = nullptr;
    static CreateDirWFn     GOrigCreateDirW = nullptr;

    static volatile long GRedirLogged = 0;

    static wchar_t LowerW(wchar_t c)
    {
        if (c >= L'A' && c <= L'Z') return static_cast<wchar_t>(c - L'A' + L'a');
        return c;
    }

    // Search for the "Oculus\Avatars" segment
    static size_t FindCacheSeg(const wchar_t* path)
    {
        static const wchar_t seg[] = L"oculus\\avatars";
        const size_t segLen = (sizeof(seg) / sizeof(wchar_t)) - 1;

        if (!path) return std::wstring::npos;
        size_t len = wcslen(path);
        if (len < segLen) return std::wstring::npos;

        for (size_t i = 0; i + segLen <= len; ++i)
        {
            size_t j = 0;
            for (; j < segLen; ++j)
            {
                if (LowerW(path[i + j]) != seg[j]) break;
            }
            if (j == segLen) return i;
        }
        return std::wstring::npos;
    }

    // If path runs through "Oculus\Avatars", rebuild it under the store keeping the tail
    // The tail is "\<leaf>" for a file or empty for the cache dir itself
    static bool RewriteCachePath(const wchar_t* path, std::wstring& out)
    {
        if (GRedirDirW.empty()) return false;

        size_t at = FindCacheSeg(path);
        if (at == std::wstring::npos) return false;

        const size_t segLen = 14; // length of "Oculus\Avatars"
        out = GRedirDirW;
        out += (path + at + segLen);
        return true;
    }

    static HANDLE WINAPI HookCreateFileW(LPCWSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD flags, HANDLE tmpl)
    {
        // Skip any calls to write
        bool writing = (access & (GENERIC_WRITE | FILE_APPEND_DATA)) != 0;

        std::wstring r;
        if (!writing && RewriteCachePath(name, r))
        {
            if (InterlockedIncrement(&GRedirLogged) <= 12)
            {
                LogLine(std::string("avatarcache: CreateFileW") + " redirected to " + NarrowUtf8(r));
            }

            return GOrigCreateFileW(r.c_str(), access, share, sa, disp, flags, tmpl);
        }
        return GOrigCreateFileW(name, access, share, sa, disp, flags, tmpl);
    }

    static DWORD WINAPI HookGetFileAttributesW(LPCWSTR name)
    {
        std::wstring r;
        if (RewriteCachePath(name, r)) return GOrigGetFileAttrW(r.c_str());
        return GOrigGetFileAttrW(name);
    }

    static BOOL WINAPI HookGetFileAttributesExW(LPCWSTR name, GET_FILEEX_INFO_LEVELS level, LPVOID info)
    {
        std::wstring r;
        if (RewriteCachePath(name, r)) return GOrigGetFileAttrExW(r.c_str(), level, info);
        return GOrigGetFileAttrExW(name, level, info);
    }

    static HANDLE WINAPI HookFindFirstFileExW(LPCWSTR name, FINDEX_INFO_LEVELS level, LPVOID data, FINDEX_SEARCH_OPS op, LPVOID filter, DWORD flags)
    {
        std::wstring r;
        if (RewriteCachePath(name, r)) return GOrigFindFirstExW(r.c_str(), level, data, op, filter, flags);
        return GOrigFindFirstExW(name, level, data, op, filter, flags);
    }

    static BOOL WINAPI HookCreateDirectoryW(LPCWSTR name, LPSECURITY_ATTRIBUTES sa)
    {
        // Send the SDK's cache dir creation at the store
        std::wstring r;
        if (RewriteCachePath(name, r)) return GOrigCreateDirW(r.c_str(), sa);
        return GOrigCreateDirW(name, sa);
    }

    static bool HookExport(HMODULE mod, const char* name, void* detour, void** orig)
    {
        void* target = reinterpret_cast<void*>(GetProcAddress(mod, name));
        if (!target)
        {
            LogLine(std::string("avatarcache: export not found, ") + name);
            return false;
        }

        if (MH_CreateHook(target, detour, orig) != MH_OK || MH_EnableHook(target) != MH_OK)
        {
            LogLine(std::string("avatarcache: hook failed, ") + name);
            return false;
        }
        return true;
    }

    void InstallAvatarCacheRedirect(const std::wstring& assetsDir)
    {
        // Resolve to an absolute path with no trailing slash so a rebuilt path is cleaner
        wchar_t absBuf[MAX_PATH] = { 0 };
        if (GetFullPathNameW(assetsDir.c_str(), MAX_PATH, absBuf, nullptr) == 0)
        {
            LogLine("avatarcache: could not resolve avatar-assets path, cache redirect skipped");
            return;
        }

        std::wstring target(absBuf);
        while (!target.empty() && (target.back() == L'\\' || target.back() == L'/'))
        {
            target.pop_back();
        }

        DWORD ta = GetFileAttributesW(target.c_str());
        if (ta == INVALID_FILE_ATTRIBUTES || !(ta & FILE_ATTRIBUTE_DIRECTORY))
        {
            LogLine("avatarcache: store\\avatar-assets missing at " + NarrowUtf8(target) + ", cache redirect skipped");
            return;
        }

        GRedirDirW = target;

        // Hook the file layer the SDK's reads pass through.
        // kernelbase holds the real implementations that kernel32 and the api-set forwarders resolve to
        HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
        if (!kb) kb = GetModuleHandleW(L"kernel32.dll");
        if (!kb)
        {
            LogLine("avatarcache: kernelbase/kernel32 not found, cache redirect skipped");
            return;
        }

        int pass = 0;
        pass += HookExport(kb, "CreateFileW", reinterpret_cast<void*>(&HookCreateFileW), reinterpret_cast<void**>(&GOrigCreateFileW)) ? 1 : 0;
        pass += HookExport(kb, "GetFileAttributesW", reinterpret_cast<void*>(&HookGetFileAttributesW), reinterpret_cast<void**>(&GOrigGetFileAttrW)) ? 1 : 0;
        pass += HookExport(kb, "GetFileAttributesExW", reinterpret_cast<void*>(&HookGetFileAttributesExW), reinterpret_cast<void**>(&GOrigGetFileAttrExW)) ? 1 : 0;
        pass += HookExport(kb, "FindFirstFileExW", reinterpret_cast<void*>(&HookFindFirstFileExW), reinterpret_cast<void**>(&GOrigFindFirstExW)) ? 1 : 0;
        pass += HookExport(kb, "CreateDirectoryW", reinterpret_cast<void*>(&HookCreateDirectoryW), reinterpret_cast<void**>(&GOrigCreateDirW)) ? 1 : 0;

        LogLine("avatarcache: file layer redirect armed, Oculus\\Avatars reads now resolve to " + NarrowUtf8(target) + " (" + std::to_string(pass) + " of 5 hooks)");
    }

}
