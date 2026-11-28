// CraftEngine launcher. Native window only. No WebView, no browser, no Microsoft sign-in.
// Starts the game executable that sits next to this program.
//
//   Windows: Falcon.exe or CraftEngine.exe in the same folder
//   Linux:   ./Falcon or ./CraftEngine
//
// The account is the offline name MaazX67. Online-mode servers will refuse it.

#include <string>

#ifdef _WIN32
#ifndef UNICODE
#define UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace {

constexpr wchar_t kName[] = L"MaazX67";
constexpr wchar_t kUuid[] = L"b432445d-4c97-3fc3-8c80-28efc1a97599";

std::wstring exeDir() {
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring s(path, n);
    const auto slash = s.find_last_of(L"\\/");
    if (slash != std::wstring::npos) s.resize(slash);
    return s;
}

bool existsFile(const std::wstring& path) {
    const DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

std::wstring findGame(const std::wstring& dir) {
    const wchar_t* names[] = {L"CraftEngine.exe", L"Falcon.exe"};
    for (const wchar_t* name : names) {
        const std::wstring path = dir + L"\\" + name;
        if (existsFile(path)) return path;
    }
    return dir + L"\\CraftEngine.exe";
}

bool launchGame(HWND owner) {
    const std::wstring dir = exeDir();
    const std::wstring game = findGame(dir);
    if (!existsFile(game)) {
        MessageBoxW(owner, (L"Put CraftEngine.exe or Falcon.exe next to this launcher.\n\nLooked in:\n" + dir).c_str(), L"CraftEngine", MB_ICONERROR);
        return false;
    }
    std::wstring cmd = L"\"" + game + L"\" --username " + kName + L" --uuid " + kUuid + L" --graphics-api direct3d10";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::wstring mutableCmd = cmd;
    if (!CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi)) {
        MessageBoxW(owner, L"The game did not start.", L"CraftEngine", MB_ICONERROR);
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND:
            if (LOWORD(wParam) == 1 && launchGame(hwnd)) DestroyWindow(hwnd);
            if (LOWORD(wParam) == 2) DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    const wchar_t* cls = L"CraftEngineLauncher";
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.lpszClassName = cls;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, cls, L"CraftEngine", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 420, 220, nullptr, nullptr, instance, nullptr);
    CreateWindowExW(0, L"STATIC", L"Offline account: MaazX67\nGraphics request: Direct3D 10\nThe game still draws with OpenGL until a DX10 renderer is linked.", WS_CHILD | WS_VISIBLE, 16, 16, 380, 72, hwnd, nullptr, instance, nullptr);
    CreateWindowExW(0, L"BUTTON", L"Play", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 16, 110, 120, 32, hwnd, reinterpret_cast<HMENU>(1), instance, nullptr);
    CreateWindowExW(0, L"BUTTON", L"Quit", WS_CHILD | WS_VISIBLE, 148, 110, 120, 32, hwnd, reinterpret_cast<HMENU>(2), instance, nullptr);
    ShowWindow(hwnd, show);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

#else

#include <unistd.h>
#include <sys/stat.h>

int main() {
    const char* uuid = "b432445d-4c97-3fc3-8c80-28efc1a97599";
    const char* candidates[] = {"./CraftEngine", "./Falcon"};
    const char* game = nullptr;
    struct stat st {};
    for (const char* c : candidates) {
        if (stat(c, &st) == 0 && S_ISREG(st.st_mode)) {
            game = c;
            break;
        }
    }
    if (game == nullptr) {
        return 1;
    }
    execl(game, game, "--username", "MaazX67", "--uuid", uuid, "--graphics-api", "direct3d10", nullptr);
    return 1;
}

#endif
