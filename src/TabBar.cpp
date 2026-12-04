// This file is part of Notepad4 TxtSyntax.
// See License.txt for details about distribution and modification.

#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <algorithm>
#include <tuple>
#include "config.h"
#include "SciCall.h"
#include "Helpers.h"
#include "Styles.h"
#include "PersonalThemes.h"
#include "TabBar.h"

static void TabBar_ButtonRects(HWND tabBar, int index, RECT &pin, RECT &close) noexcept {
	RECT item{};
	TabCtrl_GetItemRect(tabBar, index, &item);
	const int buttonWidth = MulDiv(26, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI);
	close = {item.right - buttonWidth - 2, item.top + 2, item.right - 2, item.bottom - 2};
	pin = {close.left - buttonWidth, close.top, close.left, close.bottom};
}

int TabBar_HitButton(HWND tabBar, POINT point, int &index) noexcept {
	TCHITTESTINFO hit{};
	hit.pt = point;
	index = TabCtrl_HitTest(tabBar, &hit);
	if (index < 0) return 0;
	RECT pin{}, close{};
	TabBar_ButtonRects(tabBar, index, pin, close);
	if (PtInRect(&close, point)) return 2;
	if (PtInRect(&pin, point)) return 1;
	return 0;
}

void TabBar_UpdateLayout(HWND tabBar) noexcept {
	if (!tabBar) return;
	RECT client{};
	GetClientRect(tabBar, &client);
	const int count = TabCtrl_GetItemCount(tabBar);
	if (count <= 0) return;
	const int minimum = MulDiv(150, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI);
	const int maximum = MulDiv(260, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI);
	const int width = std::clamp(static_cast<int>((client.right - client.left) / count), minimum, maximum);
	const int height = MulDiv(31, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI);
	TabCtrl_SetItemSize(tabBar, width, height);
	InvalidateRect(tabBar, nullptr, TRUE);
}

void TabBar_DrawItem(HWND tabBar, const DRAWITEMSTRUCT *item, bool pinned, bool hidePin, int hoveredButton) noexcept {
	const bool selected = (item->itemState & ODS_SELECTED) != 0;
	const bool dark = StyleTheme_IsDark(np2StyleTheme);
	const ChromePalette palette = Chrome_GetPalette();
	const COLORREF base = SciCall_StyleGetBack(STYLE_DEFAULT);
	const COLORREF strip = palette.enabled ? (palette.tabs == CLR_INVALID ? palette.menu : palette.tabs)
		: GetSysColor(COLOR_3DFACE);
	const COLORREF background = selected ? base : Chrome_MixColor(strip, base, 24);
	const COLORREF foreground = palette.enabled ? palette.text : SciCall_StyleGetFore(STYLE_DEFAULT);
	const COLORREF border = palette.enabled ? palette.border : Chrome_MixColor(background, foreground, 18);
	const int radius = MulDiv(10, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI);
	const RECT &rect = item->rcItem;
	HBRUSH brush = CreateSolidBrush(background);
	const COLORREF outline = selected ? (dark ? RGB(133, 184, 244) : RGB(56, 102, 152)) : border;
	HPEN pen = CreatePen(PS_SOLID, 1, outline);
	HGDIOBJ previousPen = SelectObject(item->hDC, pen);
	const LONG left = rect.left + 1;
	const LONG right = rect.right - 2;
	const LONG top = rect.top + 2;
	const LONG bottom = rect.bottom;
	const LONG corner = std::min<LONG>(radius / 2, (right - left) / 2);
	const LONG tangent = corner / 2;
	const POINT topLeft[] = {{left, top + tangent}, {left + tangent, top}, {left + corner, top}};
	const POINT topRight[] = {{right - tangent, top}, {right, top + tangent}, {right, top + corner}};
	const auto traceTop = [&]() {
		MoveToEx(item->hDC, left, bottom, nullptr);
		LineTo(item->hDC, left, top + corner);
		PolyBezierTo(item->hDC, topLeft, COUNTOF(topLeft));
		LineTo(item->hDC, right - corner, top);
		PolyBezierTo(item->hDC, topRight, COUNTOF(topRight));
		LineTo(item->hDC, right, bottom);
	};
	BeginPath(item->hDC);
	traceTop();
	CloseFigure(item->hDC);
	EndPath(item->hDC);
	HGDIOBJ oldTabBrush = SelectObject(item->hDC, brush);
	FillPath(item->hDC);
	SelectObject(item->hDC, oldTabBrush);
	traceTop();
	SelectObject(item->hDC, previousPen);
	DeleteObject(brush);
	DeleteObject(pen);

	WCHAR label[MAX_PATH + 8]{};
	TCITEMW tab{TCIF_TEXT};
	tab.pszText = label;
	tab.cchTextMax = COUNTOF(label);
	TabCtrl_GetItem(tabBar, static_cast<int>(item->itemID), &tab);
	RECT pin{}, close{};
	TabBar_ButtonRects(tabBar, static_cast<int>(item->itemID), pin, close);
	RECT original{};
	TabCtrl_GetItemRect(tabBar, static_cast<int>(item->itemID), &original);
	OffsetRect(&pin, rect.left - original.left, 0);
	OffsetRect(&close, rect.left - original.left, 0);
	RECT text = item->rcItem;
	text.left += MulDiv(12, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI);
	text.right = pin.left - 3;
	SetBkMode(item->hDC, TRANSPARENT);
	SetTextColor(item->hDC, foreground);
	DrawTextW(item->hDC, label, -1, &text, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
	const int cx = (pin.left + pin.right) / 2;
	const int cy = (pin.top + pin.bottom) / 2;
	const COLORREF pinColor = pinned
		? (dark ? RGB(245, 190, 85) : RGB(145, 90, 10))
		: (dark ? RGB(195, 195, 195) : RGB(92, 92, 92));
	const bool pinHover = hoveredButton == 1;
	const bool closeHover = hoveredButton == 2;
	for (const auto &[buttonRect, hovered, color] : {std::tuple{pin, pinHover, dark ? RGB(68, 68, 68) : RGB(226, 233, 241)},
		std::tuple{close, closeHover, dark ? RGB(92, 47, 47) : RGB(250, 221, 221)}}) {
		if (!hovered) continue;
		RECT highlight = buttonRect;
		InflateRect(&highlight, -MulDiv(3, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI),
			-MulDiv(3, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI));
		HBRUSH hoverBrush = CreateSolidBrush(color);
		HGDIOBJ oldBrush = SelectObject(item->hDC, hoverBrush);
		HGDIOBJ oldPen = SelectObject(item->hDC, GetStockObject(NULL_PEN));
		const int buttonRadius = MulDiv(6, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI);
		RoundRect(item->hDC, highlight.left, highlight.top, highlight.right, highlight.bottom, buttonRadius, buttonRadius);
		SelectObject(item->hDC, oldPen);
		SelectObject(item->hDC, oldBrush);
		DeleteObject(hoverBrush);
	}
	const int unit = std::max(1, MulDiv(1, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI));
	if (!hidePin) {
		pen = CreatePen(PS_SOLID, std::max(1, MulDiv(2, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI)), pinColor);
		previousPen = SelectObject(item->hDC, pen);
		HBRUSH pinBrush = pinned ? CreateSolidBrush(pinColor) : nullptr;
		HGDIOBJ previousBrush = SelectObject(item->hDC, pinned ? static_cast<HGDIOBJ>(pinBrush) : GetStockObject(NULL_BRUSH));
		POINT pinHead[] = {{cx - 4 * unit, cy - 5 * unit}, {cx + 4 * unit, cy - 5 * unit},
			{cx + 3 * unit, cy - 2 * unit}, {cx + 3 * unit, cy},
			{cx - 3 * unit, cy}, {cx - 3 * unit, cy - 2 * unit}};
		Polygon(item->hDC, pinHead, COUNTOF(pinHead));
		MoveToEx(item->hDC, cx, cy, nullptr);
		LineTo(item->hDC, cx, cy + 6 * unit);
		SelectObject(item->hDC, previousBrush);
		if (pinBrush) DeleteObject(pinBrush);
		SelectObject(item->hDC, previousPen);
		DeleteObject(pen);
	}
	const int closeX = (close.left + close.right) / 2;
	const int closeY = (close.top + close.bottom) / 2;
	pen = CreatePen(PS_SOLID, std::max(1, MulDiv(2, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI)),
		closeHover ? (dark ? RGB(255, 213, 213) : RGB(170, 35, 35)) : foreground);
	previousPen = SelectObject(item->hDC, pen);
	const int arm = MulDiv(5, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI);
	MoveToEx(item->hDC, closeX - arm, closeY - arm, nullptr);
	LineTo(item->hDC, closeX + arm, closeY + arm);
	MoveToEx(item->hDC, closeX + arm, closeY - arm, nullptr);
	LineTo(item->hDC, closeX - arm, closeY + arm);
	SelectObject(item->hDC, previousPen);
	DeleteObject(pen);
}
