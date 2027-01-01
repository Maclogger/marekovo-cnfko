// The DLL that "Marekovo CNFko.exe" loads into CNF. It is active for as long as "Marekovo CNFko.exe" runs: when that
// program ends, even if it crashes or is killed, CNF goes back to its normal look.
#include "dark-mode.h"

HMODULE g_dll;
volatile LONG g_threadStarted = 0;
HANDLE g_launcherArrived;
HANDLE volatile g_nextLauncher = nullptr;

const wchar_t* SettingsFile() {
    static wchar_t path[MAX_PATH];
    if (!*path) {
        GetModuleFileNameW(g_dll, path, MAX_PATH);
        wcscpy(wcsrchr(path, L'\\') + 1, L"settings.ini");
    }
    return path;
}

void StayDarkUntilExit(HANDLE launcher) {
    WaitForOlderVersion();
    MH_Initialize();
    PrepareDarkMode();
    MH_EnableHook(MH_ALL_HOOKS);
    StartDarkMode();
    WaitForSingleObject(launcher, INFINITE);
    CloseHandle(launcher);
    StopDarkMode();
    MH_DisableHook(MH_ALL_HOOKS);
    FinishDarkMode();
}

// Never ends: Windows removes the hooks that notice new windows when the thread that set them ends.
DWORD WINAPI DarkModeThread(void*) {
    for (;;) {
        WaitForSingleObject(g_launcherArrived, INFINITE);
        while (HANDLE launcher = InterlockedExchangePointer(&g_nextLauncher, nullptr)) StayDarkUntilExit(launcher);
    }
}

void StartThreadOnce() {
    if (InterlockedExchange(&g_threadStarted, 1)) return;
    g_launcherArrived = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    CloseHandle(CreateThread(nullptr, 0, DarkModeThread, nullptr, 0, nullptr));
}

// Windows calls this inside CNF. The start message carries a handle of the "Marekovo CNFko.exe" process.
extern "C" __declspec(dllexport) LRESULT CALLBACK CnfDarkStartHook(int code, WPARAM wParam, LPARAM lParam) {
    static UINT startMessage = RegisterWindowMessageW(L"CnfDark_Start");
    auto message = (CWPSTRUCT*)lParam;
    if (code == HC_ACTION && message->message == startMessage && message->wParam) {
        KeepCodeLoaded();
        InterlockedExchangePointer(&g_nextLauncher, (HANDLE)message->wParam);
        StartThreadOnce();
        SetEvent(g_launcherArrived);
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_dll = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
