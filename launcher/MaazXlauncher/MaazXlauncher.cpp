// MaazXlauncher — lightweight native launcher (no WebView, no browser).
// Same job as the Falcon WebView launcher for offline play: find the game next
// to this exe, let you pick username + Graphics API, then start it.
//
//   Windows: CraftEngine.exe or Falcon.exe in the same folder
//   Linux:   ./CraftEngine or ./Falcon
//
// Offline account only. Online-mode servers will refuse it.
// DX10 is a saved request; the game still draws with OpenGL until a D3D10
// renderer is linked (same behaviour as Video Settings -> Graphics API).

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#ifdef _WIN32
#ifndef UNICODE
#define UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")

namespace {

constexpr int IDC_USER = 101;
constexpr int IDC_API  = 102;
constexpr int IDC_PLAY = 103;
constexpr int IDC_QUIT = 104;
constexpr int IDC_NOTE = 105;

struct Settings {
    std::wstring username = L"MaazX67";
    int apiIndex = 2;  // 0=OpenGL, 1=Vulkan, 2=Direct3D10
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
    wchar_t buf[256];
    GetPrivateProfileStringW(L"MaazX", L"username", L"MaazX67", buf, 256, path.c_str());
    s.username = buf;
    s.apiIndex = GetPrivateProfileIntW(L"MaazX", L"graphicsApi", 2, path.c_str());
    if (s.apiIndex < 0 || s.apiIndex > 2) s.apiIndex = 2;
}

void saveSettings(const Settings& s) {
    const std::wstring path = settingsPath();
    WritePrivateProfileStringW(L"MaazX", L"username", s.username.c_str(), path.c_str());
    wchar_t num[16];
    swprintf_s(num, L"%d", s.apiIndex);
    WritePrivateProfileStringW(L"MaazX", L"graphicsApi", num, path.c_str());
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

// Offline UUID v3-style placeholder derived from name (fixed for MaazX67).
std::wstring offlineUuid(const std::wstring& name) {
    if (name == L"MaazX67") return L"b432445d-4c97-3fc3-8c80-28efc1a97599";
    // Simple deterministic hex from name hash for other offline names.
    unsigned h = 2166136261u;
    for (wchar_t c : name) {
        h ^= static_cast<unsigned>(c);
        h *= 16777619u;
    }
    wchar_t u[40];
    swprintf_s(u, L"%08x-%04x-%04x-%04x-%012llx",
               h,
               (h >> 8) & 0xFFFF,
               0x3000 | ((h >> 16) & 0x0FFF),
               0x8000 | ((h >> 20) & 0x3FFF),
               static_cast<unsigned long long>(h) * 0x9E3779B97F4A7C15ULL);
    return u;
}

const wchar_t* apiFlag(int index) {
    switch (index) {
        case 1:  return L"vulkan";
        case 2:  return L"direct3d10";
        default: return L"opengl";
    }
}

const wchar_t* apiLabel(int index) {
    switch (index) {
        case 1:  return L"Vulkan";
        case 2:  return L"Direct3D 10";
        default: return L"OpenGL";
    }
}

Settings g_settings;
HWND g_user = nullptr;
HWND g_api = nullptr;

bool launchGame(HWND owner) {
    wchar_t nameBuf[128];
    GetWindowTextW(g_user, nameBuf, 128);
    g_settings.username = nameBuf;
    if (g_settings.username.empty()) g_settings.username = L"MaazX67";

    const int sel = static_cast<int>(SendMessageW(g_api, CB_GETCURSEL, 0, 0));
    g_settings.apiIndex = (sel >= 0 && sel <= 2) ? sel : 2;
    saveSettings(g_settings);

    const std::wstring dir = exeDir();
    const std::wstring game = findGame(dir);
    if (!existsFile(game)) {
        MessageBoxW(owner,
                    (L"Put CraftEngine.exe or Falcon.exe next to this launcher.\n\nLooked in:\n" + dir).c_str(),
                    L"MaazXlauncher", MB_ICONERROR);
        return false;
    }

    const std::wstring uuid = offlineUuid(g_settings.username);
    std::wstring cmd = L"\"" + game + L"\" --username " + g_settings.username +
                       L" --uuid " + uuid +
                       L" --graphics-api " + apiFlag(g_settings.apiIndex);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::wstring mutableCmd = cmd;
    if (!CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi)) {
        MessageBoxW(owner, L"The game did not start.", L"MaazXlauncher", MB_ICONERROR);
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND:
            if (LOWORD(wParam) == IDC_PLAY && launchGame(hwnd)) DestroyWindow(hwnd);
            if (LOWORD(wParam) == IDC_QUIT) DestroyWindow(hwnd);
            return 0;
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(30, 30, 30));
            return reinterpret_cast<LRESULT>(GetStockObject(NULL_BRUSH));
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    loadSettings(g_settings);

    const wchar_t* cls = L"MaazXlauncherWnd";
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.lpszClassName = cls;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassW(&wc);

    const int W = 440;
    const int H = 280;
    HWND hwnd = CreateWindowExW(
        0, cls, L"MaazXlauncher",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, W, H,
        nullptr, nullptr, instance, nullptr);

    HFONT font = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT fontBold = CreateFontW(18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    auto setFont = [&](HWND h, HFONT f) { SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE); };

    HWND title = CreateWindowExW(0, L"STATIC", L"MaazXlauncher  ·  offline",
                                 WS_CHILD | WS_VISIBLE, 20, 14, 380, 24, hwnd, nullptr, instance, nullptr);
    setFont(title, fontBold);

    HWND userLbl = CreateWindowExW(0, L"STATIC", L"Username",
                                   WS_CHILD | WS_VISIBLE, 20, 52, 120, 20, hwnd, nullptr, instance, nullptr);
    setFont(userLbl, font);
    g_user = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", g_settings.username.c_str(),
                             WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                             140, 48, 260, 26, hwnd, reinterpret_cast<HMENU>(IDC_USER), instance, nullptr);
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

    HWND note = CreateWindowExW(0, L"STATIC",
        L"Offline play only. DX10 / Vulkan are saved requests;\n"
        L"the game draws with OpenGL until those backends render.\n"
        L"In-game: Options → Video Settings → Graphics API.",
        WS_CHILD | WS_VISIBLE, 20, 130, 390, 56, hwnd, reinterpret_cast<HMENU>(IDC_NOTE), instance, nullptr);
    setFont(note, font);

    HWND play = CreateWindowExW(0, L"BUTTON", L"Play",
                                WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                                140, 200, 120, 32, hwnd, reinterpret_cast<HMENU>(IDC_PLAY), instance, nullptr);
    setFont(play, fontBold);
    HWND quit = CreateWindowExW(0, L"BUTTON", L"Quit",
                                WS_CHILD | WS_VISIBLE,
                                280, 200, 120, 32, hwnd, reinterpret_cast<HMENU>(IDC_QUIT), instance, nullptr);
    setFont(quit, font);

    ShowWindow(hwnd, show);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    DeleteObject(font);
    DeleteObject(fontBold);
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
    std::ofstream out(homeConfig());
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

    const char* uuid = "b432445d-4c97-3fc3-8c80-28efc1a97599";
    if (user != "MaazX67") uuid = "00000000-0000-3000-8000-000000000001";

    execl(game, game, "--username", user.c_str(), "--uuid", uuid,
          "--graphics-api", api.c_str(), static_cast<char*>(nullptr));
    std::cerr << "Failed to start " << game << "\n";
    return 1;
}

#endif
