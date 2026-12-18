#pragma once
#include <windows.h>

namespace lvk::ui::theme {
inline constexpr COLORREF mint = RGB(103, 231, 170);
inline constexpr COLORREF sky = RGB(125, 206, 255);
inline constexpr COLORREF violet = RGB(193, 169, 255);
inline constexpr COLORREF amber = RGB(255, 199, 114);
inline constexpr COLORREF coral = RGB(255, 147, 143);

HBRUSH background();
void apply(HWND window, COLORREF accent, int primaryId);
void tint(HWND control, COLORREF color);
void console(HWND control);
}
