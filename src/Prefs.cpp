#define WIN32_LEAN_AND_MEAN
#include "Prefs.h"
#include "UI.h"
#include <windows.h>
#include <fstream>
#include <sstream>
#include <filesystem>
#include "json11.hpp"
#include <shobjidl.h>
#include <ShlGuid.h>

Prefs prefs;

unsigned Prefs::SaveTick()
{
    return prefs.g_saveTick.load(std::memory_order_relaxed);
}

std::wstring Prefs::Widen(const std::string& utf8)
{
    if (utf8.empty()) return std::wstring();

    int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), &w[0], n);
    return w;
}

std::string Prefs::Narrow(const std::wstring& wide)
{
    if (wide.empty()) return std::string();

    int n = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), &s[0], n, nullptr, nullptr);
    return s;
}

std::wstring Prefs::AppDir()
{
    wchar_t path[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring w(path);
    size_t slash = w.find_last_of(L"\\/");

    return (slash == std::wstring::npos) ? std::wstring() : w.substr(0, slash + 1);
}

static std::wstring PrefsPath()
{
    return prefs.AppDir() + L"preferences.json";
}

static std::string ReadFileUtf8(const std::wstring& path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return std::string();

    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

template<typename T>
void Prefs::SetPref(std::string pField, std::string atCategory, const T& newValue, bool silentWrite)
{
    std::string text = ReadFileUtf8(PrefsPath());
    std::string err;
    json11::Json existing = text.empty() ? json11::Json() : json11::Json::parse(text, err);

    json11::Json::object root = existing.is_object() ? existing.object_items() : json11::Json::object();

    if (!atCategory.empty())
    {
        json11::Json::object inner = root[atCategory].is_object() ? root[atCategory].object_items() : json11::Json::object();
        inner[pField] = newValue;
        root[atCategory] = inner;
    }
    else
    {
        root[pField] = newValue;
    }

    std::ofstream f(PrefsPath(), std::ios::binary | std::ios::trunc);
    if (f)
    {
        f << json11::Json(root).dump();

        if (!silentWrite)
        {
            prefs.g_saveTick.fetch_add(1, std::memory_order_relaxed);
        }
    }
}
template void Prefs::SetPref<int>(std::string, std::string, const int&, bool);
template void Prefs::SetPref<bool>(std::string, std::string, const bool&, bool);
template void Prefs::SetPref<float>(std::string, std::string, const float&, bool);
template void Prefs::SetPref<double>(std::string, std::string, const double&, bool);
template void Prefs::SetPref<std::string>(std::string, std::string, const std::string&, bool);

std::string Prefs::GetPrefString(std::string pField, std::string indexedCategory)
{
    std::string text = ReadFileUtf8(PrefsPath());
    if (text.empty()) return std::string();

    std::string err;
    json11::Json j = json11::Json::parse(text, err);
    if (!err.empty()) return std::string();

    json11::Json v = indexedCategory.empty() ? j[pField] : j[indexedCategory][pField];
    if (v.is_null()) return "";
    return v.string_value();
}

bool Prefs::GetPrefBool(std::string pField, std::string indexedCategory, bool bDefault)
{
    std::string text = ReadFileUtf8(PrefsPath());
    if (text.empty()) return bDefault;
    std::string err;
    json11::Json j = json11::Json::parse(text, err);
    if (!err.empty()) return bDefault;

    json11::Json v = indexedCategory.empty() ? j[pField] : j[indexedCategory][pField];
    if (v.is_null()) return bDefault;
    return v.bool_value();
}

float Prefs::GetPrefFloat(std::string pField, std::string indexedCategory, float fDefault)
{
    std::string text = ReadFileUtf8(PrefsPath());
    if (text.empty()) return fDefault;

    std::string err;
    json11::Json j = json11::Json::parse(text, err);
    if (!err.empty()) return fDefault;

    json11::Json v = indexedCategory.empty() ? j[pField] : j[indexedCategory][pField];
    if (v.is_null()) return fDefault;
    return v.number_value();
}

void Prefs::SetExePath(std::string pathField, const std::string& path)
{
    // Load-modify-write so any other fields already in preferences.json survive.
    std::string text = ReadFileUtf8(PrefsPath());
    std::string err;
    json11::Json existing = text.empty() ? json11::Json() : json11::Json::parse(text, err);

    json11::Json::object root = existing.is_object() ? existing.object_items() : json11::Json::object();
    json11::Json::object wrapper = root["wrapper"].is_object() ? root["wrapper"].object_items() : json11::Json::object();
    wrapper[pathField] = path;
    root["wrapper"] = wrapper;

    std::ofstream f(PrefsPath(), std::ios::binary | std::ios::trunc);
    if (f)
    {
        f << json11::Json(root).dump();
        g_saveTick.fetch_add(1, std::memory_order_relaxed);
    }
}

std::string Prefs::GetDisplayName()
{
    std::string text = ReadFileUtf8(PrefsPath());
    if (text.empty()) return "Player";

    std::string err;
    json11::Json j = json11::Json::parse(text, err);
    if (!err.empty()) return "Player";

    std::string name = j["identity"]["displayName"].string_value();
    return name.empty() ? "Player" : name;
}

void Prefs::SetDisplayName(const std::string& name)
{
    std::string text = ReadFileUtf8(PrefsPath());
    std::string err;
    json11::Json existing = text.empty() ? json11::Json() : json11::Json::parse(text, err);

    json11::Json::object root = existing.is_object() ? existing.object_items() : json11::Json::object();
    json11::Json::object identity = root["identity"].is_object() ? root["identity"].object_items() : json11::Json::object();
    identity["displayName"] = name;
    root["identity"] = identity;

    std::ofstream f(PrefsPath(), std::ios::binary | std::ios::trunc);
    if (f)
    {
        f << json11::Json(root).dump();
        g_saveTick.fetch_add(1, std::memory_order_relaxed);
    }
}

std::string Prefs::GetProfileImagePath()
{
    std::string text = ReadFileUtf8(PrefsPath());
    if (text.empty()) return std::string();
    std::string err;
    json11::Json j = json11::Json::parse(text, err);
    if (!err.empty()) return std::string();

    // Stored relative to the app dir for portability
    std::string v = j["wrapper"]["profileImagePath"].string_value();
    if (v.empty()) return v;

    return Narrow(AppDir()) + v;
}

void Prefs::SetProfileImagePath(const std::string& path)
{
    std::string text = ReadFileUtf8(PrefsPath());
    std::string err;
    json11::Json existing = text.empty() ? json11::Json() : json11::Json::parse(text, err);

    json11::Json::object root = existing.is_object() ? existing.object_items() : json11::Json::object();
    json11::Json::object wrapper = root["wrapper"].is_object() ? root["wrapper"].object_items() : json11::Json::object();

    // Store relative to the app dir when the file lives inside it
    std::string base = Narrow(AppDir());
    std::string rel = (!path.empty() && path.size() >= base.size() && _strnicmp(path.c_str(), base.c_str(), (int)base.size()) == 0) ? path.substr(base.size()) : path;
    wrapper["profileImagePath"] = rel;
    root["wrapper"] = wrapper;

    std::ofstream f(PrefsPath(), std::ios::binary | std::ios::trunc);
    if (f)
    {
        f << json11::Json(root).dump();
        g_saveTick.fetch_add(1, std::memory_order_relaxed);
    }
}

std::string Prefs::GetDefaultWorldId()
{
    std::string text = ReadFileUtf8(PrefsPath());
    if (text.empty()) return std::string();
    std::string err;
    json11::Json j = json11::Json::parse(text, err);
    if (!err.empty()) return std::string();

    return j["defaultWorldId"].string_value();
}

void Prefs::SetDefaultWorldId(const std::string& id)
{
    // Load-modify-write preserving every other field (the backend may concurrently write userOptions), then replace so the file never tears
    std::string text = ReadFileUtf8(PrefsPath());
    std::string err;
    json11::Json existing = text.empty() ? json11::Json() : json11::Json::parse(text, err);

    json11::Json::object root = existing.is_object() ? existing.object_items() : json11::Json::object();
    root["defaultWorldId"] = id;

    std::wstring path = PrefsPath();
    std::wstring tmp = path + L".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return;
        f << json11::Json(root).dump();
    }

    if (MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        g_saveTick.fetch_add(1, std::memory_order_relaxed);
    }
}

std::vector<std::string> Prefs::GetOculusLibraryPaths()
{
    std::vector<std::string> out;
    std::string text = ReadFileUtf8(PrefsPath());
    if (text.empty()) return out;

    std::string err;
    json11::Json j = json11::Json::parse(text, err);
    if (!err.empty()) return out;

    for (const auto& item : j["wrapper"]["oculusLibraryPaths"].array_items())
    {
        if (item.is_string() && !item.string_value().empty())
        {
            out.push_back(item.string_value());
        }
    }

    return out;
}

void Prefs::SetOculusLibraryPaths(const std::vector<std::string>& paths)
{
    // Load-modify-write so every other field (identity, userOptions, ...) survives.
    std::string text = ReadFileUtf8(PrefsPath());
    std::string err;
    json11::Json existing = text.empty() ? json11::Json() : json11::Json::parse(text, err);

    json11::Json::object root = existing.is_object() ? existing.object_items() : json11::Json::object();
    json11::Json::object wrapper = root["wrapper"].is_object() ? root["wrapper"].object_items() : json11::Json::object();

    json11::Json::array arr;
    for (const auto& p : paths)
    {
        if (!p.empty())
        {
            arr.push_back(p);
        }
    }
            
    wrapper["oculusLibraryPaths"] = arr;
    root["wrapper"] = wrapper;

    std::ofstream f(PrefsPath(), std::ios::binary | std::ios::trunc);
    if (f)
    {
        f << json11::Json(root).dump();
        g_saveTick.fetch_add(1, std::memory_order_relaxed);
    }
}

Prefs::SetCaptureFlags Prefs::GetCaptureFlags()
{
    std::string text = ReadFileUtf8(PrefsPath());
    if (text.empty()) return SetCaptureFlags();

    std::string err;
    json11::Json j = json11::Json::parse(text, err);
    if (!err.empty()) return SetCaptureFlags();

    SetCaptureFlags flags =
    {
        j["wrapper"]["flagOafCapture"].bool_value(),
        j["wrapper"]["flagVertsCapture"].bool_value(),
        j["wrapper"]["flagGraphqlCapture"].bool_value(),
    };

    return flags;
}

static HRESULT createShortcut(LPCWSTR workingDir, LPCWSTR exePath, LPCWSTR shorcutPath, LPCWSTR description)
{
    HRESULT hres;
    IShellLink* psl;
    hres = CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLink, (LPVOID*)&psl);
    if (SUCCEEDED(hres))
    {
        IPersistFile* ppf;
        psl->SetPath(exePath);
        psl->SetDescription(description);
        psl->SetWorkingDirectory(workingDir);
        psl->SetArguments(L"-startupLaunch");
        hres = psl->QueryInterface(IID_IPersistFile, (LPVOID*)&ppf);
        if (SUCCEEDED(hres))
        {
            hres = ppf->Save(shorcutPath, TRUE);
            ppf->Release();
        }
        psl->Release();
    }
    return hres;
}

// Create the user startup shortcut
bool Prefs::SetStartupShortcut(bool enabled)
{
    wchar_t appDataPath[MAX_PATH] = {};
    DWORD appDataLen = GetEnvironmentVariableW(L"APPDATA", appDataPath, MAX_PATH);
    if (appDataLen == 0 || appDataLen >= MAX_PATH)
    {
        return false;
    }

    std::wstring linkPath = std::wstring(appDataPath) + L"\\Microsoft\\Windows\\Start Menu\\Programs\\Startup\\HomeRemitted.lnk";

    if (!enabled)
    {
        BOOL deleted = DeleteFileW(linkPath.c_str());
        return deleted != FALSE || GetLastError() == ERROR_FILE_NOT_FOUND;
    }

    wchar_t exePath[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) == 0)
    {
        return false;
    }

    std::wstring workingDir(exePath);
    size_t slash = workingDir.find_last_of(L"\\/");
    if (slash != std::wstring::npos)
    {
        workingDir.resize(slash);
    }

    HRESULT initHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HRESULT hr = createShortcut(workingDir.c_str(), exePath, linkPath.c_str(), L"Oculus Home Remitted");

    if (initHr == S_OK || initHr == S_FALSE)
    {
        CoUninitialize();
    }

    return SUCCEEDED(hr);
}

void Prefs::SeedDefaultsIfMissing()
{
    // Do not clobber an existing file (preserves user edits and the backend's userOptions writes)
    std::ifstream existing(PrefsPath(), std::ios::binary);
    if (existing.good()) return;

    existing.close();

    json11::Json::object wrapper;
    wrapper["home2ExePath"] = std::string();
    wrapper["profileImagePath"] = std::string();

    wrapper["flagOafCapture"] = false;
    wrapper["flagVertsCapture"] = false;
    wrapper["flagGraphqlCapture"] = false;
    wrapper["launchWithRevive"] = false;
    wrapper["autoLaunchEnabled"] = false;
    wrapper["autoLaunchGracePeriodS"] = 10.0f;
    wrapper["loadSteamVRApps"] = false;

    json11::Json::object identity;
    identity["userId"] = std::string("111111111111111");
    identity["oculusId"] = std::string("Player");
    identity["displayName"] = std::string("Player");

    // Scrubbed default user_options. All values are JSON strings. The backend round-trips this block via world_login and set_user_options.
    json11::Json::object userOptions{
        {"TeleportDirection", std::string("0")},
        {"ShowPlayArea", std::string("true")},
        {"AutoGrouping", std::string("false")},
        {"SnappingOn", std::string("true")},
        {"volume_music", std::string("1.000000")},
        {"ShowOverlay", std::string("false")},
        {"HandsSharePrefs", std::string("true")},
        {"TranslationSpeed", std::string("1.000000")},
        {"SnapTurnAngle", std::string("45.000000")},
        {"SmoothTurnSpeed", std::string("1.000000")},
        {"LeftMovementMode", std::string("Teleport")},
        {"LeftTurnAroundEnabled", std::string("false")},
        {"LeftTurningMode", std::string("SnapTurning")},
        {"LeftForwardMode", std::string("HeadForward")},
        {"RightMovementMode", std::string("Teleport")},
        {"RightTurnAroundEnabled", std::string("false")},
        {"RightTurningMode", std::string("SnapTurning")},
        {"RightForwardMode", std::string("HeadForward")},
        {"SafetyBubbleEnabled", std::string("false")},
        {"ShowExampleHomes", std::string("false")},
    };

    json11::Json::object root;
    root["wrapper"] = wrapper;
    root["identity"] = identity;
    root["userOptions"] = userOptions;
    root["defaultWorldId"] = std::string();
    root["loadRandomHome"] = false;

    std::ofstream f(PrefsPath(), std::ios::binary | std::ios::trunc);
    if (f) f << json11::Json(root).dump();
}

