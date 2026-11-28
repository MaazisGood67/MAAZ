// MaazXlauncher — lightweight native launcher (no WebView, no browser).
// Finds the game next to this exe, prepares Minecraft 26.3 from the local
// Migurinth installation, and starts it with an offline account.
//
//   Windows: CraftEngine.exe or Falcon.exe in the same folder
//   Linux:   ./CraftEngine or ./Falcon
//
// Offline account only. Online-mode servers will refuse it.

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef UNICODE
#define UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <shlobj.h>

#include "offline_game.hpp"
#include "util.hpp"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")

namespace {

constexpr int IDC_USER   = 101;
constexpr int IDC_API    = 102;
constexpr int IDC_PLAY   = 103;
constexpr int IDC_QUIT   = 104;
constexpr int IDC_NOTE   = 105;
constexpr int IDC_BROWSE = 106;
constexpr int IDC_AUTO   = 107;
constexpr int IDC_STATUS = 108;
constexpr int IDC_PROGRESS = 109;
constexpr UINT WM_APP_PREPARE_PROGRESS = WM_APP + 1;
constexpr UINT WM_APP_PREPARE_DONE = WM_APP + 2;

struct Settings {
    std::wstring username = L"MaazX67";
    int apiIndex = 2;  // 0=OpenGL, 1=Vulkan, 2=Direct3D10
    std::wstring manualFolder;
};

std::wstring exeDir() {
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring s(path, n);
    const auto slash = s.find_last_of(L"\\/");
    if (slash != std::wstring::npos) s.resize(slash);
    return s;
}

std::wstring settingsPath() {
    return exeDir() + L"\\maazx_launcher.ini";
}

void loadSettings(Settings& s) {
    const std::wstring path = settingsPath();
    wchar_t buf[2048];
    GetPrivateProfileStringW(L"MaazX", L"username", L"MaazX67", buf, 2048, path.c_str());
    s.username = buf;
    s.apiIndex = GetPrivateProfileIntW(L"MaazX", L"graphicsApi", 2, path.c_str());
    if (s.apiIndex < 0 || s.apiIndex > 2) s.apiIndex = 2;
    GetPrivateProfileStringW(L"MaazX", L"manualFolder", L"", buf, 2048, path.c_str());
    s.manualFolder = buf;
}

void saveSettings(const Settings& s) {
    const std::wstring path = settingsPath();
    WritePrivateProfileStringW(L"MaazX", L"username", s.username.c_str(), path.c_str());
    wchar_t num[16];
    swprintf_s(num, L"%d", s.apiIndex);
    WritePrivateProfileStringW(L"MaazX", L"graphicsApi", num, path.c_str());
    WritePrivateProfileStringW(L"MaazX", L"manualFolder", s.manualFolder.c_str(), path.c_str());
}

bool existsFile(const std::wstring& path) {
    const DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::wstring findGame(const std::wstring& dir) {
    const wchar_t* names[] = {L"CraftEngine.exe", L"Falcon.exe", L"MaazX.exe"};
    for (const wchar_t* name : names) {
        const std::wstring path = dir + L"\\" + name;
        if (existsFile(path)) return path;
    }
    return dir + L"\\CraftEngine.exe";
}

std::wstring environmentPath(const wchar_t* name, const wchar_t* fallback) {
    wchar_t buffer[MAX_PATH * 2];
    const DWORD n = GetEnvironmentVariableW(name, buffer, static_cast<DWORD>(std::size(buffer)));
    if (n > 0 && n < std::size(buffer)) return buffer;
    return fallback;
}

std::wstring migurinthRoot() {
    const wchar_t* overrideRoot = L"MAZAX_MIGURINTH_ROOT";
    wchar_t buffer[MAX_PATH * 2];
    const DWORD n = GetEnvironmentVariableW(overrideRoot, buffer, static_cast<DWORD>(std::size(buffer)));
    if (n > 0 && n < std::size(buffer)) return buffer;
    return environmentPath(L"APPDATA", L".") + L"\\Migurinth\\meta";
}

std::wstring cacheRoot() {
    wchar_t buffer[MAX_PATH * 2];
    const DWORD n = GetEnvironmentVariableW(L"MAZAX_CACHE_ROOT", buffer, static_cast<DWORD>(std::size(buffer)));
    if (n > 0 && n < std::size(buffer)) return buffer;
    return environmentPath(L"LOCALAPPDATA", L".") + L"\\MaazX\\game";
}

std::wstring displayPath(const std::wstring& path) {
    const std::size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

bool validUsername(const std::wstring& name) {
    if (name.size() < 3 || name.size() > 16) return false;
    for (wchar_t c : name) {
        if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'_')) return false;
    }
    return true;
}

const wchar_t* apiFlag(int index) {
    switch (index) {
        case 1:  return L"vulkan";
        case 2:  return L"direct3d10";
        default: return L"opengl";
    }
}

struct PrepareState {
    std::mutex mutex;
    std::optional<launcher::Result<maazx::PreparedGame>> result;
    std::wstring progressText;
    std::uint64_t progressDone = 0;
    std::uint64_t progressTotal = 0;
};

Settings g_settings;
HWND g_user = nullptr;
HWND g_api = nullptr;
HWND g_play = nullptr;
HWND g_quit = nullptr;
HWND g_browse = nullptr;
HWND g_auto = nullptr;
HWND g_status = nullptr;
HWND g_progress = nullptr;
std::shared_ptr<launcher::HttpClient> g_http;
std::shared_ptr<PrepareState> g_prepareState = std::make_shared<PrepareState>();
std::optional<maazx::PreparedGame> g_prepared;
std::thread g_worker;
std::shared_ptr<std::atomic<bool>> g_cancel = std::make_shared<std::atomic<bool>>(false);
bool g_busy = false;

void setStatus(HWND owner, const std::wstring& text) {
    if (g_status != nullptr) SetWindowTextW(g_status, text.c_str());
}

void setBusy(HWND owner, bool busy) {
    g_busy = busy;
    EnableWindow(g_user, !busy);
    EnableWindow(g_api, !busy);
    EnableWindow(g_play, !busy);
    EnableWindow(g_browse, !busy);
    EnableWindow(g_auto, !busy);
    SetWindowTextW(g_play, busy ? L"Preparing..." : L"Play");
    if (busy) {
        SendMessageW(g_progress, PBM_SETPOS, 0, 0);
        setStatus(owner, L"Preparing Minecraft 26.3 from local files...");
    }
}

void refreshSourceStatus(HWND owner) {
    if (!g_settings.manualFolder.empty()) {
        setStatus(owner, L"Manual assets: " + displayPath(g_settings.manualFolder) + L"\nPress Play to validate the game data and launch.");
        return;
    }
    const auto source = maazx::OfflineGame::findLocalSource(migurinthRoot(), "26.3");
    if (source) {
        setStatus(owner, L"Found local Minecraft 26.3 in Migurinth.\nPress Play to build the private offline cache and launch.");
    } else {
        setStatus(owner, L"No local Minecraft 26.3 was found.\nUse Browse to choose an unpacked assets or complete game folder.");
    }
}

void browseFolder(HWND owner) {
    BROWSEINFOW info{};
    info.hwndOwner = owner;
    info.lpszTitle = L"Choose an assets folder containing minecraft, or a complete Falcon game folder";
    info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST selected = SHBrowseForFolderW(&info);
    if (selected == nullptr) return;
    wchar_t path[MAX_PATH * 2];
    const BOOL ok = SHGetPathFromIDListW(selected, path);
    CoTaskMemFree(selected);
    if (!ok) return;
    const std::wstring folder = path;
    if (!maazx::OfflineGame::isValidAssetsRoot(folder)) {
        MessageBoxW(owner,
                    L"That folder does not contain an unpacked minecraft assets folder.\n\n"
                    L"Choose either the folder that contains minecraft\\, or a complete game folder "
                    L"that contains assets\\minecraft, data\\minecraft and Falcon's exported tables.",
                    L"MaazXlauncher", MB_ICONERROR);
        return;
    }
    g_settings.manualFolder = folder;
    saveSettings(g_settings);
    refreshSourceStatus(owner);
}

bool launchPrepared(HWND owner) {
    if (!g_prepared) return false;
    const std::wstring dir = exeDir();
    const std::wstring game = findGame(dir);
    if (!existsFile(game)) {
        const std::wstring message = L"Put CraftEngine.exe or Falcon.exe next to this launcher.\n\nLooked in:\n" + dir;
        setStatus(owner, message);
        MessageBoxW(owner, message.c_str(), L"MaazXlauncher", MB_ICONERROR);
        return false;
    }

    const std::wstring uuid = maazx::OfflineGame::offlineUuid(g_settings.username);
    std::wstring cmd = maazx::OfflineGame::quoteWindowsArg(game) +
                       L" --username " + maazx::OfflineGame::quoteWindowsArg(g_settings.username) +
                       L" --uuid " + maazx::OfflineGame::quoteWindowsArg(uuid) +
                       L" --graphics-api " + maazx::OfflineGame::quoteWindowsArg(apiFlag(g_settings.apiIndex)) +
                       L" --assets " + maazx::OfflineGame::quoteWindowsArg(g_prepared->assets.wstring()) +
                       L" --data " + maazx::OfflineGame::quoteWindowsArg(g_prepared->data.wstring());

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::wstring mutableCmd = cmd;
    if (!CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi)) {
        const DWORD error = GetLastError();
        const std::wstring message = L"The game did not start (Windows error " + std::to_wstring(error) + L").";
        setStatus(owner, message);
        MessageBoxW(owner, message.c_str(), L"MaazXlauncher", MB_ICONERROR);
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

void prepareAndLaunch(HWND owner) {
    if (g_busy) return;
    wchar_t nameBuf[128];
    GetWindowTextW(g_user, nameBuf, 128);
    g_settings.username = nameBuf;
    if (!validUsername(g_settings.username)) {
        MessageBoxW(owner, L"Use 3-16 letters, numbers or underscores for the offline username.", L"MaazXlauncher", MB_ICONERROR);
        return;
    }
    const int sel = static_cast<int>(SendMessageW(g_api, CB_GETCURSEL, 0, 0));
    g_settings.apiIndex = (sel >= 0 && sel <= 2) ? sel : 2;
    saveSettings(g_settings);

    const std::wstring game = findGame(exeDir());
    if (!existsFile(game)) {
        MessageBoxW(owner,
                    (L"Put CraftEngine.exe or Falcon.exe next to this launcher.\n\nLooked in:\n" + exeDir()).c_str(),
                    L"MaazXlauncher", MB_ICONERROR);
        return;
    }

    const std::wstring manual = g_settings.manualFolder;
    const std::wstring localRoot = migurinthRoot();
    const std::wstring cache = cacheRoot();
    auto state = std::make_shared<PrepareState>();
    auto http = g_http;
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    g_prepareState = state;
    g_cancel = cancel;
    g_prepared.reset();
    setBusy(owner, true);

    auto work = [owner, manual, localRoot, cache, state, http, cancel] {
        try {
            maazx::OfflineGame gameFiles(*http, std::filesystem::path(cache));
            const auto progress = [owner, state](const maazx::PrepareProgress& p) {
                {
                    std::lock_guard<std::mutex> lock(state->mutex);
                    state->progressText = launcher::widen(p.label);
                    state->progressDone = p.done;
                    state->progressTotal = p.total;
                }
                PostMessageW(owner, WM_APP_PREPARE_PROGRESS, 0, 0);
            };
            launcher::Result<maazx::PreparedGame> result;
            if (!manual.empty()) {
                result = gameFiles.useManual(std::filesystem::path(manual));
                if (!result && result.error.code == "missing_data" && maazx::OfflineGame::isValidAssetsRoot(manual)) {
                    const auto source = maazx::OfflineGame::findLocalSource(std::filesystem::path(localRoot), "26.3");
                    if (!source) {
                        result = launcher::Result<maazx::PreparedGame>::fail("missing_data", "The selected assets folder has no Falcon data tables, and no local Migurinth 26.3 jar was found to supply data\\minecraft.");
                    } else {
                        auto local = gameFiles.prepare(*source, "26.3", progress, *cancel);
                        if (local) {
                            local->assets = std::filesystem::path(manual);
                            result = launcher::Result<maazx::PreparedGame>::success(std::move(*local));
                        } else {
                            result = launcher::Result<maazx::PreparedGame>::fail(local.error);
                        }
                    }
                }
            } else {
                const auto source = maazx::OfflineGame::findLocalSource(std::filesystem::path(localRoot), "26.3");
                if (!source) {
                    result = launcher::Result<maazx::PreparedGame>::fail("no_local_game", "No local Minecraft 26.3 installation was found. Use Browse to choose an unpacked assets or complete game folder.");
                } else {
                    result = gameFiles.prepare(*source, "26.3", progress, *cancel);
                }
            }
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                state->result = std::move(result);
            }
        } catch (const std::exception& e) {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->result = launcher::Result<maazx::PreparedGame>::fail("internal", std::string("Could not prepare the game files: ") + e.what());
        }
        PostMessageW(owner, WM_APP_PREPARE_DONE, 0, 0);
    };

    try {
        g_worker = std::thread(std::move(work));
    } catch (const std::exception& e) {
        setBusy(owner, false);
        const std::wstring message = L"Could not start the preparation worker: " + launcher::widen(e.what());
        setStatus(owner, message);
        MessageBoxW(owner, message.c_str(), L"MaazXlauncher", MB_ICONERROR);
    }
}

LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND:
            if (LOWORD(wParam) == IDC_PLAY) prepareAndLaunch(hwnd);
            else if (LOWORD(wParam) == IDC_QUIT) DestroyWindow(hwnd);
            else if (LOWORD(wParam) == IDC_BROWSE) browseFolder(hwnd);
            else if (LOWORD(wParam) == IDC_AUTO) {
                g_settings.manualFolder.clear();
                saveSettings(g_settings);
                refreshSourceStatus(hwnd);
            }
            return 0;
        case WM_APP_PREPARE_PROGRESS: {
            std::wstring text;
            std::uint64_t done = 0, total = 0;
            {
                std::lock_guard<std::mutex> lock(g_prepareState->mutex);
                text = g_prepareState->progressText;
                done = g_prepareState->progressDone;
                total = g_prepareState->progressTotal;
            }
            if (!text.empty()) setStatus(hwnd, text);
            const int percent = total > 0 ? static_cast<int>(done * 1000 / total) : 0;
            SendMessageW(g_progress, PBM_SETPOS, static_cast<WPARAM>(percent), 0);
            return 0;
        }
        case WM_APP_PREPARE_DONE: {
            if (g_worker.joinable()) g_worker.join();
            launcher::Result<maazx::PreparedGame> result;
            {
                std::lock_guard<std::mutex> lock(g_prepareState->mutex);
                if (g_prepareState->result) result = std::move(*g_prepareState->result);
                g_prepareState->result.reset();
            }
            setBusy(hwnd, false);
            if (!result) {
                const std::wstring message = launcher::widen(result.error.message);
                setStatus(hwnd, message);
                MessageBoxW(hwnd, message.c_str(), L"MaazXlauncher", MB_ICONERROR);
                return 0;
            }
            g_prepared = std::move(*result.value);
            if (launchPrepared(hwnd)) {
                setStatus(hwnd, L"Ready. Starting " + displayPath(findGame(exeDir())) + L"...");
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(30, 30, 30));
            return reinterpret_cast<LRESULT>(GetStockObject(NULL_BRUSH));
        }
        case WM_DESTROY:
            g_cancel->store(true);
            if (g_worker.joinable()) g_worker.detach();
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&icc);
    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    loadSettings(g_settings);

    const wchar_t* cls = L"MaazXlauncherWnd";
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.lpszClassName = cls;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassW(&wc);

    const int W = 620;
    const int H = 450;
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT bounds{0, 0, W, H};
    AdjustWindowRectEx(&bounds, style, FALSE, 0);
    HWND hwnd = CreateWindowExW(
        0, cls, L"MaazXlauncher", style,
        CW_USEDEFAULT, CW_USEDEFAULT, bounds.right - bounds.left, bounds.bottom - bounds.top,
        nullptr, nullptr, instance, nullptr);

    HFONT font = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT fontBold = CreateFontW(18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    auto setFont = [&](HWND h, HFONT f) { SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE); };

    HWND title = CreateWindowExW(0, L"STATIC", L"MaazXlauncher  ·  offline",
                                 WS_CHILD | WS_VISIBLE, 20, 14, 560, 24, hwnd, nullptr, instance, nullptr);
    setFont(title, fontBold);

    HWND userLbl = CreateWindowExW(0, L"STATIC", L"Username",
                                   WS_CHILD | WS_VISIBLE, 20, 52, 120, 20, hwnd, nullptr, instance, nullptr);
    setFont(userLbl, font);
    g_user = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", g_settings.username.c_str(),
                             WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                             140, 48, 440, 26, hwnd, reinterpret_cast<HMENU>(IDC_USER), instance, nullptr);
    setFont(g_user, font);

    HWND apiLbl = CreateWindowExW(0, L"STATIC", L"Graphics API",
                                  WS_CHILD | WS_VISIBLE, 20, 92, 120, 20, hwnd, nullptr, instance, nullptr);
    setFont(apiLbl, font);
    g_api = CreateWindowExW(0, L"COMBOBOX", nullptr,
                            WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                            140, 88, 260, 160, hwnd, reinterpret_cast<HMENU>(IDC_API), instance, nullptr);
    setFont(g_api, font);
    SendMessageW(g_api, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"OpenGL"));
    SendMessageW(g_api, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Vulkan"));
    SendMessageW(g_api, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Direct3D 10"));
    SendMessageW(g_api, CB_SETCURSEL, g_settings.apiIndex, 0);

    HWND filesLbl = CreateWindowExW(0, L"STATIC", L"Game files",
                                    WS_CHILD | WS_VISIBLE, 20, 128, 120, 20, hwnd, nullptr, instance, nullptr);
    setFont(filesLbl, font);
    g_status = CreateWindowExW(0, L"STATIC", L"",
                               WS_CHILD | WS_VISIBLE | SS_NOPREFIX,
                               20, 150, 560, 64, hwnd, reinterpret_cast<HMENU>(IDC_STATUS), instance, nullptr);
    setFont(g_status, font);

    g_browse = CreateWindowExW(0, L"BUTTON", L"Browse...",
                               WS_CHILD | WS_VISIBLE,
                               20, 224, 120, 30, hwnd, reinterpret_cast<HMENU>(IDC_BROWSE), instance, nullptr);
    setFont(g_browse, font);
    g_auto = CreateWindowExW(0, L"BUTTON", L"Use Auto",
                             WS_CHILD | WS_VISIBLE,
                             150, 224, 120, 30, hwnd, reinterpret_cast<HMENU>(IDC_AUTO), instance, nullptr);
    setFont(g_auto, font);

    g_progress = CreateWindowExW(0, PROGRESS_CLASSW, nullptr,
                                 WS_CHILD | WS_VISIBLE,
                                 20, 266, 560, 18, hwnd, reinterpret_cast<HMENU>(IDC_PROGRESS), instance, nullptr);
    SendMessageW(g_progress, PBM_SETRANGE32, 0, 1000);

    HWND note = CreateWindowExW(0, L"STATIC",
        L"Offline account only; online-mode servers will refuse it.\n"
        L"First preparation may download Falcon's checksummed data tables.\n"
        L"After that, launch works offline. Renderer support depends on the game build.",
        WS_CHILD | WS_VISIBLE, 20, 296, 560, 72, hwnd, reinterpret_cast<HMENU>(IDC_NOTE), instance, nullptr);
    setFont(note, font);

    g_play = CreateWindowExW(0, L"BUTTON", L"Play",
                             WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                             300, 398, 140, 32, hwnd, reinterpret_cast<HMENU>(IDC_PLAY), instance, nullptr);
    setFont(g_play, fontBold);
    g_quit = CreateWindowExW(0, L"BUTTON", L"Quit",
                             WS_CHILD | WS_VISIBLE,
                             460, 398, 120, 32, hwnd, reinterpret_cast<HMENU>(IDC_QUIT), instance, nullptr);
    setFont(g_quit, font);

    g_http = launcher::makeWinHttpClient("MaazXlauncher/1.0");
    refreshSourceStatus(hwnd);

    ShowWindow(hwnd, show);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (g_worker.joinable()) g_worker.detach();
    DeleteObject(font);
    DeleteObject(fontBold);
    if (SUCCEEDED(comResult)) CoUninitialize();
    return static_cast<int>(msg.wParam);
}

#else
// -------------------- Linux (CLI) --------------------
#include <unistd.h>
#include <sys/stat.h>

#include <cstdlib>
#include <iostream>
#include <sstream>

static std::string homeConfig() {
    const char* home = std::getenv("HOME");
    if (!home) return "maazx_launcher.ini";
    return std::string(home) + "/.config/maazx_launcher.ini";
}

static void loadIni(std::string& user, std::string& api) {
    user = "MaazX67";
    api = "direct3d10";
    std::ifstream in(homeConfig());
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("username=", 0) == 0) user = line.substr(9);
        if (line.rfind("graphicsApi=", 0) == 0) api = line.substr(12);
    }
}

static void saveIni(const std::string& user, const std::string& api) {
    const std::filesystem::path path(homeConfig());
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream out(path);
    out << "username=" << user << "\ngraphicsApi=" << api << "\n";
}

int main(int argc, char** argv) {
    std::string user, api;
    loadIni(user, api);

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if ((a == "--username" || a == "-u") && i + 1 < argc) user = argv[++i];
        else if ((a == "--graphics-api" || a == "-g") && i + 1 < argc) api = argv[++i];
        else if (a == "--help" || a == "-h") {
            std::cout << "MaazXlauncher (Linux)\n"
                         "  --username NAME       offline name (default from config)\n"
                         "  --graphics-api API    opengl | vulkan | direct3d10\n";
            return 0;
        }
    }
    saveIni(user, api);

    const char* candidates[] = {"./CraftEngine", "./Falcon", "./MaazX", nullptr};
    const char* game = nullptr;
    struct stat st {};
    for (int i = 0; candidates[i]; ++i) {
        if (stat(candidates[i], &st) == 0 && S_ISREG(st.st_mode)) {
            game = candidates[i];
            break;
        }
    }
    if (!game) {
        std::cerr << "Put CraftEngine or Falcon next to this launcher.\n";
        return 1;
    }

    const std::wstring uuidWide = maazx::OfflineGame::offlineUuid(launcher::widen(user));
    const std::string uuid = launcher::narrow(uuidWide);

    execl(game, game, "--username", user.c_str(), "--uuid", uuid.c_str(),
          "--graphics-api", api.c_str(), static_cast<char*>(nullptr));
    std::cerr << "Failed to start " << game << "\n";
    return 1;
}

#endif
