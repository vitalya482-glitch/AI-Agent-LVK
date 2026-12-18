#include "ui/Theme.h"
#include <commctrl.h>
#include <bit>
#include <string>

namespace lvk::ui::theme {
namespace {
constexpr COLORREF canvas = RGB(15, 20, 26);
constexpr COLORREF panel = RGB(23, 31, 40);
constexpr COLORREF border = RGB(62, 79, 93);
constexpr COLORREF ink = RGB(222, 232, 241);
constexpr COLORREF muted = RGB(147, 163, 178);
constexpr wchar_t tintKey[] = L"LVK.TextColor";

HFONT font(const wchar_t* face, int height, int weight) {
    return CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}

struct Resources {
    HBRUSH base = CreateSolidBrush(canvas);
    HBRUSH field = CreateSolidBrush(panel);
    HFONT body = font(L"Segoe UI", 14, FW_NORMAL);
    HFONT action = font(L"Segoe UI", 14, FW_SEMIBOLD);
    HFONT mono = font(L"Consolas", 15, FW_NORMAL);
    ~Resources() {
        DeleteObject(base);
        DeleteObject(field);
        DeleteObject(body);
        DeleteObject(action);
        DeleteObject(mono);
    }
};

Resources& resources() {
    static Resources value;
    return value;
}

COLORREF colorOf(HWND child, COLORREF fallback) {
    if (!IsWindowEnabled(child)) return muted;
    const auto value = GetPropW(child, tintKey);
    return value ? static_cast<COLORREF>(reinterpret_cast<ULONG_PTR>(value)) : fallback;
}

void drawButton(const DRAWITEMSTRUCT& item, COLORREF accent) {
    const HWND button = item.hwndItem;
    const HDC dc = item.hDC;
    const int saved = SaveDC(dc);
    RECT rect = item.rcItem;
    const bool enabled = !(item.itemState & ODS_DISABLED);
    const bool primary = enabled && GetPropW(button, L"LVK.Primary");
    const bool hot = enabled && GetPropW(button, L"LVK.Hover");
    const bool down = item.itemState & ODS_SELECTED;
    const bool focus = item.itemState & ODS_FOCUS;
    const auto fill = primary ? (down ? muted : hot ? ink : accent)
        : down ? border : hot ? RGB(43, 60, 73) : RGB(30, 41, 52);
    FillRect(dc, &rect, background());
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCBrushColor(dc, fill);
    SetDCPenColor(dc, primary ? fill : hot || focus ? accent : border);
    RoundRect(dc, 0, 0, rect.right, rect.bottom, 10, 10);
    SelectObject(dc, resources().action);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, primary ? canvas : colorOf(button, ink));
    wchar_t title[128]{};
    GetWindowTextW(button, title, 128);
    DrawTextW(dc, title, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (focus && !(item.itemState & ODS_NOFOCUSRECT)) {
        InflateRect(&rect, -4, -4);
        DrawFocusRect(dc, &rect);
    }
    RestoreDC(dc, saved);
}

LRESULT CALLBACK buttonProc(HWND window, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (msg == WM_MOUSEMOVE && !GetPropW(window, L"LVK.Hover")) {
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, window, 0};
        if (TrackMouseEvent(&track)) SetPropW(window, L"LVK.Hover", reinterpret_cast<HANDLE>(1));
        InvalidateRect(window, nullptr, FALSE);
    } else if (msg == WM_MOUSELEAVE) {
        RemovePropW(window, L"LVK.Hover");
        InvalidateRect(window, nullptr, FALSE);
    }
    return DefSubclassProc(window, msg, wp, lp);
}

// Keep the system dropdown, keyboard navigation and selection handling.
LRESULT CALLBACK comboProc(HWND window, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data) {
    if (msg != WM_PAINT && msg != WM_PRINTCLIENT) {
        const auto result = DefSubclassProc(window, msg, wp, lp);
        if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS || msg == CB_SETCURSEL || msg == WM_ENABLE)
            InvalidateRect(window, nullptr, FALSE);
        return result;
    }
    PAINTSTRUCT paint{};
    HDC dc = msg == WM_PAINT ? BeginPaint(window, &paint) : reinterpret_cast<HDC>(wp);
    const int saved = SaveDC(dc);
    RECT r{};
    GetClientRect(window, &r);
    FillRect(dc, &r, resources().field);
    const auto accent = colorOf(window, static_cast<COLORREF>(data));
    SetDCBrushColor(dc, GetFocus() == window ? accent : border);
    FrameRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCPenColor(dc, accent);
    const int x = r.right - 15, y = r.bottom / 2;
    MoveToEx(dc, x - 4, y - 2, nullptr);
    LineTo(dc, x, y + 2);
    LineTo(dc, x + 5, y - 3);
    std::wstring label(GetWindowTextLengthW(window) + 1, L'\0');
    GetWindowTextW(window, label.data(), static_cast<int>(label.size()));
    SelectObject(dc, resources().action);
    SetTextColor(dc, accent);
    SetBkMode(dc, TRANSPARENT);
    r.left += 8;
    r.right -= 27;
    DrawTextW(dc, label.c_str(), -1, &r, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    RestoreDC(dc, saved);
    if (msg == WM_PAINT) EndPaint(window, &paint);
    return 0;
}

LRESULT CALLBACK editProc(HWND window, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data) {
    const auto result = DefSubclassProc(window, msg, wp, lp);
    if (msg == WM_SIZE && (GetWindowLongPtrW(window, GWL_STYLE) & ES_MULTILINE)) {
        RECT r{};
        GetClientRect(window, &r);
        InflateRect(&r, -10, -6);
        SendMessageW(window, EM_SETRECTNP, 0, reinterpret_cast<LPARAM>(&r));
    }
    if (msg == WM_NCPAINT || msg == WM_SETFOCUS || msg == WM_KILLFOCUS) {
        RECT r{};
        GetWindowRect(window, &r);
        OffsetRect(&r, -r.left, -r.top);
        if (HDC dc = GetWindowDC(window)) {
            SetDCBrushColor(dc, GetFocus() == window ? static_cast<COLORREF>(data) : border);
            FrameRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            ReleaseDC(window, dc);
        }
    }
    return result;
}

LRESULT CALLBACK parentProc(HWND window, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data) {
    const auto accent = static_cast<COLORREF>(data);
    if (msg == WM_DRAWITEM) {
        const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (item.CtlType == ODT_BUTTON) {
            drawButton(item, accent);
            return TRUE;
        }
    }
    if (msg == WM_CTLCOLORSTATIC || msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX || msg == WM_CTLCOLORBTN) {
        HWND child = reinterpret_cast<HWND>(lp);
        HDC dc = reinterpret_cast<HDC>(wp);
        const bool field = msg == WM_CTLCOLORLISTBOX || msg == WM_CTLCOLOREDIT || GetPropW(child, L"LVK.Edit");
        SetTextColor(dc, colorOf(child, field ? ink : accent));
        SetBkColor(dc, field ? panel : canvas);
        return reinterpret_cast<LRESULT>(field ? resources().field : background());
    }
    return DefSubclassProc(window, msg, wp, lp);
}
}

HBRUSH background() { return resources().base; }

void tint(HWND control, COLORREF color) {
    SetPropW(control, tintKey, reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(color)));
}

void console(HWND control) {
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(resources().mono), FALSE);
}

void apply(HWND window, COLORREF accent, int primaryId) {
    // Optional Windows styling. Older systems retain their standard caption.
    if (HMODULE dwm = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        using Attribute = HRESULT (WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        if (auto set = std::bit_cast<Attribute>(GetProcAddress(dwm, "DwmSetWindowAttribute"))) {
            constexpr DWORD immersiveDarkMode = 20;
            constexpr BOOL enabled = TRUE;
            set(window, immersiveDarkMode, &enabled, sizeof(enabled));
        }
        FreeLibrary(dwm);
    }
    HMODULE styles = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    using Style = HRESULT (WINAPI*)(HWND, LPCWSTR, LPCWSTR);
    const auto style = styles ? std::bit_cast<Style>(GetProcAddress(styles, "SetWindowTheme")) : nullptr;
    SetWindowSubclass(window, parentProc, 1, accent);
    for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        wchar_t name[64]{};
        GetClassNameW(child, name, 64);
        const bool button = !lstrcmpiW(name, L"BUTTON");
        SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(button ? resources().action : resources().body), FALSE);
        if (button && (GetWindowLongPtrW(child, GWL_STYLE) & BS_TYPEMASK) == BS_AUTOCHECKBOX) {
            // The themed checkbox ignores the parent's text color.
            if (style) style(child, L"", L"");
        } else if (button) {
            if (GetDlgCtrlID(child) == primaryId) SetPropW(child, L"LVK.Primary", reinterpret_cast<HANDLE>(1));
            SendMessageW(child, BM_SETSTYLE, BS_OWNERDRAW, FALSE);
            SetWindowSubclass(child, buttonProc, 1, 0);
        } else if (!lstrcmpiW(name, L"EDIT")) {
            if (style) style(child, L"DarkMode_Explorer", nullptr);
            SetPropW(child, L"LVK.Edit", reinterpret_cast<HANDLE>(1));
            SendMessageW(child, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(6, 6));
            SetWindowSubclass(child, editProc, 1, accent);
        } else if (!lstrcmpiW(name, L"COMBOBOX")) {
            SetWindowSubclass(child, comboProc, 1, accent);
            SendMessageW(child, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), 20);
        } else if (!lstrcmpiW(name, PROGRESS_CLASSW)) {
            if (style) style(child, L"", L"");
            SendMessageW(child, PBM_SETBKCOLOR, 0, panel);
            SendMessageW(child, PBM_SETBARCOLOR, 0, accent);
        }
    }
    if (styles) FreeLibrary(styles);
}
}
