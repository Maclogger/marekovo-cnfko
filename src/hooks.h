// Helpers for changing Windows functions and windows inside CNF. Function hooks come from MinHook.
#pragma once
#include <windows.h>
#include <commctrl.h>
#include "../third_party/minhook/include/MinHook.h"

const wchar_t* SettingsFile();

inline int ReadSetting(const wchar_t* name, int fallback) {
    return GetPrivateProfileIntW(L"CnfDark", name, fallback, SettingsFile());
}

inline void SaveSetting(const wchar_t* name, int value) {
    WritePrivateProfileStringW(L"CnfDark", name, value ? L"1" : L"0", SettingsFile());
}

using SubclassProc = LRESULT(CALLBACK*)(HWND, UINT, WPARAM, LPARAM, DWORD_PTR);

// Hooks are never removed, only switched off, so a second start finds the ones from the first.
struct FunctionHook { void* target; void* original; };
inline FunctionHook g_functionHooks[32];

template <typename Function>
bool SetFunctionHook(Function target, Function replacement, Function* original) {
    for (auto& hook : g_functionHooks) {
        if (!hook.target) {
            if (MH_CreateHook((void*)target, (void*)replacement, &hook.original) != MH_OK) return false;
            hook.target = (void*)target;
        }
        if (hook.target == (void*)target) {
            *original = (Function)hook.original;
            return true;
        }
    }
    return false;
}

inline LRESULT CALLBACK CallSubclassProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR proc,
                                         DWORD_PTR data) {
    if (message == WM_NCDESTROY) RemoveWindowSubclass(window, CallSubclassProc, proc);
    return ((SubclassProc)proc)(window, message, wParam, lParam, data);
}

// Windows allows subclassing only from the thread that owns the window, so the request is sent there.
struct SubclassRequest { SubclassProc proc; DWORD_PTR data; bool done; };

inline UINT SubclassMessage() {
    static UINT message = RegisterWindowMessageW(L"CnfDark_Subclass");
    return message;
}

inline void RunSubclassRequest(HWND window, SubclassRequest* request) {
    request->done = SetWindowSubclass(window, CallSubclassProc, (UINT_PTR)request->proc, request->data);
}

inline LRESULT CALLBACK SubclassRequestHook(int code, WPARAM wParam, LPARAM lParam) {
    auto message = (CWPSTRUCT*)lParam;
    if (code == HC_ACTION && message->message == SubclassMessage() && message->wParam == GetCurrentProcessId())
        RunSubclassRequest(message->hwnd, (SubclassRequest*)message->lParam);
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

inline bool SendSubclassRequest(HWND window, SubclassRequest request) {
    DWORD thread = GetWindowThreadProcessId(window, nullptr);
    if (thread == GetCurrentThreadId()) {
        RunSubclassRequest(window, &request);
    } else if (HHOOK hook = SetWindowsHookExW(WH_CALLWNDPROC, SubclassRequestHook, nullptr, thread)) {
        SendMessageW(window, SubclassMessage(), GetCurrentProcessId(), (LPARAM)&request);
        UnhookWindowsHookEx(hook);
    }
    return request.done;
}

inline bool SetWindowSubclassFromAnyThread(HWND window, SubclassProc proc, DWORD_PTR data) {
    return SendSubclassRequest(window, {proc, data, false});
}
