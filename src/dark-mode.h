// The dark mode itself. It runs inside CNF.
//
// Nothing on disk is changed: CNF gets dark answers when it asks Windows for colours, and its
// standard controls get the dark style that Windows itself uses.
//
// Switch: click "Dark mode: ON/OFF" at the end of the CNF menu bar. The choice is remembered.

#pragma once
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <algorithm>
#include "hooks.h"

// ---------------------------------------------------------------- colours

constexpr COLORREF kPanel = RGB(43, 43, 43);
constexpr COLORREF kSurface = RGB(30, 30, 30);
constexpr COLORREF kText = RGB(230, 230, 230);
constexpr COLORREF kDisabledText = RGB(140, 140, 140);
constexpr COLORREF kBorder = RGB(80, 80, 80);
constexpr COLORREF kHover = RGB(65, 65, 65);
constexpr COLORREF kSelection = RGB(38, 79, 120);
constexpr int kSystemColorCount = 31;
constexpr UINT kToggleCommand = 0xDA27;

bool g_dark = true;
bool g_stopped = false;

// After dark mode stops, this code stays in CNF to correct dark colours that CNF remembered. When another
// version of the program starts later, only the newest one may act.
constexpr wchar_t kNewestVariable[] = L"CnfDarkNewest";

const wchar_t* OwnAddress() {
    static wchar_t text[20];
    if (!*text) wsprintfW(text, L"%p", (void*)&g_stopped);
    return text;
}

bool IsNewest() {
    wchar_t newest[20] = L"";
    GetEnvironmentVariableW(kNewestVariable, newest, ARRAYSIZE(newest));
    return !wcscmp(newest, OwnAddress());
}
UINT g_restyleMessage;
UINT g_restyleChildrenMessage;
UINT g_updateMenuBarMessage;
HBRUSH g_brushes[kSystemColorCount];

using GetSysColor_t = decltype(&GetSysColor);
GetSysColor_t GetSysColor_Original;

COLORREF DarkSystemColor(int index) {
    switch (index) {
        case COLOR_WINDOW: return kSurface;
        case COLOR_BTNFACE:
        case COLOR_MENU:
        case COLOR_MENUBAR:
        case COLOR_SCROLLBAR:
        case COLOR_INFOBK: return kPanel;
        case COLOR_APPWORKSPACE: return RGB(24, 24, 24);
        case COLOR_WINDOWTEXT:
        case COLOR_BTNTEXT:
        case COLOR_MENUTEXT:
        case COLOR_INFOTEXT:
        case COLOR_HIGHLIGHTTEXT: return kText;
        case COLOR_GRAYTEXT: return kDisabledText;
        case COLOR_HIGHLIGHT:
        case COLOR_MENUHILIGHT: return kSelection;
        case COLOR_HOTLIGHT: return RGB(100, 170, 255);
        case COLOR_BTNSHADOW:
        case COLOR_WINDOWFRAME:
        case COLOR_BTNHIGHLIGHT:
        case COLOR_3DLIGHT: return kBorder;
        case COLOR_3DDKSHADOW: return RGB(20, 20, 20);
        default: return GetSysColor_Original(index);
    }
}

HBRUSH DarkSystemBrush(int index) {
    HBRUSH& brush = g_brushes[index];
    // A program may delete a system brush (normally harmless), so check that ours still exists.
    if (!brush || GetObjectType(brush) != OBJ_BRUSH) brush = CreateSolidBrush(DarkSystemColor(index));
    return brush;
}

int Luminance(COLORREF c) { return (GetRValue(c) * 30 + GetGValue(c) * 59 + GetBValue(c) * 11) / 100; }

int LowestChannel(COLORREF c) { return std::min({GetRValue(c), GetGValue(c), GetBValue(c)}); }
int HighestChannel(COLORREF c) { return std::max({GetRValue(c), GetGValue(c), GetBValue(c)}); }
bool IsGrey(COLORREF c) { return HighestChannel(c) - LowestChannel(c) <= 12; }
bool IsLightGrey(COLORREF c) { return IsGrey(c) && LowestChannel(c) >= 0xC8; }

COLORREF ReadableText(COLORREF c) {
    if (Luminance(c) >= 110) return c;
    if (IsGrey(c)) return Luminance(c) < 70 ? kText : kDisabledText;
    return RGB((GetRValue(c) + 255) / 2, (GetGValue(c) + 255) / 2, (GetBValue(c) + 255) / 2);
}

// Row colours have a meaning in CNF (in XML Import, for example), so a light background becomes a dark one of
// the same hue: red stays red. Pastel colours get stronger, or they would all look grey. A colour that was
// stronger before is also stronger in the dark.
COLORREF DarkBackground(COLORREF c) {
    if (Luminance(c) < 90) return c;
    int low = LowestChannel(c), high = HighestChannel(c);
    if (IsGrey(c)) {  // white becomes the normal dark surface, a darker grey stands out from it
        int grey = GetRValue(kSurface) + (255 - high) * 2 / 5;
        return RGB(grey, grey, grey);
    }
    double lightness = (high + low) / 510.0;
    double saturation = 0.42 + (high - low) / 255.0 * 0.48;
    double darkLightness = 0.22 + (1 - lightness) * 0.3;
    double darkRange = darkLightness * 2 * saturation * 255;
    double darkLow = darkLightness * 255 - darkRange / 2;
    double channels[] = {(double)GetRValue(c), (double)GetGValue(c), (double)GetBValue(c)};
    for (double& channel : channels) channel = darkLow + (channel - low) / (high - low) * darkRange;
    COLORREF dark = RGB((int)channels[0], (int)channels[1], (int)channels[2]);
    double dim = std::min(1.0, 85.0 / std::max(Luminance(dark), 1));  // light text must stay readable
    return RGB((int)(channels[0] * dim), (int)(channels[1] * dim), (int)(channels[2] * dim));
}

// ---------------------------------------------------------------- hooks: colours and drawing

DWORD WINAPI GetSysColor_Hook(int index) {
    return g_dark ? DarkSystemColor(index) : GetSysColor_Original(index);
}

using GetSysColorBrush_t = decltype(&GetSysColorBrush);
GetSysColorBrush_t GetSysColorBrush_Original;
HBRUSH WINAPI GetSysColorBrush_Hook(int index) {
    return g_dark && index >= 0 && index < kSystemColorCount ? DarkSystemBrush(index)
                                                              : GetSysColorBrush_Original(index);
}

// CNF fills and writes the cells of some lists itself (Slovník), with its own colours. This is the thread that is
// doing so right now; the drawing functions below then replace the colours.
DWORD g_listCellThread = 0;
bool IsDrawingListCell() { return g_dark && g_listCellThread == GetCurrentThreadId(); }

using FillRect_t = decltype(&FillRect);
FillRect_t FillRect_Original;
int WINAPI FillRect_Hook(HDC dc, const RECT* rect, HBRUSH brush) {
    ULONG_PTR index = (ULONG_PTR)brush - 1;
    if (g_dark && index < kSystemColorCount) return FillRect_Original(dc, rect, DarkSystemBrush((int)index));
    LOGBRUSH info = {};
    if (!IsDrawingListCell() || !GetObjectW(brush, sizeof(info), &info) || info.lbStyle != BS_SOLID)
        return FillRect_Original(dc, rect, brush);
    HBRUSH dark = CreateSolidBrush(DarkBackground(info.lbColor));
    int result = FillRect_Original(dc, rect, dark);
    DeleteObject(dark);
    return result;
}

using SetColor_t = decltype(&SetTextColor);
SetColor_t SetTextColor_Original;
COLORREF WINAPI SetTextColor_Hook(HDC dc, COLORREF color) {
    return SetTextColor_Original(dc, IsDrawingListCell() && !(color & 0xFF000000) ? ReadableText(color) : color);
}

SetColor_t SetBkColor_Original;
COLORREF WINAPI SetBkColor_Hook(HDC dc, COLORREF color) {
    return SetBkColor_Original(dc, IsDrawingListCell() && !(color & 0xFF000000) ? DarkBackground(color) : color);
}

using DrawEdge_t = decltype(&DrawEdge);
DrawEdge_t DrawEdge_Original;
BOOL WINAPI DrawEdge_Hook(HDC dc, LPRECT rect, UINT edge, UINT flags) {
    if (!g_dark || !rect) return DrawEdge_Original(dc, rect, edge, flags);
    RECT r = *rect;
    HBRUSH line = DarkSystemBrush(COLOR_BTNSHADOW);
    if (flags & BF_MIDDLE) FillRect_Original(dc, &r, DarkSystemBrush(COLOR_BTNFACE));
    RECT sides[] = {{r.left, r.top, r.left + 1, r.bottom}, {r.left, r.top, r.right, r.top + 1},
                    {r.right - 1, r.top, r.right, r.bottom}, {r.left, r.bottom - 1, r.right, r.bottom}};
    UINT sideFlags[] = {BF_LEFT, BF_TOP, BF_RIGHT, BF_BOTTOM};
    for (int i = 0; i < 4; i++)
        if (flags & sideFlags[i]) FillRect_Original(dc, &sides[i], line);
    if (flags & BF_ADJUST) {
        int width = ((edge & BDR_OUTER) ? 1 : 0) + ((edge & BDR_INNER) ? 1 : 0);
        if (flags & BF_LEFT) rect->left += width;
        if (flags & BF_TOP) rect->top += width;
        if (flags & BF_RIGHT) rect->right -= width;
        if (flags & BF_BOTTOM) rect->bottom -= width;
    }
    return TRUE;
}

// The corner grip of the status bar.
using DrawFrameControl_t = decltype(&DrawFrameControl);
DrawFrameControl_t DrawFrameControl_Original;
BOOL WINAPI DrawFrameControl_Hook(HDC dc, LPRECT rect, UINT type, UINT state) {
    if (g_dark && type == DFC_SCROLL && (state & 0xFF) == DFCS_SCROLLSIZEGRIP)
        return FillRect_Original(dc, rect, DarkSystemBrush(COLOR_BTNFACE));
    return DrawFrameControl_Original(dc, rect, type, state);
}

// Scrollbars: use the ones of Explorer, which exist in dark.
using OpenNcThemeData_t = HTHEME(WINAPI*)(HWND, LPCWSTR);
OpenNcThemeData_t OpenNcThemeData_Original;
HTHEME WINAPI OpenNcThemeData_Hook(HWND window, LPCWSTR classes) {
    if (g_dark && classes && !lstrcmpiW(classes, L"ScrollBar"))
        return OpenNcThemeData_Original(nullptr, L"Explorer::ScrollBar");
    return OpenNcThemeData_Original(window, classes);
}

// Check boxes, radio buttons and group boxes have no dark text of their own.
using DrawThemeTextEx_t = decltype(&DrawThemeTextEx);
DrawThemeTextEx_t DrawThemeTextEx_Original;

bool HasDarkText(HTHEME theme, int part, int state) {
    COLORREF color = 0;
    return FAILED(GetThemeColor(theme, part, state, 3803 /* TMT_TEXTCOLOR */, &color)) || Luminance(color) < 110;
}

HRESULT WINAPI DrawThemeTextEx_Hook(HTHEME theme, HDC dc, int part, int state, LPCWSTR text, int length,
                                    DWORD flags, LPRECT rect, const DTTOPTS* options) {
    if (!g_dark || !HasDarkText(theme, part, state) || (options && (options->dwFlags & DTT_TEXTCOLOR)))
        return DrawThemeTextEx_Original(theme, dc, part, state, text, length, flags, rect, options);
    DTTOPTS dark = {sizeof(dark)};
    if (options) dark = *options;
    dark.dwFlags |= DTT_TEXTCOLOR;
    COLORREF themed = 0;
    GetThemeColor(theme, part, state, 3803, &themed);
    dark.crText = Luminance(themed) > 70 ? kDisabledText : kText;
    return DrawThemeTextEx_Original(theme, dc, part, state, text, length, flags, rect, &dark);
}

using DrawThemeText_t = decltype(&DrawThemeText);
DrawThemeText_t DrawThemeText_Original;
HRESULT WINAPI DrawThemeText_Hook(HTHEME theme, HDC dc, int part, int state, LPCWSTR text, int length,
                                  DWORD flags, DWORD flags2, LPCRECT rect) {
    if (!g_dark || !rect || !HasDarkText(theme, part, state))
        return DrawThemeText_Original(theme, dc, part, state, text, length, flags, flags2, rect);
    RECT copy = *rect;
    return DrawThemeTextEx_Hook(theme, dc, part, state, text, length, flags, &copy, nullptr);
}

// ---------------------------------------------------------------- menu bar (undocumented messages)

constexpr UINT WM_UAHDRAWMENU = 0x0091;
constexpr UINT WM_UAHDRAWMENUITEM = 0x0092;
struct UahMenu { HMENU menu; HDC dc; DWORD flags; };
struct UahMenuItem { int position; DWORD metrics[8]; DWORD popupMetrics[5]; };
struct UahDrawMenuItem { DRAWITEMSTRUCT dis; UahMenu menu; UahMenuItem item; };

void DrawMenuBarBackground(HWND window, UahMenu* menu) {
    MENUBARINFO info = {sizeof(info)};
    RECT windowRect;
    if (!GetMenuBarInfo(window, OBJID_MENU, 0, &info) || !GetWindowRect(window, &windowRect)) return;
    OffsetRect(&info.rcBar, -windowRect.left, -windowRect.top);
    info.rcBar.top -= 1;
    FillRect_Original(menu->dc, &info.rcBar, DarkSystemBrush(COLOR_MENUBAR));
}

const wchar_t* MdiButtonGlyph(HBITMAP bitmap) {  // characters of the Marlett font
    if (bitmap == HBMMENU_MBAR_RESTORE) return L"2";
    if (bitmap == HBMMENU_MBAR_MINIMIZE || bitmap == HBMMENU_MBAR_MINIMIZE_D) return L"0";
    if (bitmap == HBMMENU_MBAR_CLOSE || bitmap == HBMMENU_MBAR_CLOSE_D) return L"r";
    return nullptr;
}

bool DrawMenuBarItem(UahDrawMenuItem* draw) {
    wchar_t text[256] = L"";
    MENUITEMINFOW info = {sizeof(info), MIIM_STRING | MIIM_BITMAP};
    info.dwTypeData = text;
    info.cch = 255;
    if (!GetMenuItemInfoW(draw->menu.menu, draw->item.position, TRUE, &info)) return false;
    const wchar_t* glyph = MdiButtonGlyph(info.hbmpItem);
    if (!glyph && !text[0]) return false;

    UINT state = draw->dis.itemState;
    bool active = state & (ODS_HOTLIGHT | ODS_SELECTED);
    HDC dc = draw->menu.dc;
    HBRUSH hover = CreateSolidBrush(kHover);
    FillRect_Original(dc, &draw->dis.rcItem, active ? hover : DarkSystemBrush(COLOR_MENUBAR));
    DeleteObject(hover);

    HFONT font = nullptr;
    HGDIOBJ oldFont = nullptr;
    if (glyph) {
        int size = (draw->dis.rcItem.bottom - draw->dis.rcItem.top) / 2;
        font = CreateFontW(-size, 0, 0, 0, FW_NORMAL, 0, 0, 0, SYMBOL_CHARSET, 0, 0, 0, 0, L"Marlett");
        oldFont = SelectObject(dc, font);
    }
    int oldMode = SetBkMode(dc, TRANSPARENT);
    COLORREF oldColor = SetTextColor(dc, state & (ODS_GRAYED | ODS_DISABLED) ? kDisabledText : kText);
    UINT flags = DT_CENTER | DT_SINGLELINE | DT_VCENTER | (state & ODS_NOACCEL ? DT_HIDEPREFIX : 0);
    DrawTextW(dc, glyph ? glyph : text, -1, &draw->dis.rcItem, flags);
    SetTextColor(dc, oldColor);
    SetBkMode(dc, oldMode);
    if (font) {
        SelectObject(dc, oldFont);
        DeleteObject(font);
    }
    return true;
}

// Windows draws a light line under the menu bar.
void HideLineUnderMenuBar(HWND window) {
    MENUBARINFO info = {sizeof(info)};
    if (!GetMenu(window) || !GetMenuBarInfo(window, OBJID_MENU, 0, &info)) return;
    RECT windowRect;
    GetWindowRect(window, &windowRect);
    RECT line = {info.rcBar.left - windowRect.left, info.rcBar.bottom - windowRect.top,
                 info.rcBar.right - windowRect.left, info.rcBar.bottom - windowRect.top + 1};
    HDC dc = GetWindowDC(window);
    FillRect_Original(dc, &line, DarkSystemBrush(COLOR_MENUBAR));
    ReleaseDC(window, dc);
}

// ---------------------------------------------------------------- windows

bool ClassIs(HWND window, const wchar_t* name) {
    wchar_t actual[64] = L"";
    GetClassNameW(window, actual, 64);
    return !lstrcmpiW(actual, name);
}

// The built-in browser (ESL editor) and helper windows are left alone.
// Drop-down menus (#32768) have their own DropDownMenuProc.
bool IsForeignWindow(HWND window) {
    wchar_t name[64] = L"";
    GetClassNameW(window, name, 64);
    for (const wchar_t* prefix : {L"#32768", L"SysShadow", L"Chrome_", L"Base_", L"IME", L"MSCTFIME", L"GDI+",
                                  L"Intermediate D3D", L"Cef"})
        if (!wcsncmp(name, prefix, wcslen(prefix))) return true;
    return false;
}

const wchar_t* DarkThemeFor(HWND window) {
    // A themed text field fills the space around its text with white. Multi-line ones need a theme for
    // their scrollbars.
    if (ClassIs(window, L"Edit") && !(GetWindowLongW(window, GWL_STYLE) & ES_MULTILINE)) return L"";
    if (ClassIs(window, L"ComboBox") || ClassIs(window, L"ComboBoxEx32")) return L"DarkMode_CFD";
    if (ClassIs(window, L"SysHeader32")) return L"DarkMode_ItemsView";
    if (ClassIs(window, L"msctls_statusbar32") || ClassIs(window, L"SysTabControl32")) return L"";
    for (const wchar_t* control : {L"Button", L"Edit", L"ListBox", L"ComboLBox", L"ScrollBar", L"msctls_updown32",
                                   L"tooltips_class32", L"msctls_progress32", L"ToolbarWindow32", L"RichEdit20W"})
        if (ClassIs(window, control)) return L"DarkMode_Explorer";
    return nullptr;  // not a control; a theme on the main window would keep its drop-down menus light
}

void StyleList(HWND window) {
    bool list = ClassIs(window, L"SysListView32"), tree = ClassIs(window, L"SysTreeView32");
    COLORREF back = g_dark ? kSurface : GetSysColor_Original(COLOR_WINDOW);
    COLORREF text = g_dark ? kText : GetSysColor_Original(COLOR_WINDOWTEXT);
    if (list) {
        SendMessageW(window, LVM_SETBKCOLOR, 0, back);
        SendMessageW(window, LVM_SETTEXTBKCOLOR, 0, back);
        SendMessageW(window, LVM_SETTEXTCOLOR, 0, text);
    } else if (tree) {
        SendMessageW(window, TVM_SETBKCOLOR, 0, g_dark ? back : (COLORREF)-1);
        SendMessageW(window, TVM_SETTEXTCOLOR, 0, g_dark ? text : (COLORREF)-1);
    }
}

bool HasToggleInMenuBar(HMENU menu) { return GetMenuState(menu, kToggleCommand, MF_BYCOMMAND) != (UINT)-1; }

void UpdateToggleInMenuBar(HWND window) {
    HMENU menu = GetMenu(window);
    if (!menu) return;
    DeleteMenu(menu, kToggleCommand, MF_BYCOMMAND);
    if (!g_stopped) {
        // Keep it before the minimize/restore/close buttons of a maximized inner window.
        int position = 0, count = GetMenuItemCount(menu);
        while (position < count && GetSubMenu(menu, position)) position++;
        InsertMenuW(menu, position, MF_BYPOSITION | MF_STRING, kToggleCommand,
                    g_dark ? L"Dark mode: ON" : L"Dark mode: OFF");
    }
    DrawMenuBar(window);
}

void StyleTopLevelWindow(HWND window) {
    LONG style = GetWindowLongW(window, GWL_STYLE);
    if ((style & WS_CHILD) || (style & WS_CAPTION) != WS_CAPTION) return;
    BOOL dark = g_dark;
    DwmSetWindowAttribute(window, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
    UpdateToggleInMenuBar(window);
}

// Lists and trees keep the theme CNF gave them: another one would change their cell padding.
bool KeepsOwnTheme(HWND window) { return ClassIs(window, L"SysListView32") || ClassIs(window, L"SysTreeView32"); }

void StyleWindow(HWND window) {
    using AllowDark_t = bool(WINAPI*)(HWND, bool);
    static AllowDark_t allowDark =
        (AllowDark_t)GetProcAddress(GetModuleHandleW(L"uxtheme.dll"), MAKEINTRESOURCEA(133));
    if (allowDark) allowDark(window, g_dark);
    if (KeepsOwnTheme(window)) {
        SendMessageW(window, WM_THEMECHANGED, 0, 0);
    } else if (g_dark) {
        const wchar_t* theme = DarkThemeFor(window);
        SetWindowTheme(window, theme, theme && !*theme ? L"" : nullptr);
    } else {
        SetWindowTheme(window, nullptr, nullptr);
    }
    StyleList(window);
    StyleTopLevelWindow(window);
    SetWindowPos(window, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME);
}

void SetMenusDark(bool dark) {
    HMODULE uxtheme = GetModuleHandleW(L"uxtheme.dll");
    using SetPreferredAppMode_t = int(WINAPI*)(int);
    using FlushMenuThemes_t = void(WINAPI*)();
    auto setMode = (SetPreferredAppMode_t)GetProcAddress(uxtheme, MAKEINTRESOURCEA(135));
    auto flush = (FlushMenuThemes_t)GetProcAddress(uxtheme, MAKEINTRESOURCEA(136));
    auto refresh = (FlushMenuThemes_t)GetProcAddress(uxtheme, MAKEINTRESOURCEA(104));
    if (setMode) setMode(dark ? 2 /* force dark */ : 0);
    if (refresh) refresh();
    if (flush) flush();
}

BOOL CALLBACK RestyleChild(HWND window, LPARAM) {
    SendMessageTimeoutW(window, g_restyleMessage, 0, 0, SMTO_ABORTIFHUNG, 2000, nullptr);
    return TRUE;
}

BOOL CALLBACK RestyleTopLevel(HWND window, LPARAM) {
    DWORD process;
    GetWindowThreadProcessId(window, &process);
    if (process == GetCurrentProcessId() && !IsForeignWindow(window)) {
        RestyleChild(window, 0);
        EnumChildWindows(window, RestyleChild, 0);
    }
    return TRUE;
}

BOOL CALLBACK RedrawTopLevel(HWND window, LPARAM) {
    DWORD process;
    GetWindowThreadProcessId(window, &process);
    if (process == GetCurrentProcessId() && !IsForeignWindow(window))
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    return TRUE;
}

// Restyling one control can wipe out a transparent one next to it (the buttons in XML Import), so everything
// is drawn once more when the restyling has settled.
DWORD WINAPI RedrawLater(void*) {
    for (DWORD wait : {200, 800}) {  // soon, so that it looks right quickly, and again after the last repaints
        Sleep(wait);
        EnumWindows(RedrawTopLevel, 0);
    }
    return 0;
}

void RestyleAllWindows() {
    EnumWindows(RestyleTopLevel, 0);
    if (HANDLE thread = CreateThread(nullptr, 0, RedrawLater, nullptr, 0, nullptr)) CloseHandle(thread);
}

void Toggle() {
    g_dark = !g_dark;
    SaveSetting(L"DarkModeEnabled", g_dark);
    SetMenusDark(g_dark);
    RestyleAllWindows();
}

// Sunken borders are drawn by Windows in light colours; paint over them.
void DrawDarkBorder(HWND window) {
    LONG ex = GetWindowLongW(window, GWL_EXSTYLE);
    bool client = ex & WS_EX_CLIENTEDGE;
    if (!client && !(ex & WS_EX_STATICEDGE)) return;
    RECT r;
    GetWindowRect(window, &r);
    OffsetRect(&r, -r.left, -r.top);
    HDC dc = GetWindowDC(window);
    FrameRect(dc, &r, DarkSystemBrush(COLOR_BTNSHADOW));
    if (client) {
        InflateRect(&r, -1, -1);
        FrameRect(dc, &r, DarkSystemBrush(COLOR_WINDOW));
    }
    ReleaseDC(window, dc);
}

bool IsPictureButton(HWND window) {
    return (GetWindowLongW(window, GWL_STYLE) & (BS_ICON | BS_BITMAP)) && ClassIs(window, L"Button");
}

// Changes every pixel of an area that CNF has already drawn. Pixels are 0xRRGGBB.
// `recolor` gets the pixel and the first pixel of the area, which is its background.
void RecolorPixels(HDC dc, const RECT& area, DWORD (*recolor)(DWORD pixel, DWORD background)) {
    int width = area.right - area.left, height = area.bottom - area.top;
    if (width <= 0 || height <= 0) return;
    BITMAPINFO info = {{sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB}};
    DWORD* pixels = nullptr;
    HDC copy = CreateCompatibleDC(dc);
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void**)&pixels, nullptr, 0);
    if (bitmap) {
        HGDIOBJ old = SelectObject(copy, bitmap);
        BitBlt(copy, 0, 0, width, height, dc, area.left, area.top, SRCCOPY);
        GdiFlush();
        DWORD background = pixels[0] & 0xFFFFFF;
        for (int i = 0; i < width * height; i++) pixels[i] = recolor(pixels[i] & 0xFFFFFF, background);
        BitBlt(dc, area.left, area.top, width, height, copy, 0, 0, SRCCOPY);
        SelectObject(copy, old);
        DeleteObject(bitmap);
    }
    DeleteDC(copy);
}

// Black lines in toolbar pictures would disappear on a dark button, so make them light.
DWORD LightenBlack(DWORD pixel, DWORD) { return HighestChannel(pixel) < 24 ? 0xE6E6E6 : pixel; }

void LightenBlackPixels(HWND window) {
    RECT r;
    GetClientRect(window, &r);
    HDC dc = GetDC(window);
    RecolorPixels(dc, r, LightenBlack);
    ReleaseDC(window, dc);
}

// CNF draws its drop-down menus itself: black text on white, light blue under the mouse.
// The background becomes dark, black becomes light, and smoothed text edges stay in between.
DWORD DarkenMenuPixel(DWORD pixel, DWORD background) {
    int dark = background == 0xFFFFFF ? GetRValue(kPanel) : GetRValue(kHover), light = GetRValue(kText);
    DWORD result = 0;
    for (int shift : {0, 8, 16}) {
        int channel = pixel >> shift & 0xFF, full = std::max<int>(background >> shift & 0xFF, 1);
        result |= (DWORD)(light - (light - dark) * std::min(channel, full) / full) << shift;
    }
    return result;
}

// Around the items of a drop-down menu Windows leaves a light border.
void DrawMenuBorder(HWND window, HDC dc) {
    RECT outer, inner;
    GetWindowRect(window, &outer);
    GetClientRect(window, &inner);
    MapWindowPoints(window, nullptr, (POINT*)&inner, 2);
    OffsetRect(&inner, -outer.left, -outer.top);
    OffsetRect(&outer, -outer.left, -outer.top);
    int saved = SaveDC(dc);
    ExcludeClipRect(dc, inner.left, inner.top, inner.right, inner.bottom);
    FillRect_Original(dc, &outer, DarkSystemBrush(COLOR_MENU));
    FrameRect(dc, &outer, DarkSystemBrush(COLOR_BTNSHADOW));
    RestoreDC(dc, saved);
}

LRESULT CALLBACK DropDownMenuProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam, DWORD_PTR) {
    LRESULT result = DefSubclassProc(window, message, wParam, lParam);
    if (!g_dark) return result;
    if (message == WM_PRINT && (lParam & PRF_NONCLIENT)) DrawMenuBorder(window, (HDC)wParam);
    if (message == WM_NCPAINT) {
        HDC dc = GetWindowDC(window);
        DrawMenuBorder(window, dc);
        ReleaseDC(window, dc);
    }
    return result;
}

// Windows draws disabled labels embossed, with a white shadow.
bool IsDisabledLabel(HWND window) {
    LONG style = GetWindowLongW(window, GWL_STYLE);
    return (style & WS_DISABLED) && (style & SS_TYPEMASK) <= SS_RIGHT && ClassIs(window, L"Static");
}

void DrawDisabledLabel(HWND window) {
    wchar_t text[512] = L"";
    GetWindowTextW(window, text, 512);
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(window, &paint);
    RECT r;
    GetClientRect(window, &r);
    FillRect_Original(dc, &r, DarkSystemBrush(COLOR_BTNFACE));
    HGDIOBJ oldFont = SelectObject(dc, (HFONT)SendMessageW(window, WM_GETFONT, 0, 0));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, kDisabledText);
    LONG style = GetWindowLongW(window, GWL_STYLE);
    UINT align = (style & SS_TYPEMASK) == SS_CENTER ? DT_CENTER : (style & SS_TYPEMASK) == SS_RIGHT ? DT_RIGHT : DT_LEFT;
    if (style & SS_CENTERIMAGE) align |= DT_SINGLELINE | DT_VCENTER;
    DrawTextW(dc, text, -1, &r, align | DT_WORDBREAK | (style & SS_NOPREFIX ? DT_NOPREFIX : 0));
    SelectObject(dc, oldFont);
    EndPaint(window, &paint);
}

LRESULT DarkControlColors(UINT message, HDC dc, HWND control, LRESULT brush) {
    COLORREF back = GetBkColor(dc);
    bool input = message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX;
    LOGBRUSH info = {};
    GetObjectW((HGDIOBJ)brush, sizeof(info), &info);
    bool lightBrush = info.lbStyle == BS_SOLID && IsLightGrey(info.lbColor);
    if (IsLightGrey(back) || lightBrush || !brush) {
        int index = input ? COLOR_WINDOW : COLOR_BTNFACE;
        SetBkColor(dc, DarkSystemColor(index));
        SetTextColor(dc, ReadableText(GetTextColor(dc)));
        return (LRESULT)DarkSystemBrush(index);
    }
    // A coloured label. Without text it is probably a colour sample, which must show the real colour.
    if (message == WM_CTLCOLORSTATIC && info.lbStyle == BS_SOLID && GetWindowTextLengthW(control)) {
        back = DarkBackground(info.lbColor);
        SetBkColor(dc, back);
        SetDCBrushColor(dc, back);
        brush = (LRESULT)GetStockObject(DC_BRUSH);
    }
    if (Luminance(back) < 110) SetTextColor(dc, ReadableText(GetTextColor(dc)));
    return brush;
}

// CNF may have kept one of our dark brushes from before dark mode was switched off.
LRESULT LightControlColors(HDC dc, LRESULT brush) {
    LOGBRUSH info = {};
    GetObjectW((HGDIOBJ)brush, sizeof(info), &info);
    for (int index : {COLOR_BTNFACE, COLOR_WINDOW}) {
        if (info.lbStyle != BS_SOLID || info.lbColor != DarkSystemColor(index)) continue;
        SetBkColor(dc, GetSysColor_Original(index));
        return (LRESULT)GetSysColorBrush_Original(index);
    }
    return brush;
}

LRESULT DarkCustomDraw(NMHDR* header, LRESULT result) {
    if (ClassIs(header->hwndFrom, L"SysHeader32")) {
        auto draw = (NMCUSTOMDRAW*)header;
        if (draw->dwDrawStage == CDDS_PREPAINT) return result | CDRF_NOTIFYITEMDRAW;
        if (draw->dwDrawStage == CDDS_ITEMPREPAINT) SetTextColor(draw->hdc, kText);
        return result;
    }
    COLORREF *text = nullptr, *back = nullptr;
    DWORD stage = ((NMCUSTOMDRAW*)header)->dwDrawStage;
    if (ClassIs(header->hwndFrom, L"SysListView32")) {
        text = &((NMLVCUSTOMDRAW*)header)->clrText;
        back = &((NMLVCUSTOMDRAW*)header)->clrTextBk;
    } else if (ClassIs(header->hwndFrom, L"SysTreeView32")) {
        text = &((NMTVCUSTOMDRAW*)header)->clrText;
        back = &((NMTVCUSTOMDRAW*)header)->clrTextBk;
    }
    if (text && (stage & CDDS_ITEMPREPAINT) == CDDS_ITEMPREPAINT) {
        if (!(*back & 0xFF000000)) *back = DarkBackground(*back);
        if (!(*text & 0xFF000000)) *text = ReadableText(*text);
    }
    return result;
}

bool HasSystemColorBackground(HWND window) {
    ULONG_PTR brush = GetClassLongPtrW(window, GCLP_HBRBACKGROUND);
    return brush && brush <= kSystemColorCount;
}

// A Windows message box: only an icon, a text (id 0xFFFF) and buttons. Other dialogs of this class, such as
// "Open file", contain more.
bool IsMessageBox(HWND window) {
    if (!ClassIs(window, L"#32770") || !GetDlgItem(window, 0xFFFF)) return false;
    for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT))
        if (!ClassIs(child, L"Static") && !ClassIs(child, L"Button")) return false;
    return true;
}

LRESULT CALLBACK DarkWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam, DWORD_PTR) {
    if (g_stopped && !IsNewest()) return DefSubclassProc(window, message, wParam, lParam);
    if (message == g_restyleMessage) {
        StyleWindow(window);
        return 0;
    }
    if (message == g_restyleChildrenMessage) {
        EnumChildWindows(window, RestyleChild, 0);
        return 0;
    }
    if (message == g_updateMenuBarMessage) {
        UpdateToggleInMenuBar(window);
        return 0;
    }
    // CNF replaced its menu bar: put the switch back.
    if (message == WM_NCPAINT && !g_stopped && !(GetWindowLongW(window, GWL_STYLE) & WS_CHILD)) {
        HMENU menu = GetMenu(window);
        if (menu && !HasToggleInMenuBar(menu)) PostMessageW(window, g_updateMenuBarMessage, 0, 0);
    }
    if (message == WM_COMMAND && wParam == kToggleCommand && !lParam) {
        Toggle();
        return 0;
    }
    if (!g_dark) {
        LRESULT result = DefSubclassProc(window, message, wParam, lParam);
        bool colors = message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC;
        return colors ? LightControlColors((HDC)wParam, result) : result;
    }

    switch (message) {
        case WM_PAINT:
            if (IsMessageBox(window)) {  // it would draw a light strip behind its buttons
                PAINTSTRUCT paint;
                HDC dc = BeginPaint(window, &paint);
                FillRect_Original(dc, &paint.rcPaint, DarkSystemBrush(COLOR_BTNFACE));
                EndPaint(window, &paint);
                return 0;
            }
            if (IsDisabledLabel(window)) {
                DrawDisabledLabel(window);
                return 0;
            }
            if (IsPictureButton(window)) {
                LRESULT result = DefSubclassProc(window, message, wParam, lParam);
                LightenBlackPixels(window);
                return result;
            }
            break;
        case WM_ERASEBKGND:
            if (ClassIs(window, L"Edit")) {  // the space around the text lines
                bool input = IsWindowEnabled(window) && !(GetWindowLongW(window, GWL_STYLE) & ES_READONLY);
                LRESULT brush = SendMessageW(GetParent(window), input ? WM_CTLCOLOREDIT : WM_CTLCOLORSTATIC, wParam,
                                             (LPARAM)window);
                RECT r;
                GetClientRect(window, &r);
                if (brush && FillRect_Original((HDC)wParam, &r, (HBRUSH)brush)) return 1;
            }
            // Lists and trees paint their own background. Erasing it here too would make them flicker.
            if (HasSystemColorBackground(window) && !KeepsOwnTheme(window)) {
                RECT r;
                GetClientRect(window, &r);
                int index = (int)GetClassLongPtrW(window, GCLP_HBRBACKGROUND) - 1;
                FillRect_Original((HDC)wParam, &r, DarkSystemBrush(index));
                return 1;
            }
            break;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLORDLG:
            return DarkControlColors(message, (HDC)wParam, (HWND)lParam,
                                     DefSubclassProc(window, message, wParam, lParam));
        case WM_NOTIFY:
            if (((NMHDR*)lParam)->code == NM_CUSTOMDRAW) {
                auto header = (NMHDR*)lParam;
                DWORD previous = g_listCellThread;
                g_listCellThread = KeepsOwnTheme(header->hwndFrom) ? GetCurrentThreadId() : 0;
                LRESULT result = DefSubclassProc(window, message, wParam, lParam);
                g_listCellThread = previous;
                return DarkCustomDraw(header, result);
            }
            break;
        case WM_DRAWITEM: {
            DRAWITEMSTRUCT item = *(DRAWITEMSTRUCT*)lParam;  // a copy: CNF changes the original while drawing
            if (item.CtlType != ODT_MENU) break;
            int saved = SaveDC(item.hDC);
            LRESULT result = DefSubclassProc(window, message, wParam, lParam);
            RestoreDC(item.hDC, saved);
            RecolorPixels(item.hDC, item.rcItem, DarkenMenuPixel);
            return result;
        }
        case WM_UAHDRAWMENU:
            DrawMenuBarBackground(window, (UahMenu*)lParam);
            return 0;
        case WM_UAHDRAWMENUITEM:
            if (DrawMenuBarItem((UahDrawMenuItem*)lParam)) return 0;
            break;
        case WM_NCPAINT:
        case WM_NCACTIVATE: {
            LRESULT result = DefSubclassProc(window, message, wParam, lParam);
            HideLineUnderMenuBar(window);
            DrawDarkBorder(window);
            return result;
        }
        case LVM_SETBKCOLOR:
        case LVM_SETTEXTBKCOLOR:
            if (ClassIs(window, L"SysListView32") && !(lParam & 0xFF000000) && IsLightGrey((COLORREF)lParam))
                lParam = kSurface;
            break;
        case LVM_SETTEXTCOLOR:
            if (ClassIs(window, L"SysListView32")) lParam = ReadableText((COLORREF)lParam);
            break;
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

// Hidden helper windows are never drawn, so they are left alone.
bool IsMessageOnlyWindow(HWND window) {
    HWND root = GetAncestor(window, GA_ROOT);
    HWND parent = GetAncestor(root ? root : window, GA_PARENT);
    return parent && parent != GetDesktopWindow();
}

void Attach(HWND window) {
    if (!window || IsMessageOnlyWindow(window)) return;
    if (ClassIs(window, L"#32768"))
        SetWindowSubclassFromAnyThread(window, DropDownMenuProc, 0);
    if (!IsForeignWindow(window))
        SetWindowSubclassFromAnyThread(window, DarkWindowProc, 0);
}

// ---------------------------------------------------------------- finding new windows

constexpr int kMaxThreads = 64;
struct ThreadHook { DWORD thread; HHOOK hook; } g_threadHooks[kMaxThreads];
SRWLOCK g_threadHooksLock = SRWLOCK_INIT;

LRESULT CALLBACK AfterMessage(int code, WPARAM wParam, LPARAM lParam) {
    auto message = (CWPRETSTRUCT*)lParam;
    if (code == HC_ACTION && message->message == WM_CREATE && message->lResult != -1 && (!g_stopped || IsNewest())) {
        Attach(message->hwnd);
        if (!g_stopped && !IsForeignWindow(message->hwnd) && !IsMessageOnlyWindow(message->hwnd) &&
            (g_dark || !(GetWindowLongW(message->hwnd, GWL_STYLE) & WS_CHILD)))
            SendMessageW(message->hwnd, g_restyleMessage, 0, 0);
    }
    // Some controls are painted before they are styled, so style a dialog again once it is shown.
    if (code == HC_ACTION && message->message == WM_SHOWWINDOW && message->wParam && g_dark &&
        (ClassIs(message->hwnd, L"WL_Dlg") || ClassIs(message->hwnd, L"#32770")))
        PostMessageW(message->hwnd, g_restyleChildrenMessage, 0, 0);
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

void WatchThread(DWORD thread) {
    AcquireSRWLockExclusive(&g_threadHooksLock);
    for (auto& entry : g_threadHooks) {
        if (entry.thread == thread) break;
        if (!entry.thread) {
            entry.hook = SetWindowsHookExW(WH_CALLWNDPROCRET, AfterMessage, nullptr, thread);
            if (entry.hook) entry.thread = thread;
            break;
        }
    }
    ReleaseSRWLockExclusive(&g_threadHooksLock);
}

using CreateWindowExW_t = decltype(&CreateWindowExW);
CreateWindowExW_t CreateWindowExW_Original;
HWND WINAPI CreateWindowExW_Hook(DWORD ex, LPCWSTR cls, LPCWSTR name, DWORD style, int x, int y, int w, int h,
                                 HWND parent, HMENU menu, HINSTANCE instance, LPVOID param) {
    bool browser = !IS_INTRESOURCE(cls) && (!wcsncmp(cls, L"Chrome_", 7) || !wcsncmp(cls, L"Base_", 5));
    if (!browser && !g_stopped) WatchThread(GetCurrentThreadId());
    return CreateWindowExW_Original(ex, cls, name, style, x, y, w, h, parent, menu, instance, param);
}

using CreateWindowExA_t = decltype(&CreateWindowExA);
CreateWindowExA_t CreateWindowExA_Original;
HWND WINAPI CreateWindowExA_Hook(DWORD ex, LPCSTR cls, LPCSTR name, DWORD style, int x, int y, int w, int h,
                                 HWND parent, HMENU menu, HINSTANCE instance, LPVOID param) {
    if (!g_stopped) WatchThread(GetCurrentThreadId());
    return CreateWindowExA_Original(ex, cls, name, style, x, y, w, h, parent, menu, instance, param);
}

BOOL CALLBACK AttachExistingChild(HWND window, LPARAM) {
    Attach(window);
    return TRUE;
}

BOOL CALLBACK AttachExisting(HWND window, LPARAM) {
    DWORD process, thread = GetWindowThreadProcessId(window, &process);
    if (process != GetCurrentProcessId() || IsForeignWindow(window)) return TRUE;
    WatchThread(thread);
    Attach(window);
    EnumChildWindows(window, AttachExistingChild, 0);
    return TRUE;
}

// ---------------------------------------------------------------- start and stop

// Keeps this code in memory until CNF closes, even after dark mode is stopped. Otherwise CNF
// crashes if it is still using it then, for example while a dialog is open.
void KeepCodeLoaded() {
    HMODULE self;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                       (LPCWSTR)&KeepCodeLoaded, &self);
}

// An older version that is just stopping still has to take back its hooks. Ours would be removed along with them.
// A hooked function starts with a jump (0xE9).
void WaitForOlderVersion() {
    for (int i = 0; i < 100 && *(volatile BYTE*)GetSysColor == 0xE9; i++) Sleep(50);
}

void PrepareDarkMode() {
    KeepCodeLoaded();
    // The code stays loaded, so after stopping and starting again this still has its old value.
    g_stopped = false;
    SetEnvironmentVariableW(kNewestVariable, OwnAddress());
    g_dark = ReadSetting(L"DarkModeEnabled", 1);
    g_restyleMessage = RegisterWindowMessageW(L"CnfDarkMode_Restyle");
    g_updateMenuBarMessage = RegisterWindowMessageW(L"CnfDarkMode_UpdateMenuBar");
    g_restyleChildrenMessage = RegisterWindowMessageW(L"CnfDarkMode_RestyleChildren");
    HMODULE uxtheme = LoadLibraryW(L"uxtheme.dll");
    if (auto openNcThemeData = (OpenNcThemeData_t)GetProcAddress(uxtheme, MAKEINTRESOURCEA(49)))
        SetFunctionHook(openNcThemeData, OpenNcThemeData_Hook, &OpenNcThemeData_Original);
    SetFunctionHook(GetSysColor, GetSysColor_Hook, &GetSysColor_Original);
    SetFunctionHook(GetSysColorBrush, GetSysColorBrush_Hook, &GetSysColorBrush_Original);
    SetFunctionHook(FillRect, FillRect_Hook, &FillRect_Original);
    SetFunctionHook(SetTextColor, SetTextColor_Hook, &SetTextColor_Original);
    SetFunctionHook(SetBkColor, SetBkColor_Hook, &SetBkColor_Original);
    SetFunctionHook(DrawEdge, DrawEdge_Hook, &DrawEdge_Original);
    SetFunctionHook(DrawFrameControl, DrawFrameControl_Hook, &DrawFrameControl_Original);
    SetFunctionHook(DrawThemeText, DrawThemeText_Hook, &DrawThemeText_Original);
    SetFunctionHook(DrawThemeTextEx, DrawThemeTextEx_Hook, &DrawThemeTextEx_Original);
    SetFunctionHook(CreateWindowExW, CreateWindowExW_Hook, &CreateWindowExW_Original);
    SetFunctionHook(CreateWindowExA, CreateWindowExA_Hook, &CreateWindowExA_Original);
}

void StartDarkMode() {
    SetMenusDark(g_dark);
    EnumWindows(AttachExisting, 0);
    RestyleAllWindows();
}

void StopDarkMode() {
    g_stopped = true;
    g_dark = false;
    SetMenusDark(false);
    RestyleAllWindows();
}

// The hooks are gone now. Code that is still running must call Windows directly.
void FinishDarkMode() {
    GetSysColor_Original = GetSysColor;
    GetSysColorBrush_Original = GetSysColorBrush;
    FillRect_Original = FillRect;
    SetTextColor_Original = SetTextColor;
    SetBkColor_Original = SetBkColor;
    DrawEdge_Original = DrawEdge;
    DrawFrameControl_Original = DrawFrameControl;
    DrawThemeText_Original = DrawThemeText;
    DrawThemeTextEx_Original = DrawThemeTextEx;
    CreateWindowExW_Original = CreateWindowExW;
    CreateWindowExA_Original = CreateWindowExA;
}
