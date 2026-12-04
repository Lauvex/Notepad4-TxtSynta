#pragma once

#include "EditLexer.h"

struct PersonalTheme {
	LPCWSTR file;
	unsigned editorBack, text, title, menu, toolbar, tabs, status;
};

inline constexpr PersonalTheme personalThemes[] = {
	{L"Notepad4 Graphite Light.ini", 0xF8FBFE, 0x1D3145, 0xDCE4EC, 0xEAF0F5, 0xF0F4F8, 0xE5EBF2, 0xE4EBF2},
	{L"Notepad4 Graphite Dark.ini", 0x191D23, 0xEDF2F7, 0x14171C, 0x22272F, 0x2A3038, 0x20252D, 0x252B33},
	{L"Notepad4 Mist Blue Light.ini", 0xF8FBFE, 0x1D3145, 0xDCE7F2, 0xE9F0F7, 0xEFF4F9, 0xE3EBF4, 0xE5EEF6},
	{L"Notepad4 Mist Blue Dark.ini", 0x161E2A, 0xEDF3FF, 0x111925, 0x222E40, 0x29384D, 0x1C293B, 0x243246},
	{L"Notepad4 Pine Light.ini", 0xFAFDFB, 0x203B31, 0xDDECE5, 0xEAF3EE, 0xF0F7F2, 0xE5EFE9, 0xE7F0EA},
	{L"Notepad4 Pine Dark.ini", 0x151E1A, 0xE8F4EC, 0x101813, 0x202C25, 0x293830, 0x1C2821, 0x233128},
	{L"Notepad4 Plum Light.ini", 0xFCFAFE, 0x3E2A48, 0xEBE1F0, 0xF1EAF5, 0xF5EFF8, 0xEEE5F3, 0xF0E8F4},
	{L"Notepad4 Plum Dark.ini", 0x211A27, 0xF6ECFA, 0x19131F, 0x2C2334, 0x382C42, 0x291F31, 0x302638},
	{L"Notepad4 Sandstone Light.ini", 0xFFFCF5, 0x423223, 0xEFE3CD, 0xF6EEDC, 0xF9F2E3, 0xF3E9D5, 0xF4EAD6},
	{L"Notepad4 Sandstone Dark.ini", 0x221C16, 0xF6EEE1, 0x1A1510, 0x2D251D, 0x392E23, 0x2A221A, 0x30271F},
};

inline constexpr const PersonalTheme *GetPersonalTheme(int theme) noexcept {
	return theme >= StyleTheme_GraphiteLight && theme <= StyleTheme_Max
	 ? &personalThemes[theme - StyleTheme_GraphiteLight] : nullptr;
}

struct PersonalDialogColors {
	COLORREF panel, field, text, border;
};

PersonalDialogColors PersonalTheme_DialogColors() noexcept;
void PersonalTheme_ApplyFrame(HWND hwnd) noexcept;
INT_PTR PersonalTheme_ControlColor(UINT message, HDC dc) noexcept;
LRESULT PersonalTheme_DrawButton(const NMHDR *event) noexcept;

struct ChromePalette {
	bool enabled;
	COLORREF title, menu, toolbar, status, text, border, hover;
	COLORREF tabs = CLR_INVALID;
};
ChromePalette Chrome_GetPalette() noexcept;
COLORREF Chrome_MixColor(COLORREF first, COLORREF second, int secondPercent) noexcept;
bool PersonalTheme_IsDark() noexcept;
void Chrome_ApplyFrame(HWND owner, const ChromePalette &palette, bool dark) noexcept;
void Chrome_SetNativeMenuTheme(bool dark, HWND owner, HWND toolbar, HWND rebar, HWND status, HWND tabs) noexcept;
void Chrome_ThemeStatusBar(HWND status) noexcept;
void Chrome_UpdatePopupBackground(HMENU menu) noexcept;
void Chrome_DrawMenuBar(HWND owner, HMENU menu) noexcept;
void Chrome_ClearPopupItems() noexcept;
void Chrome_ApplyPopupMenus(HMENU menu) noexcept;
LRESULT Chrome_PopupMenuChar(WPARAM wParam, LPARAM lParam) noexcept;
bool Chrome_IsMenuBarItem(ULONG_PTR data) noexcept;
void Chrome_SetMenuBarOwnerDraw(HMENU menu) noexcept;
bool Chrome_MeasurePopupItem(HWND owner, MEASUREITEMSTRUCT *item) noexcept;
bool Chrome_DrawPopupItem(const DRAWITEMSTRUCT *item) noexcept;
void Chrome_MeasureMenuBarItem(HWND owner, HMENU menu, MEASUREITEMSTRUCT *item) noexcept;
void Chrome_DrawMenuBarItem(HMENU menu, const DRAWITEMSTRUCT *item) noexcept;
