// Marekovo CNFko: turns every open D2000 CNF of this Windows session dark while it runs.
// Nothing is installed. The DLL is unpacked to %TEMP%\CnfDark and loaded into CNF.
//
//   "Marekovo CNFko.exe"         start; an icon appears next to the clock
//   "Marekovo CNFko.exe" --exit  stop the running one
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include "version.h"  // made by build.sh from the VERSION file

constexpr unsigned char kDll[] = {
#embed "dark.dll"
};
constexpr wchar_t kTitle[] = L"Marekovo CNFko " APP_VERSION_WIDE;
#ifdef TEST_BUILD  // tests leave the real CNF and a running release alone
constexpr wchar_t kWindowClass[] = L"CnfDarkTestLauncher";
constexpr wchar_t kCnfFileName[] = L"cnftest.exe";
#else
constexpr wchar_t kWindowClass[] = L"CnfDarkLauncher";
constexpr wchar_t kCnfFileName[] = L"cnf.exe";
#endif
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kAlreadyRunningMessage = WM_APP + 2;
constexpr UINT kExitCommand = 1;

enum class CnfState { Waiting, Dark, Skipped };
struct Cnf { DWORD id; HANDLE process; CnfState state; HANDLE launcherInCnf; };

std::vector<Cnf> g_cnfs;
HMODULE g_dll;
HOOKPROC g_startHook;
UINT g_startMessage, g_taskbarCreatedMessage;
NOTIFYICONDATAW g_tray = {sizeof(g_tray)};

// ---------------------------------------------------------------- icon next to the clock

void ShowNotification(const wchar_t* text) {
    g_tray.uFlags = NIF_INFO;
    wcscpy_s(g_tray.szInfoTitle, kTitle);
    wcscpy_s(g_tray.szInfo, text);
    Shell_NotifyIconW(NIM_MODIFY, &g_tray);
}

void AddTrayIcon(HWND window) {
    g_tray.hWnd = window;
    g_tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_tray.uCallbackMessage = kTrayMessage;
    if (!g_tray.hIcon)
        g_tray.hIcon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON,
                                         GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    wcscpy_s(g_tray.szTip, kTitle);
    Shell_NotifyIconW(NIM_ADD, &g_tray);
}

void ShowTrayMenu(HWND window) {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, kTitle);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kExitCommand, L"Exit (CNF goes back to normal)");
    POINT mouse;
    GetCursorPos(&mouse);
    SetForegroundWindow(window);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, mouse.x, mouse.y, 0, window, nullptr);
    DestroyMenu(menu);
}

// ---------------------------------------------------------------- the DLL in %TEMP%

std::wstring DllFolder() {
    wchar_t temp[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    return std::wstring(temp) + L"CnfDark";
}

// Files that a running CNF still uses cannot be deleted; the next start or exit tries again.
void DeleteUnpackedFiles() {
    WIN32_FIND_DATAW file;
    HANDLE search = FindFirstFileW((DllFolder() + L"\\*.*").c_str(), &file);
    if (search == INVALID_HANDLE_VALUE) return;
    do DeleteFileW((DllFolder() + L"\\" + file.cFileName).c_str());
    while (FindNextFileW(search, &file));
    FindClose(search);
    RemoveDirectoryW(DllFolder().c_str());
}

bool HasOurContent(const std::wstring& path) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    std::vector<unsigned char> content(sizeof(kDll) + 1);
    DWORD size = 0;
    ReadFile(file, content.data(), (DWORD)content.size(), &size, nullptr);
    CloseHandle(file);
    return size == sizeof(kDll) && !memcmp(content.data(), kDll, size);
}

// A CNF that was dark before still holds the old file. The same version then uses that file again,
// and a different version gets a new name.
bool UnpackAndLoadDll() {
    DeleteUnpackedFiles();
    CreateDirectoryW(DllFolder().c_str(), nullptr);
    for (int number = 1; number < 100; number++) {
        std::wstring path = DllFolder() + L"\\dark" + std::to_wstring(number) + L".dll";
        if (!HasOurContent(path)) {
            HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
            if (file == INVALID_HANDLE_VALUE) continue;
            DWORD written = 0;
            WriteFile(file, kDll, sizeof(kDll), &written, nullptr);
            CloseHandle(file);
        }
        g_dll = LoadLibraryW(path.c_str());
        if (g_dll) g_startHook = (HOOKPROC)GetProcAddress(g_dll, "CnfDarkStartHook");
        return g_startHook != nullptr;
    }
    return false;
}

// ---------------------------------------------------------------- finding CNF and making it dark

bool IsCnf(HANDLE process) {
    wchar_t path[MAX_PATH * 2];
    DWORD length = ARRAYSIZE(path);
    if (!QueryFullProcessImageNameW(process, 0, path, &length)) return false;
    const wchar_t* name = wcsrchr(path, L'\\');
    return name && !_wcsicmp(name + 1, kCnfFileName);
}

void Skip(Cnf& cnf, const wchar_t* reason) {
    cnf.state = CnfState::Skipped;
    ShowNotification(reason);
}

// Gives CNF a handle to this program, so that it notices when this program ends.
HANDLE GiveLauncherHandle(DWORD id) {
    HANDLE result = nullptr, process = OpenProcess(PROCESS_DUP_HANDLE, FALSE, id);
    if (!process) return nullptr;
    DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), process, &result, SYNCHRONIZE, FALSE, 0);
    CloseHandle(process);
    return result;
}

void MakeDark(Cnf& cnf, HWND window) {
    BOOL is32Bit = FALSE;
    IsWow64Process(cnf.process, &is32Bit);
    if (is32Bit) return Skip(cnf, L"This CNF is 32-bit. Only 64-bit CNF is supported.");
    if (!cnf.launcherInCnf) cnf.launcherInCnf = GiveLauncherHandle(cnf.id);
    HHOOK hook = SetWindowsHookExW(WH_CALLWNDPROC, g_startHook, g_dll, GetWindowThreadProcessId(window, nullptr));
    if (!cnf.launcherInCnf || !hook) {
        if (hook) UnhookWindowsHookEx(hook);
        return Skip(cnf, L"Windows refused access to CNF. If CNF runs as administrator, start this program that way too.");
    }
    DWORD_PTR result;
    if (SendMessageTimeoutW(window, g_startMessage, (WPARAM)cnf.launcherInCnf, 0, SMTO_ABORTIFHUNG, 1000, &result))
        cnf.state = CnfState::Dark;  // otherwise CNF is busy, and the next check tries again
    UnhookWindowsHookEx(hook);
}

BOOL CALLBACK CheckWindow(HWND window, LPARAM) {
    if (!IsWindowVisible(window)) return TRUE;
    DWORD id;
    GetWindowThreadProcessId(window, &id);
    for (auto& cnf : g_cnfs)
        if (cnf.id == id) {
            if (cnf.state == CnfState::Waiting) MakeDark(cnf, window);
            return TRUE;
        }
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, id);
    if (!process) return TRUE;
    if (!IsCnf(process)) {
        CloseHandle(process);
        return TRUE;
    }
    g_cnfs.push_back({id, process, CnfState::Waiting, nullptr});
    MakeDark(g_cnfs.back(), window);
    return TRUE;
}

void CheckForCnf() {
    std::erase_if(g_cnfs, [](const Cnf& cnf) {
        bool ended = WaitForSingleObject(cnf.process, 0) == WAIT_OBJECT_0;
        if (ended) CloseHandle(cnf.process);
        return ended;
    });
    EnumWindows(CheckWindow, 0);
}

// ---------------------------------------------------------------- program

LRESULT CALLBACK LauncherProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == g_taskbarCreatedMessage) AddTrayIcon(window);
    switch (message) {
        case WM_TIMER: CheckForCnf(); return 0;
        case kTrayMessage:
            if (lParam == WM_LBUTTONUP || lParam == WM_RBUTTONUP) ShowTrayMenu(window);
            return 0;
        case kAlreadyRunningMessage:
            ShowNotification(L"Already running. To stop it, click its icon next to the clock.");
            return 0;
        case WM_COMMAND:
            if (LOWORD(wParam) == kExitCommand) DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            Shell_NotifyIconW(NIM_DELETE, &g_tray);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR arguments, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HWND running = FindWindowW(kWindowClass, nullptr);
    if (wcsstr(arguments, L"--exit")) {
        if (running) PostMessageW(running, WM_CLOSE, 0, 0);
        return 0;
    }
    if (running) {
        PostMessageW(running, kAlreadyRunningMessage, 0, 0);
        return 0;
    }
    if (!UnpackAndLoadDll()) {
        MessageBoxW(nullptr, L"The DLL could not be unpacked or loaded. Antivirus may have blocked it.", kTitle, MB_ICONERROR);
        return 1;
    }
    g_startMessage = RegisterWindowMessageW(L"CnfDark_Start");
    g_taskbarCreatedMessage = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW windowClass = {};
    windowClass.lpfnWndProc = LauncherProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = kWindowClass;
    RegisterClassW(&windowClass);
    HWND window = CreateWindowExW(0, kWindowClass, kTitle, 0, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    AddTrayIcon(window);
    ShowNotification(L"CNF is dark while this runs. To stop it, click its icon next to the clock.");
    CheckForCnf();
    SetTimer(window, 1, 500, nullptr);
    for (MSG message; GetMessageW(&message, nullptr, 0, 0) > 0;) DispatchMessageW(&message);
    FreeLibrary(g_dll);
    DeleteUnpackedFiles();
    return 0;
}
