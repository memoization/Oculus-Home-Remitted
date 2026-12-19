#ifndef IMGUI_DEFINE_MATH_OPERATORS
#define IMGUI_DEFINE_MATH_OPERATORS
#endif

#define GLFW_EXPOSE_NATIVE_WIN32

#pragma once
#include <imgui.h>
#include "imgui_internal.h"
#include <picopng.h>
#include "misc/cpp/imgui_stdlib.h"
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#include <atomic>
#include <thread>
#include <future>
#include <chrono>
#include <windows.h>
#include <fstream>
#include <functional>
#include <map>
#include <vector>
#include <cstdint>
#include "TexLoader.h"
#include "BroadcastSource.h"
#include "Worlds.h"
#include "FetchWorlds.h"
#include "AppLibraries.h"
#include "Prefs.h"

struct ImScalers
{
    void Set(float s) { scale = s; }

    ImVec2 Vec2(float x, float y) const { return ImVec2(x * scale, y * scale); }
    ImVec2 Vec2(float size) const { return ImVec2(size * scale, size * scale); }

    // Scale a single float
    float F(float v) const { return v * scale; }

    float scale = 1.0f;
};

enum class PageType
{
    Profile,
    Worlds,
    ScreenSources,
    AppsLibrary,
    AppAchievements,
    UserContent,
    Settings
};

struct UIConst
{
    const ImVec4 GreyButtonFill = ImVec4(0.212f, 0.220f, 0.220f, 1);
    const ImVec4 GreyButtonHover = GreyButtonFill;
    const ImVec4 GreyButtonClick = ImVec4(0.14f, 0.14f, 0.14f, 1);
    const ImVec4 GreyButtonText = ImVec4(1, 1, 1, 1);

    const ImVec4 LiteGreyButtonFill = ImVec4(0.27f, 0.28f, 0.28f, 1.0f);
    const ImVec4 LiteGreyButtonHover = LiteGreyButtonFill;
    const ImVec4 LiteGreyButtonClick = ImVec4(0.33f, 0.34f, 0.34f, 1.0f);
    const ImVec4 LiteGreyButtonText = ImVec4(1, 1, 1, 1);

    const ImVec4 TextboxFill = ImVec4(0.212f, 0.220f, 0.220f, 1);
    const ImVec4 TextboxActive = ImVec4(0.501f, 0.317f, 1.78f, 1);
    const ImVec4 TextboxText = ImVec4(0.47f, 0.494f, 0.505f, 1);

    const ImVec4 SubText = ImVec4(0.47f, 0.494f, 0.505f, 1);
    const ImVec4 WarnText = ImVec4(0.98f, 0.76f, 0.22f, 1.0f);
    const ImVec4 ErrorText = ImVec4(1, 0, 0, 1);
    const ImVec4 SuccessText = ImVec4(0.42f, 0.85f, 0.42f, 1.0f);

    const ImVec4 CheckboxFill = ImVec4(0.27f, 0.28f, 0.28f, 1.0f);
    const ImVec4 CheckboxHover = CheckboxFill;
    const ImVec4 CheckboxClick = ImVec4(0.33f, 0.34f, 0.34f, 1.0f);
    const ImVec4 CheckboxIcon = ImVec4(1, 1, 1, 1);

    const ImVec4 ListItemHover = ImVec4(0.27f, 0.28f, 0.28f, 1.0f);
    const ImVec4 ListItemActive = ImVec4(0.33f, 0.34f, 0.34f, 1.0f);
    const ImVec4 ListItemHeader = ImVec4(0.30f, 0.31f, 0.31f, 1.0f);

    // Sidebar-navigation palette
    const ImVec4 SidebarFill = ImVec4(0.110f, 0.122f, 0.125f, 1);
    const ImVec4 LetterboxFill = ImVec4(0.122f, 0.129f, 0.137f, 1);
    const ImVec4 SourceListFill = ImVec4(0.212f, 0.220f, 0.220f, 1);
    const ImVec4 WorldCardFill = ImVec4(0.153f, 0.165f, 0.169f, 1);
    const ImVec4 NavItemActive = ImVec4(0.180f, 0.180f, 0.216f, 1);
    const ImVec4 NavItemHover = ImVec4(0.180f, 0.180f, 0.216f, 1);
    const ImVec4 LaunchButtonFill = ImVec4(0.204f, 0.451f, 0.965f, 1);
    const ImVec4 LaunchButtonHover = ImVec4(0.204f, 0.451f, 0.965f, 1);
    const ImVec4 LaunchButtonClick = ImVec4(0.153f, 0.353f, 0.800f, 1);
    const ImVec4 ContentOverlay = ImVec4(0.047f, 0.047f, 0.063f, 0.55f);
    const int SidebarWidth = 220;

    const int WindowWidth = 1100;
    const int WindowHeight = 663;
    const float SliderPadThickness = 4;
    const float CheckboxScale = 1.4f;

    const int PageContentPadding = 26;
    const int ContentWindowPaddingX = 28;

    const std::string FontPath = "fonts/segoeui.ttf";
};

inline UIConst UIConsts;

struct Env
{
    PageType currentPage = PageType::Profile;
    std::string nextPopup;
    std::string noticeMessage;
    ImVec2 lastWinScale;
    bool doBuildFonts = false;
    uint64_t lastDPIUpdate = 0;

    bool editingWorldName = false;
    bool worldNameInputChanged = false;
    std::string pendingNewWorldName = "";
    int selectedWorld = 0;
    int selectedProfilePreset = -1;// staging selection for profile presets
    std::wstring selectedProfilePath = L"";// staging selection for profile icon browse
    int sourceKind = 0; // Screen Sources single-select: 0 = monitor, 1 = app
    uint64_t selectedSourceId = 0;// chosen HMONITOR/HWND (selection truth, survives list refresh)
};

struct SettingsToggle
{
    std::string id;
    std::string name;
    std::string desc;
    std::function<bool()> get;
    std::function<void(bool)> set;
};

struct SettingsCategory
{
    std::string title;
    std::string id;
    std::vector<SettingsToggle> items;
};

// One selectable Screen-Sources row: a stable handle id & the display label. Both the Monitors and Apps columns build a vector of these from the enumerated sources.
struct SourceRowVM
{
    uint64_t id;
    const char* label;
};

struct UI
{
    GLFWwindow* window = nullptr;
    ImFont* font = nullptr;
    ImFont* fontHeader = nullptr;
    ImFont* fontTitle = nullptr;

    void Create();
    void Run();
    void Shutdown();
    void LoadFonts();
    ImVec2 UpdateScale();
    bool BringForeground(bool foregroundExternal);
    Env* GetEnv();

    void DrawSidebar();
    void DrawContent();
    bool NavItem(const char* label, const std::string& iconPath, PageType page);

    void DoProfile();
    void LoadProfileImage();
    void ApplyProfilePak(); // build icon profile .pak override from the current profile.png
    void DoWorlds();
    void DoScreens();
    void DoApps();
    void DoAchievements();
    void DoImports();
    void DoSettings();
    void RefreshSources();
    void SourceColumn(const char* title, int kind, const std::vector<SourceRowVM>& items, ImVec2 size, int entryTextWidth);
    bool SourceRow(const char* label, bool selected, int textWidth);
    void DoPopups(Env& rs);
    void LoadPreferences();

    void DoSetExecutable(const wchar_t* defaultDir);
    void DoSetRevive();
    void ExportSelectedHome(); // save-as a .ochome for the selected home
    void ImportHomeFromFile(); // pick a .ochome and extract it into store\worlds
    void RebuildAppsLibrary(); // re-scan library roots into store\apps-library.json, refreshes appsFoundCount
    bool BrowseForFolder(std::string& outPath); // shell folder picker, true if the user chose a folder
    bool ExitOldProcess();

    std::atomic<bool> keepAlive;
    std::atomic<bool> inactive;
    bool startHidden = false; // Start while hidden in the system tray
    bool startHome = false; // Start home at init
    int pushedStyles = 0;
    std::string profileName = "Player";
    std::string profileImagePath; // abs path to the user's profile.png (from prefs), "" means default
    bool reloadProfileOnOpen = true; // re-read prefs when the Profile page is (re)opened (no poll)
    std::string home2ExePath; // Home2 exe for the Launch Home button (from preferences.json)
    std::string iconPakStatus;// last result of building the profile override pak (shown on Profile page)
    Prefs::SetCaptureFlags setCaptureFlags;// dev tools capture flags
    std::string reviveInjectorPath;// path to Revive executable
    bool launchWithRevive = false;
    bool loadRandomHome = false;
    bool autoLaunchEnabled = false;
    bool loadSteamVRApps = false;
    bool rewardMode = false;
    bool openAtStartup = false;
    float autoLaunchGracePeriodS = 10.0f;
    const char* appVersion = "0.0.0";

    std::vector<SettingsToggle> launchBehaviorSettings;
    std::vector<SettingsToggle> devSettings;
    std::vector<SettingsToggle> gameSettings;
    std::vector<SettingsToggle> toolSettings;

    std::vector<SettingsCategory> settingCategories;

    // "Changes have been saved!" toast above Launch Home. Flashes up when preferences.json is written to
    unsigned lastSavedTick = 0;
    bool savedTickInit = false;
    double savedToastStart = -1000.0;// ImGui time the toast was last triggered

    // scanned per-world folders (list, select, Set Default). Re-scanned on page (re)open (one-shot, mirrors reloadProfileOnOpen, no background poll).
    std::vector<worlds::WorldCardInfo> worldList;
    bool reloadWorldsOnOpen = true;

    // Result of the last Homes import or export
    std::string homeTransferMsg;
    bool homeTransferOk = false;

    // Apps Library: user's Oculus library roots
    std::vector<std::string> libraryPaths;
    int ocAppsFoundCount = 0; // owned apps, the whole library
    int ocAppsInstalledCount = 0; // owned apps that also have a local manifest, launchable
    int steamAppsInstalledCount = 0; // the set of gathered steam apps that are installed
    bool refreshAppCountOnOpen = true;

    // Build status of the apps library
    bool appsScanRunning = false;
    applibraries::Progress appsScanProgress;
    std::future<applibraries::RebuildResult> appsScanFuture;
    std::string appsScanResultMsg; // shown in the app's library page after a run attempt (green success, red error)
    bool appsScanResultOk = false;

    // The saved index from store\achievements\app-achievements.json loaded on page open.
    std::vector<fetchworlds::AchievementInfo> achievementList;
    std::vector<std::string> achievementRowLabels; // "App name  |  Achievement title" per entry
    bool reloadAchievementsOnOpen = true;

    // the catalog of imported UGC from store\uploaded-ugc\import-hashes-global.json
    std::vector<worlds::ImportInfo> importObjects; // found by WorldsUGCItemDefinition
    std::vector<worlds::ImportInfo> importPlaces; // found by WorldsUGCPlaceDefinition
    std::vector<std::string> importObjectLabels;
    std::vector<std::string> importPlaceLabels;
    bool reloadImportsOnOpen = true;

    // Fetch details for the user's remote worlds/achivements from graph.oculus.com.
    std::string fetchToken;
    std::string fetchUserId;
    std::string fetchResultMsg;// shown in the popup after completion
    bool fetchResultOk = false;
    bool fetchRunning = false;
    bool homesFallbackToFields = false;
    bool achievementFallbackToFields = false;
    bool avatarFallbackToFields = false;
    fetchworlds::Progress fetchProgress;// written by the worker, read by the UI
    std::future<fetchworlds::Result> fetchFuture;

    //Screen Sources enumeration cache (throttled re-enumeration while on the page).
    std::vector<broadcast::MonitorSource> monitorSources;
    std::vector<broadcast::AppSource> appSources;
    uint64_t sourcesLastRefresh = 0;
};

extern UI ui;
extern ImScalers iScale;