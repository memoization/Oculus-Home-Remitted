#pragma once
#include <string>
#include <vector>
#include <atomic>

class Prefs
{
public:
    const std::wstring kDefaultHomeProcessW = L"Home2-Win64-Shipping.exe";
    std::wstring configuredHomeProcessW = kDefaultHomeProcessW;

    // preferences.json: the file lives beside the exe and carries app settings. {home2ExePath,profileImagePath}, identity.{userId,oculusId,displayName}, and the
    // user_options block which is backend owned. Every write op does load-modify-write so it preserves fields it does not own

    struct SetCaptureFlags
    {
        bool flagOafCapture;
        bool flagVertsCapture;
        bool flagGraphqlCapture;
        bool flagGkRewrite;
    };

    // Directory of the running exe
    std::wstring AppDir();
    void SetExePath(std::string pathField, const std::string& path);

    template<typename T>
    void SetPref(std::string pField, std::string atCategory, const T& newValue, bool silentWrite = false);
    std::string GetPrefString(std::string pField, std::string indexedCategory);
    float GetPrefFloat(std::string pField, std::string indexedCategory, float fDefault);
    bool GetPrefBool(std::string pField, std::string indexedCategory, bool bDefault);

    std::string GetDisplayName();
    void SetDisplayName(const std::string& name);
    std::string GetProfileImagePath();
    void SetProfileImagePath(const std::string& path);

    std::string GetDefaultWorldId();
    void SetDefaultWorldId(const std::string& id);

    // User configured Oculus library roots for the Apps Library page. The default CoreData location is always scanned in addition to these. Stored at frontend.oculusLibraryPaths as array of strings
    std::vector<std::string> GetOculusLibraryPaths();
    void SetOculusLibraryPaths(const std::vector<std::string>& paths);

    bool SetStartupShortcut(bool enabled);

    // Writes the full settings schema if preferences.json does not yet exist
    void SeedDefaultsIfMissing();

    SetCaptureFlags GetCaptureFlags();
    unsigned SaveTick();

    std::wstring Widen(const std::string& utf8);
    std::string Narrow(const std::wstring& wide);
    
    // Bumped after every successful settings write. SaveTick exposes it so the UI can flash a saved toast on change.
    std::atomic<unsigned> g_saveTick{ 0 };
};

extern Prefs prefs;