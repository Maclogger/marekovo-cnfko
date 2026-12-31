// The DLL that "Marekovo CNFko.exe" loads into CNF. It is active for as long as "Marekovo CNFko.exe" runs: when that
// program ends, even if it crashes or is killed, CNF goes back to its normal look.
#include "dark-mode.h"

HMODULE g_dll;
volatile LONG g_running = 0;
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

DWORD WINAPI DarkModeThread(void*) {
    do {
        while (HANDLE launcher = InterlockedExchangePointer(&g_nextLauncher, nullptr)) StayDarkUntilExit(launcher);
        InterlockedExchange(&g_running, 0);
    } while (g_nextLauncher && !InterlockedExchange(&g_running, 1));
    return 0;
}

// Windows calls this inside CNF. The start message carries a handle of the "Marekovo CNFko.exe" process.
extern "C" __declspec(dllexport) LRESULT CALLBACK CnfDarkStartHook(int code, WPARAM wParam, LPARAM lParam) {
    static UINT startMessage = RegisterWindowMessageW(L"CnfDark_Start");
    auto message = (CWPSTRUCT*)lParam;
    if (code == HC_ACTION && message->message == startMessage && message->wParam) {
        KeepCodeLoaded();
        InterlockedExchangePointer(&g_nextLauncher, (HANDLE)message->wParam);
        if (!InterlockedExchange(&g_running, 1)) CloseHandle(CreateThread(nullptr, 0, DarkModeThread, nullptr, 0, nullptr));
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
