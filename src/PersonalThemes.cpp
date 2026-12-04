// This file is part of Notepad4 TxtSyntax.
// See License.txt for details about distribution and modification.

#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <algorithm>
#include <cwctype>
#include <memory>
#include <string>
#include <vector>
#include "config.h"
#include "SciCall.h"
#include "Helpers.h"
#include "Styles.h"
#include "PersonalThemes.h"

ChromePalette Chrome_GetPalette() noexcept {
	HIGHCONTRASTW contrast{sizeof(contrast)};
	if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0)
		&& (contrast.dwFlags & HCF_HIGHCONTRASTON)) return {};
	if (const PersonalTheme *theme = GetPersonalTheme(np2StyleTheme)) {
		const auto rgb = [](unsigned color) { return RGB(color >> 16, color >> 8, color); };
		const bool dark = StyleTheme_IsDark(np2StyleTheme);
		return {true, rgb(theme->title), rgb(theme->menu), rgb(theme->toolbar), rgb(theme->status),
			rgb(theme->text), dark ? RGB(96, 102, 112) : RGB(171, 183, 196),
			dark ? RGB(72, 82, 99) : RGB(218, 228, 240), rgb(theme->tabs)};
	}
	switch (np2StyleTheme) {
	case StyleTheme_Dark: return {true, RGB(36, 36, 40), RGB(36, 36, 40), RGB(36, 36, 40),
		RGB(36, 36, 40), RGB(252, 252, 252), RGB(91, 91, 97), RGB(74, 74, 82)};
	case StyleTheme_SolarizedLight: return {true, RGB(233, 223, 199), RGB(241, 232, 211), RGB(245, 237, 217),
		RGB(239, 229, 208), RGB(29, 44, 49), RGB(188, 182, 159), RGB(222, 214, 188), RGB(237, 227, 205)};
	case StyleTheme_TangoWarmDark: return {true, RGB(35, 31, 27), RGB(44, 39, 34), RGB(52, 45, 38),
		RGB(46, 40, 35), RGB(255, 242, 221), RGB(103, 91, 79), RGB(82, 70, 59), RGB(44, 38, 32)};
	case StyleTheme_GruvboxDark: return {true, RGB(34, 32, 30), RGB(45, 41, 38), RGB(55, 49, 44),
		RGB(49, 43, 38), RGB(255, 243, 212), RGB(112, 101, 89), RGB(84, 76, 70), RGB(44, 39, 35)};
	case StyleTheme_GruvboxLight: return {true, RGB(233, 214, 171), RGB(240, 226, 189), RGB(245, 231, 194),
		RGB(239, 224, 183), RGB(39, 32, 24), RGB(181, 165, 135), RGB(221, 203, 165), RGB(238, 221, 173)};
	default: return {};
	}
}

COLORREF Chrome_MixColor(COLORREF first, COLORREF second, int secondPercent) noexcept {
	const int firstPercent = 100 - secondPercent;
	return RGB((GetRValue(first) * firstPercent + GetRValue(second) * secondPercent) / 100,
		(GetGValue(first) * firstPercent + GetGValue(second) * secondPercent) / 100,
		(GetBValue(first) * firstPercent + GetBValue(second) * secondPercent) / 100);
}

static void Chrome_ApplyMenuBackground(HMENU menu, HBRUSH menuBrush) noexcept {
	if (!menu) return;
	MENUINFO info{sizeof(info)};
	info.fMask = MIM_BACKGROUND;
	info.hbrBack = menuBrush;
	SetMenuInfo(menu, &info);
	for (int index = 0; index < GetMenuItemCount(menu); ++index) {
		Chrome_ApplyMenuBackground(GetSubMenu(menu, index), menuBrush);
	}
}

static constexpr ULONG_PTR MENU_BAR_ITEM_TAG = 0x4E503400;

struct ChromePopupItem {
	std::wstring label;
	bool submenu = false;
};
static std::vector<std::unique_ptr<ChromePopupItem>> chromePopupItems;

void Chrome_ClearPopupItems() noexcept {
	chromePopupItems.clear();
}

static ChromePopupItem *Chrome_FindPopupItem(ULONG_PTR data) noexcept {
	for (const auto &item : chromePopupItems) {
		if (reinterpret_cast<ULONG_PTR>(item.get()) == data) return item.get();
	}
	return nullptr;
}

static void Chrome_ApplyPopupItems(HMENU menu) noexcept {
	for (int index = 0; index < GetMenuItemCount(menu); ++index) {
		MENUITEMINFOW info{sizeof(info)};
		info.fMask = MIIM_FTYPE | MIIM_DATA | MIIM_SUBMENU;
		if (!GetMenuItemInfoW(menu, index, TRUE, &info)) continue;
		if (!(info.fType & (MFT_SEPARATOR | MFT_BITMAP | MFT_OWNERDRAW))) {
			wchar_t label[1024]{};
			GetMenuStringW(menu, index, label, COUNTOF(label), MF_BYPOSITION);
			auto item = std::make_unique<ChromePopupItem>();
			item->label = label;
			item->submenu = info.hSubMenu != nullptr;
			info.fMask = MIIM_FTYPE | MIIM_DATA;
			info.fType |= MFT_OWNERDRAW;
			info.dwItemData = reinterpret_cast<ULONG_PTR>(item.get());
			if (SetMenuItemInfoW(menu, index, TRUE, &info)) chromePopupItems.push_back(std::move(item));
		}
		if (info.hSubMenu) Chrome_ApplyPopupItems(info.hSubMenu);
	}
}

void Chrome_ApplyPopupMenus(HMENU menu) noexcept {
	if (!menu) return;
	for (int index = 0; index < GetMenuItemCount(menu); ++index) {
		if (HMENU popup = GetSubMenu(menu, index)) Chrome_ApplyPopupItems(popup);
	}
}

static HFONT Chrome_CreateMenuFont() noexcept {
	NONCLIENTMETRICSW metrics{sizeof(metrics)};
	return SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)
		? CreateFontIndirectW(&metrics.lfMenuFont) : nullptr;
}

bool Chrome_MeasurePopupItem(HWND owner, MEASUREITEMSTRUCT *item) noexcept {
	const ChromePopupItem *popup = Chrome_FindPopupItem(item->itemData);
	if (!popup) return false;
	HFONT font = Chrome_CreateMenuFont();
	HDC dc = GetDC(owner);
	RECT text{};
	if (dc) {
		HGDIOBJ old = font ? SelectObject(dc, font) : nullptr;
		const size_t tab = popup->label.find(L'\t');
		if (tab == std::wstring::npos) {
			DrawTextW(dc, popup->label.c_str(), -1, &text, DT_CALCRECT | DT_SINGLELINE);
		} else {
			const std::wstring label = popup->label.substr(0, tab);
			const std::wstring shortcut = popup->label.substr(tab + 1);
			RECT first{}, second{};
			DrawTextW(dc, label.c_str(), -1, &first, DT_CALCRECT | DT_SINGLELINE);
			DrawTextW(dc, shortcut.c_str(), -1, &second, DT_CALCRECT | DT_SINGLELINE);
			text.right = first.right + second.right + 20;
		}
		if (old) SelectObject(dc, old);
		ReleaseDC(owner, dc);
	}
	if (font) DeleteObject(font);
	// Reserve space for the text inset and the arrow before Windows adds its menu frame.
	item->itemWidth = static_cast<UINT>(text.right + 28 + (popup->submenu ? 24 : 12));
	item->itemHeight = static_cast<UINT>(GetSystemMetrics(SM_CYMENU));
	return true;
}

bool Chrome_DrawPopupItem(const DRAWITEMSTRUCT *item) noexcept {
	const ChromePopupItem *popup = Chrome_FindPopupItem(item->itemData);
	if (!popup) return false;
	const ChromePalette palette = Chrome_GetPalette();
	const bool selected = (item->itemState & (ODS_SELECTED | ODS_HOTLIGHT)) != 0;
	const bool disabled = (item->itemState & (ODS_DISABLED | ODS_GRAYED)) != 0;
	const COLORREF background = palette.enabled ? palette.menu : GetSysColor(COLOR_MENU);
	// Windows draws the submenu arrow in white for highlighted owner-drawn items.
	const bool darkSelection = palette.enabled && selected && !StyleTheme_IsDark(np2StyleTheme);
	const COLORREF highlight = darkSelection
		? (np2StyleTheme == StyleTheme_GruvboxLight ? RGB(99, 73, 43) : RGB(62, 86, 91))
		: palette.enabled ? palette.hover : GetSysColor(COLOR_MENUHILIGHT);
	const COLORREF foreground = darkSelection ? RGB(255, 255, 255)
		: palette.enabled ? palette.text : GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT);
	const COLORREF rowBackground = selected ? highlight : background;
	const COLORREF muted = palette.enabled ? RGB((GetRValue(rowBackground) + 2 * GetRValue(foreground)) / 3,
		(GetGValue(rowBackground) + 2 * GetGValue(foreground)) / 3,
		(GetBValue(rowBackground) + 2 * GetBValue(foreground)) / 3) : GetSysColor(COLOR_GRAYTEXT);
	const COLORREF textColor = disabled ? muted : foreground;
	HBRUSH brush = CreateSolidBrush(rowBackground);
	FillRect(item->hDC, &item->rcItem, brush);
	DeleteObject(brush);
	HFONT font = Chrome_CreateMenuFont();
	HGDIOBJ oldFont = font ? SelectObject(item->hDC, font) : nullptr;
	const int oldMode = SetBkMode(item->hDC, TRANSPARENT);
	const COLORREF oldColor = SetTextColor(item->hDC, textColor);
	RECT labelRect = item->rcItem;
	labelRect.left += 28;
	labelRect.right -= popup->submenu ? 24 : 12;
	const size_t tab = popup->label.find(L'\t');
	if (tab != std::wstring::npos) {
		const std::wstring label = popup->label.substr(0, tab);
		DrawTextW(item->hDC, label.c_str(), -1, &labelRect, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
		const std::wstring shortcut = popup->label.substr(tab + 1);
		DrawTextW(item->hDC, shortcut.c_str(), -1, &labelRect, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
	} else {
		DrawTextW(item->hDC, popup->label.c_str(), -1, &labelRect, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
	}
	if (item->itemState & ODS_CHECKED) {
		RECT mark = item->rcItem;
		mark.left += 6;
		mark.right = mark.left + 17;
		DrawTextW(item->hDC, L"\u2713", 1, &mark, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
	}
	SetTextColor(item->hDC, oldColor);
	SetBkMode(item->hDC, oldMode);
	if (oldFont) SelectObject(item->hDC, oldFont);
	if (font) DeleteObject(font);
	return true;
}

LRESULT Chrome_PopupMenuChar(WPARAM wParam, LPARAM lParam) noexcept {
	HMENU menu = reinterpret_cast<HMENU>(lParam);
	const wchar_t key = static_cast<wchar_t>(towupper(LOWORD(wParam)));
	for (int index = 0; index < GetMenuItemCount(menu); ++index) {
		MENUITEMINFOW info{sizeof(info)};
		info.fMask = MIIM_DATA | MIIM_SUBMENU | MIIM_STATE;
		if (!GetMenuItemInfoW(menu, index, TRUE, &info) || (info.fState & MFS_DISABLED)) continue;
		const ChromePopupItem *item = Chrome_FindPopupItem(info.dwItemData);
		if (!item) continue;
		for (size_t pos = 0; pos + 1 < item->label.size(); ++pos) {
			if (item->label[pos] == L'&' && item->label[pos + 1] != L'&'
				&& towupper(item->label[pos + 1]) == key) {
				return MAKELRESULT(index, info.hSubMenu ? MNC_SELECT : MNC_EXECUTE);
			}
		}
	}
	return 0;
}

bool Chrome_IsMenuBarItem(ULONG_PTR data) noexcept {
	return (data & ~static_cast<ULONG_PTR>(0xFF)) == MENU_BAR_ITEM_TAG
		&& (data & 0xFF) >= 1 && (data & 0xFF) <= 8;
}

void Chrome_SetMenuBarOwnerDraw(HMENU menu) noexcept {
	if (!menu) return;
	for (int index = 0; index < GetMenuItemCount(menu); ++index) {
		MENUITEMINFOW item{sizeof(item)};
		item.fMask = MIIM_FTYPE | MIIM_DATA;
		if (!GetMenuItemInfoW(menu, index, TRUE, &item)) continue;
		const ULONG_PTR data = MENU_BAR_ITEM_TAG | static_cast<ULONG_PTR>(index + 1);
		if ((item.fType & MFT_OWNERDRAW) && item.dwItemData == data) continue;
		item.fType |= MFT_OWNERDRAW;
		item.dwItemData = data;
		SetMenuItemInfoW(menu, index, TRUE, &item);
	}
}

void Chrome_MeasureMenuBarItem(HWND owner, HMENU menu, MEASUREITEMSTRUCT *item) noexcept {
	const int index = static_cast<int>(item->itemData & 0xFF) - 1;
	wchar_t label[128]{};
	GetMenuStringW(menu, index, label, COUNTOF(label), MF_BYPOSITION);
	NONCLIENTMETRICSW metrics{sizeof(metrics)};
	HFONT font = SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)
		? CreateFontIndirectW(&metrics.lfMenuFont) : nullptr;
	HDC dc = GetDC(owner);
	RECT text{};
	if (dc) {
		HGDIOBJ oldFont = font ? SelectObject(dc, font) : nullptr;
		DrawTextW(dc, label, -1, &text, DT_CALCRECT | DT_SINGLELINE);
		if (oldFont) SelectObject(dc, oldFont);
		ReleaseDC(owner, dc);
	}
	if (font) DeleteObject(font);
	item->itemWidth = text.right;
	item->itemHeight = GetSystemMetrics(SM_CYMENU);
}

void Chrome_DrawMenuBarItem(HMENU menu, const DRAWITEMSTRUCT *item) noexcept {
	const ChromePalette palette = Chrome_GetPalette();
	const int index = static_cast<int>(item->itemData & 0xFF) - 1;
	const bool active = (item->itemState & (ODS_SELECTED | ODS_HOTLIGHT)) != 0;
	const COLORREF background = palette.enabled ? (active ? palette.hover : palette.menu)
		: GetSysColor(active ? COLOR_MENUHILIGHT : COLOR_MENU);
	HBRUSH brush = CreateSolidBrush(background);
	FillRect(item->hDC, &item->rcItem, brush);
	DeleteObject(brush);
	wchar_t label[128]{};
	GetMenuStringW(menu, index, label, COUNTOF(label), MF_BYPOSITION);
	NONCLIENTMETRICSW metrics{sizeof(metrics)};
	HFONT font = SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)
		? CreateFontIndirectW(&metrics.lfMenuFont) : nullptr;
	HGDIOBJ oldFont = font ? SelectObject(item->hDC, font) : nullptr;
	const int oldMode = SetBkMode(item->hDC, TRANSPARENT);
	const COLORREF oldColor = SetTextColor(item->hDC, palette.enabled ? palette.text : GetSysColor(active ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT));
	RECT rect = item->rcItem;
	DrawTextW(item->hDC, label, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
	SetTextColor(item->hDC, oldColor);
	SetBkMode(item->hDC, oldMode);
	if (oldFont) SelectObject(item->hDC, oldFont);
	if (font) DeleteObject(font);
}

bool PersonalTheme_IsDark() noexcept {
	return Chrome_GetPalette().enabled && StyleTheme_IsDark(np2StyleTheme);
}

PersonalDialogColors PersonalTheme_DialogColors() noexcept {
	if (PersonalTheme_IsDark()) return {RGB(38, 38, 38), RGB(28, 28, 28), RGB(245, 245, 245), RGB(106, 106, 106)};
	return {GetSysColor(COLOR_3DFACE), GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_WINDOWTEXT), GetSysColor(COLOR_3DSHADOW)};
}

static void SetWindowFrameColors(HWND hwnd, BOOL dark, COLORREF caption, COLORREF text, COLORREF frame) noexcept {
	if (!hwnd) return;
	if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
		using Setter = HRESULT (WINAPI *)(HWND, DWORD, LPCVOID, DWORD);
		if (auto set = reinterpret_cast<Setter>(GetProcAddress(dwm, "DwmSetWindowAttribute"))) {
			if (FAILED(set(hwnd, 20, &dark, sizeof(dark)))) set(hwnd, 19, &dark, sizeof(dark));
			set(hwnd, 35, &caption, sizeof(caption));
			set(hwnd, 36, &text, sizeof(text));
			set(hwnd, 34, &frame, sizeof(frame));
		}
		FreeLibrary(dwm);
	}
}

// DWM uses 0xFFFFFFFF to restore its system colors.
static constexpr COLORREF SystemFrameColor = 0xFFFFFFFF;

void PersonalTheme_ApplyFrame(HWND hwnd) noexcept {
	SetWindowFrameColors(hwnd, PersonalTheme_IsDark(), SystemFrameColor, SystemFrameColor, SystemFrameColor);
}

INT_PTR PersonalTheme_ControlColor(UINT message, HDC dc) noexcept {
	const auto colors = PersonalTheme_DialogColors();
	const bool field = message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX;
	const COLORREF background = field ? colors.field : colors.panel;
	SetTextColor(dc, colors.text);
	SetBkColor(dc, background);
	SetDCBrushColor(dc, background);
	return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
}

LRESULT PersonalTheme_DrawButton(const NMHDR *event) noexcept {
	if (!PersonalTheme_IsDark() || !event || event->code != NM_CUSTOMDRAW) return -1;
	WCHAR windowClass[16]{};
	GetClassNameW(event->hwndFrom, windowClass, COUNTOF(windowClass));
	const LONG_PTR style = GetWindowLongPtrW(event->hwndFrom, GWL_STYLE) & BS_TYPEMASK;
	if (!StrCaseEqual(windowClass, WC_BUTTONW) || (style != BS_PUSHBUTTON && style != BS_DEFPUSHBUTTON)) return -1;
	const auto *draw = reinterpret_cast<const NMCUSTOMDRAW *>(event);
	if (draw->dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
	const auto colors = PersonalTheme_DialogColors();
	const UINT state = draw->uItemState;
	const bool disabled = (state & CDIS_DISABLED) != 0 || !IsWindowEnabled(event->hwndFrom);
	const COLORREF color = (state & (CDIS_HOT | CDIS_SELECTED)) && !disabled ? RGB(65, 65, 65) : colors.panel;
	SetDCBrushColor(draw->hdc, color);
	FillRect(draw->hdc, &draw->rc, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
	SetDCBrushColor(draw->hdc, colors.border);
	FrameRect(draw->hdc, &draw->rc, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
	SetBkMode(draw->hdc, TRANSPARENT);
	SetTextColor(draw->hdc, disabled ? Chrome_MixColor(colors.text, color, 38) : colors.text);
	WCHAR label[128]{};
	GetWindowTextW(event->hwndFrom, label, COUNTOF(label));
	RECT text = draw->rc;
	InflateRect(&text, -3, -2);
	DrawTextW(draw->hdc, label, -1, &text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
	if (state & CDIS_FOCUS) DrawFocusRect(draw->hdc, &text);
	return CDRF_SKIPDEFAULT;
}

void Chrome_ApplyFrame(HWND owner, const ChromePalette &palette, bool dark) noexcept {
	SetWindowFrameColors(owner, dark, palette.enabled ? palette.title : GetSysColor(COLOR_3DFACE),
		palette.enabled ? palette.text : GetSysColor(COLOR_WINDOWTEXT), palette.enabled ? palette.border : SystemFrameColor);
}

static HBRUSH chromeMenuBrush;

void Chrome_UpdatePopupBackground(HMENU menu) noexcept {
	const auto palette = Chrome_GetPalette();
	const HBRUSH oldMenuBrush = chromeMenuBrush;
	chromeMenuBrush = palette.enabled ? CreateSolidBrush(palette.menu) : nullptr;
	Chrome_ApplyMenuBackground(menu, chromeMenuBrush);
	if (oldMenuBrush) DeleteObject(oldMenuBrush);
}

void Chrome_SetNativeMenuTheme(bool dark, HWND owner, HWND toolbar, HWND rebar, HWND status, HWND tabs) noexcept {
	HMODULE theme = GetModuleHandleW(L"uxtheme.dll");
	if (theme) {
		using SetPreferredAppModeFn = int (WINAPI *)(int);
		using FlushMenuThemesFn = void (WINAPI *)();
		using AllowDarkModeForWindowFn = bool (WINAPI *)(HWND, bool);
		if (auto setMode = reinterpret_cast<SetPreferredAppModeFn>(GetProcAddress(theme, MAKEINTRESOURCEA(135)))) {
			setMode(dark ? 2 : 3);
		}
		if (auto allowWindow = reinterpret_cast<AllowDarkModeForWindowFn>(GetProcAddress(theme, MAKEINTRESOURCEA(133)))) {
			if (owner) allowWindow(owner, dark);
			if (toolbar) allowWindow(toolbar, dark);
			if (rebar) allowWindow(rebar, dark);
			if (status) allowWindow(status, dark);
			if (tabs) allowWindow(tabs, dark);
		}
		if (auto flushMenus = reinterpret_cast<FlushMenuThemesFn>(GetProcAddress(theme, MAKEINTRESOURCEA(136)))) {
			flushMenus();
		}
	}
}

static LRESULT CALLBACK Chrome_StatusSubclass(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
	UINT_PTR subclassId, DWORD_PTR refData) noexcept {
	UNREFERENCED_PARAMETER(refData);
	if (message == WM_NCDESTROY) RemoveWindowSubclass(hwnd, Chrome_StatusSubclass, subclassId);
	const ChromePalette palette = Chrome_GetPalette();
	if (message == WM_PAINT && palette.enabled) {
		PAINTSTRUCT paint{};
		HDC dc = BeginPaint(hwnd, &paint);
		RECT client{};
		GetClientRect(hwnd, &client);
		HBRUSH brush = CreateSolidBrush(palette.status);
		FillRect(dc, &client, brush);
		DeleteObject(brush);
		SetBkMode(dc, TRANSPARENT);
		SetTextColor(dc, palette.text);
		HFONT font = reinterpret_cast<HFONT>(SendMessageW(hwnd, WM_GETFONT, 0, 0));
		HGDIOBJ oldFont = font ? SelectObject(dc, font) : nullptr;
		const int count = static_cast<int>(SendMessageW(hwnd, SB_GETPARTS, 0, 0));
		for (int index = 0; index < count; ++index) {
			RECT part{};
			if (!SendMessageW(hwnd, SB_GETRECT, index, reinterpret_cast<LPARAM>(&part))) continue;
			const int length = LOWORD(SendMessageW(hwnd, SB_GETTEXTLENGTHW, index, 0));
			std::wstring value(static_cast<size_t>(length) + 1, L'\0');
			SendMessageW(hwnd, SB_GETTEXTW, index, reinterpret_cast<LPARAM>(value.data()));
			part.left += 3;
			DrawTextW(dc, value.c_str(), length, &part, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
			if (index > 0) {
				HPEN separator = CreatePen(PS_SOLID, 1, palette.border);
				HGDIOBJ oldPen = SelectObject(dc, separator);
				MoveToEx(dc, part.left - 3, part.top + 3, nullptr);
				LineTo(dc, part.left - 3, part.bottom - 3);
				SelectObject(dc, oldPen);
				DeleteObject(separator);
			}
		}
		if (oldFont) SelectObject(dc, oldFont);
		EndPaint(hwnd, &paint);
		return 0;
	}
	return DefSubclassProc(hwnd, message, wParam, lParam);
}

void Chrome_ThemeStatusBar(HWND status) noexcept {
	SetWindowSubclass(status, Chrome_StatusSubclass, 0, 0);
}

void Chrome_DrawMenuBar(HWND owner, HMENU menu) noexcept {
	const ChromePalette palette = Chrome_GetPalette();
	if (!owner || !menu) return;
	MENUBARINFO info{sizeof(info)};
	if (!GetMenuBarInfo(owner, OBJID_MENU, 0, &info)) return;
	RECT window{};
	GetWindowRect(owner, &window);
	RECT bar = info.rcBar;
	OffsetRect(&bar, -window.left, -window.top);
	HDC dc = GetWindowDC(owner);
	if (!dc) return;
	HBRUSH brush = CreateSolidBrush(palette.enabled ? palette.menu : GetSysColor(COLOR_MENU));
	const int count = GetMenuItemCount(menu);
	RECT last{};
	if (count > 0 && GetMenuItemRect(owner, menu, count - 1, &last)) {
		bar.left = last.right - window.left;
	}
	FillRect(dc, &bar, brush);
	RECT edge = info.rcBar;
	OffsetRect(&edge, -window.left, -window.top);
	edge.top = edge.bottom;
	edge.bottom += std::max(1, MulDiv(2, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI));
	FillRect(dc, &edge, brush);
	DeleteObject(brush);
	ReleaseDC(owner, dc);
}
