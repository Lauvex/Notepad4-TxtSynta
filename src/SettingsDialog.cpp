// This file is part of Notepad4 TxtSyntax.
// See License.txt for details about distribution and modification.

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <uxtheme.h>
#include <algorithm>
#include <string>
#include <vector>
#include "config.h"
#include "SciCall.h"
#include "Helpers.h"
#include "DarkMode.h"
#include "Notepad4.h"
#include "MenuLayout.h"
#include "PersonalStorage.h"
#include "PersonalThemes.h"
#include "SettingsDialog.h"
#include "resource.h"

extern LANGID uiLanguage;

static HWND settingsWindow;
// The main window owns this handle and may replace it while the dialog is open.
static const HMENU *settingsMainMenu;

struct ToggleDefault { UINT command; bool checked; };
static constexpr ToggleDefault toggleDefaults[] = {
	{IDM_VIEW_LINENUMBERS, true}, {IDM_VIEW_MARGIN, false}, {IDM_VIEW_SHOW_FOLDING, true},
	{IDM_VIEW_SHOWWHITESPACE, false}, {IDM_VIEW_SHOWEOLS, false}, {IDM_VIEW_SHOWINDENTGUIDES, false},
	{IDM_VIEW_WORDWRAP, true}, {IDM_VIEW_WORDWRAPSYMBOLS, false},
	{IDM_VIEW_TOOLBAR, true}, {IDM_VIEW_STATUSBAR, true},
	{IDM_PERSONAL_SEARCH, true}, {IDM_PERSONAL_TABS, true},
	{IDM_PERSONAL_MENU_LAYOUT, false}, {IDM_CLOSE_BACKUP, true},
};
static const ToggleDefault *ToggleFor(UINT command) noexcept {
	for (const auto &setting : toggleDefaults) if (setting.command == command) return &setting;
	return nullptr;
}


static void Settings_CleanLabel(WCHAR *label) noexcept {
	WCHAR *out = label;
	for (const WCHAR *p = label; *p && *p != L'\t'; ++p) {
	 if (p[0] == L'(' && p[1] == L'&' && p[2] && p[3] == L')') { p += 3; continue; }
	 if (*p != L'&') *out++ = *p;
	}
	*out = 0;
}

static void Settings_AddCategory(HWND tree, HTREEITEM parent, HMENU menu, WCHAR *label) {
	Settings_CleanLabel(label);
	TVINSERTSTRUCTW node{};
	node.hParent = parent;
	node.hInsertAfter = TVI_LAST;
	node.item.mask = TVIF_TEXT | TVIF_PARAM;
	node.item.pszText = label;
	node.item.lParam = reinterpret_cast<LPARAM>(menu);
	HTREEITEM category = TreeView_InsertItem(tree, &node);
	for (int i = 0; i < GetMenuItemCount(menu); ++i) {
	 if (HMENU child = GetSubMenu(menu, i)) {
	  WCHAR name[256]{};
	  GetMenuStringW(menu, i, name, COUNTOF(name), MF_BYPOSITION);
	  Settings_AddCategory(tree, category, child, name);
	 }
	}
}

static bool Settings_IsChinese() noexcept {
	const LANGID language = uiLanguage == LANG_USER_DEFAULT ? GetUserDefaultUILanguage() : uiLanguage;
	return PRIMARYLANGID(language) == LANG_CHINESE && !IsChineseTraditionalSubLang(SUBLANGID(language));
}

static HMENU Settings_Category(HWND tree, HTREEITEM category, WCHAR *title, int capacity) {
	TVITEMW item{};
	item.mask = TVIF_PARAM | TVIF_TEXT;
	item.hItem = category;
	item.pszText = title;
	item.cchTextMax = capacity;
	TreeView_GetItem(tree, &item);
	return reinterpret_cast<HMENU>(item.lParam);
}

static bool Settings_IsSwitch(UINT command) noexcept {
	if (ToggleFor(command)) return true;
	switch (command) {
	case IDM_VIEW_CHANGE_HISTORY_MARKER:
	case IDM_VIEW_SAVESETTINGS:
	case IDM_VIEW_MENU:
	case IDM_VIEW_MATCHBRACES:
	case IDM_VIEW_HIGHLIGHTCURRENT_BLOCK:
	case IDM_VIEW_TABSASSPACES:
	case IDM_VIEW_LONGLINEMARKER:
	case IDM_VIEW_AUTOCOMPLETION_IGNORECASE:
	case IDM_SET_LATEX_INPUT_METHOD:
	case IDM_SET_MULTIPLE_SELECTION:
	case IDM_SET_SELECTIONASFINDTEXT:
	case IDM_SET_PASTEBUFFERASFINDTEXT:
	case IDM_SET_UNDO_REDO_SELECTION:
	case IDM_VIEW_UNICODE_CONTROL_CHAR:
	case IDM_VIEW_REUSEWINDOW:
	case IDM_VIEW_STICKY_WINDOW_POSITION:
	case IDM_VIEW_SINGLEFILEINSTANCE:
	case IDM_VIEW_ALWAYSONTOP:
	case IDM_VIEW_MINTOTRAY:
	case IDM_VIEW_FULLSCREEN_ON_START:
	case IDM_VIEW_FULLSCREEN_HIDE_TITLE:
	case IDM_VIEW_NOSAVERECENT:
	case IDM_VIEW_NOSAVEFINDREPL:
	case IDM_SET_USE_INLINE_IME:
		return true;
	default:
		return false;
	}
}

struct SettingsChoice {
	UINT first, last;
	LPCWSTR english, chinese;
};

static constexpr SettingsChoice themeChoice{IDM_VIEW_STYLE_THEME_DEFAULT, IDM_VIEW_STYLE_THEME_DARK, L"Theme", L"主题"};
static constexpr SettingsChoice settingsChoices[] = {
	{IDM_ENCODING_ANSI, IDM_ENCODING_UTF8SIGN, L"Document encoding", L"文档编码"},
	{IDM_LINEENDINGS_CRLF, IDM_LINEENDINGS_LF, L"Document line endings", L"文档换行符"},
	{IDM_VIEW_FONTQUALITY_DEFAULT, IDM_VIEW_FONTQUALITY_CLEARTYPE, L"Font rendering", L"字体渲染"},
	{IDM_VIEW_CARET_STYLE_BLOCK, IDM_VIEW_CARET_STYLE_WIDTH3, L"Caret shape", L"光标形状"},
	{IDM_LINE_SELECTION_MODE_NONE, IDM_LINE_SELECTION_MODE_OLDVS, L"Line selection", L"行选择方式"},
	{IDM_VIEW_SHOWCALLTIP_OFF, IDM_VIEW_SHOWCALLTIP_ABGR, L"Call tips", L"调用提示"},
	{IDM_VIEW_HIGHLIGHTCURRENTLINE_NONE, IDM_VIEW_HIGHLIGHTCURRENTLINE_FRAME, L"Current line highlight", L"当前行高亮"},
	{IDM_VIEW_SCROLLPASTLASTLINE_ONE, IDM_VIEW_SCROLLPASTLASTLINE_QUARTER, L"Scrolling past the last line", L"末行滚动范围"},
	{IDM_SET_RENDER_TECH_GDI, IDM_SET_RENDER_TECH_D3D, L"Rendering technology", L"渲染技术"},
	{IDM_SET_BIDIRECTIONAL_NONE, IDM_SET_BIDIRECTIONAL_R2L, L"Bidirectional text", L"双向文本"},
	{IDM_VIEW_SHOWFILENAMEONLY, IDM_VIEW_SHOWEXCERPT, L"Title bar contents", L"标题栏显示内容"},
	{IDM_VIEW_NOESCFUNC, IDM_VIEW_ESCEXIT, L"Escape key", L"Esc 键行为"},
};

static const SettingsChoice *Settings_GetChoice(UINT command) noexcept {
	if ((command >= themeChoice.first && command <= themeChoice.last)
		|| (command >= IDM_STYLE_SOLARIZED_LIGHT && command <= IDM_STYLE_GRUVBOX_LIGHT)
		|| (command >= IDM_THEME_GRAPHITELIGHT && command <= IDM_THEME_SANDSTONEDARK)) return &themeChoice;
	for (const auto &choice : settingsChoices) {
		if (command >= choice.first && command <= choice.last) return &choice;
	}
	return nullptr;
}

// Commands that can change in place while a native popup is tracking the mouse.
bool SettingsDialog_KeepMenuOpen(UINT command) noexcept {
	if (Settings_GetChoice(command) == &themeChoice) return true;
	switch (command) {
	case IDM_VIEW_MENU:
	case IDM_VIEW_ALWAYSONTOP:
	case IDM_PERSONAL_MENU_LAYOUT:
	case IDM_PERSONAL_TABS:
		return false;
	default:
		return Settings_IsSwitch(command);
	}
}

static void Settings_DrawChoice(const DRAWITEMSTRUCT *item) noexcept {
	const bool dark = PersonalTheme_IsDark();
	const bool selected = (item->itemState & ODS_SELECTED) != 0;
	const bool field = (item->itemState & ODS_COMBOBOXEDIT) != 0;
	const auto colors = PersonalTheme_DialogColors();
	const COLORREF background = selected && !field
		? (dark ? RGB(65, 65, 65) : GetSysColor(COLOR_HIGHLIGHT)) : colors.field;
	const COLORREF text = selected && !field && !dark ? GetSysColor(COLOR_HIGHLIGHTTEXT) : colors.text;
	SetDCBrushColor(item->hDC, background);
	FillRect(item->hDC, &item->rcItem, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
	if (item->itemID == UINT(-1)) return;
	WCHAR label[256]{};
	SendMessageW(item->hwndItem, CB_GETLBTEXT, item->itemID, reinterpret_cast<LPARAM>(label));
	RECT bounds = item->rcItem;
	InflateRect(&bounds, -4, 0);
	SetBkMode(item->hDC, TRANSPARENT);
	SetTextColor(item->hDC, text);
	DrawTextW(item->hDC, label, -1, &bounds, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	if ((item->itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS) DrawFocusRect(item->hDC, &bounds);
}

static void Settings_ApplyTheme(HWND dialog) {
	const bool dark = PersonalTheme_IsDark();
	const auto colors = PersonalTheme_DialogColors();
	PersonalTheme_ApplyFrame(dialog);
	const HWND tree = GetDlgItem(dialog, IDC_SETTINGS_TREE);
	SetWindowTheme(tree, dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
	TreeView_SetBkColor(tree, dark ? colors.field : CLR_NONE);
	TreeView_SetTextColor(tree, dark ? colors.text : CLR_NONE);
	const HWND form = GetDlgItem(dialog, IDC_SETTINGS_FORM);
	SetWindowTheme(form, dark ? L"DarkMode_Explorer" : nullptr, nullptr);
	for (HWND control = GetWindow(form, GW_CHILD); control; control = GetWindow(control, GW_HWNDNEXT)) {
		WCHAR windowClass[16]{};
		GetClassNameW(control, windowClass, COUNTOF(windowClass));
		SetWindowTheme(control, dark ? (StrCaseEqual(windowClass, WC_COMBOBOXW) ? L"DarkMode_CFD" : L"DarkMode_Explorer") : nullptr, nullptr);
	}
	for (int id : {IDC_RESET_ALL, IDC_SETTINGS_RESET_CATEGORY, IDCANCEL}) {
		SetWindowTheme(GetDlgItem(dialog, id), dark ? L"DarkMode_Explorer" : nullptr, nullptr);
	}
	RedrawWindow(dialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

constexpr int SettingsCombo = 1001;
constexpr int SettingsReset = 1002;

static LRESULT CALLBACK Settings_FormProc(HWND form, UINT message, WPARAM wParam, LPARAM lParam,
	UINT_PTR, DWORD_PTR) {
	if (message == WM_COMMAND) return SendMessageW(GetParent(form), message, wParam, lParam);
	if (message == WM_MEASUREITEM && wParam == SettingsCombo) {
		reinterpret_cast<MEASUREITEMSTRUCT *>(lParam)->itemHeight = MulDiv(19, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI);
		return TRUE;
	}
	if (message == WM_DRAWITEM && wParam == SettingsCombo) {
		Settings_DrawChoice(reinterpret_cast<const DRAWITEMSTRUCT *>(lParam));
		return TRUE;
	}
	if (message == WM_NOTIFY) {
		const LRESULT result = PersonalTheme_DrawButton(reinterpret_cast<const NMHDR *>(lParam));
		if (result != -1) return result;
	}
	if (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX
		|| message == WM_CTLCOLORBTN) {
		if (const LRESULT brush = PersonalTheme_ControlColor(message, reinterpret_cast<HDC>(wParam))) return brush;
	}
	if (message == WM_ERASEBKGND) {
		const HDC dc = reinterpret_cast<HDC>(wParam);
		RECT area{};
		GetClientRect(form, &area);
		HBRUSH brush = reinterpret_cast<HBRUSH>(PersonalTheme_ControlColor(WM_CTLCOLORSTATIC, dc));
		FillRect(dc, &area, brush ? brush : GetSysColorBrush(COLOR_3DFACE));
		return TRUE;
	}
	if (message == WM_VSCROLL || message == WM_MOUSEWHEEL) {
		SCROLLINFO info{sizeof(info), SIF_ALL};
		GetScrollInfo(form, SB_VERT, &info);
		const int before = info.nPos;
		const int step = MulDiv(26, g_uCurrentDPI, USER_DEFAULT_SCREEN_DPI);
		if (message == WM_MOUSEWHEEL) info.nPos -= step * 3 * GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
		else switch (LOWORD(wParam)) {
		case SB_LINEUP: info.nPos -= step; break;
		case SB_LINEDOWN: info.nPos += step; break;
		case SB_PAGEUP: info.nPos -= info.nPage; break;
		case SB_PAGEDOWN: info.nPos += info.nPage; break;
		case SB_THUMBTRACK: info.nPos = info.nTrackPos; break;
		case SB_TOP: info.nPos = info.nMin; break;
		case SB_BOTTOM: info.nPos = info.nMax; break;
		}
		info.fMask = SIF_POS;
		const int after = SetScrollInfo(form, SB_VERT, &info, TRUE);
		if (before != after) {
			for (HWND child = GetWindow(form, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
				RECT bounds{};
				GetWindowRect(child, &bounds);
				MapWindowPoints(nullptr, form, reinterpret_cast<POINT *>(&bounds), 2);
				SetWindowPos(child, nullptr, bounds.left, bounds.top + before - after, 0, 0,
					SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
			}
			InvalidateRect(form, nullptr, TRUE);
		}
		return 0;
	}
	return DefSubclassProc(form, message, wParam, lParam);
}

struct SettingsForm {
	HWND form;
	HFONT font;
	int width, height, padding, rowHeight;
	bool chinese;

	HWND Add(LPCWSTR windowClass, LPCWSTR label, DWORD style, int id, int x, int w, int h) const {
		const HWND control = CreateWindowExW(0, windowClass, label, WS_CHILD | WS_VISIBLE | style,
			x, height, w, h, form, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_hInstance, nullptr);
		SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
		return control;
	}
};

static void Settings_Refresh(HWND dialog) {
	MsgInitMenu(GetWindow(dialog, GW_OWNER), reinterpret_cast<WPARAM>(*settingsMainMenu), 0);
	for (HWND field = GetWindow(GetDlgItem(dialog, IDC_SETTINGS_FORM), GW_CHILD); field; field = GetWindow(field, GW_HWNDNEXT)) {
		const int id = GetDlgCtrlID(field);
		if (id == SettingsCombo) {
			const LRESULT count = SendMessageW(field, CB_GETCOUNT, 0, 0);
			for (LRESULT index = 0; index < count; ++index) {
				const UINT command = static_cast<UINT>(SendMessageW(field, CB_GETITEMDATA, index, 0));
				const UINT state = GetMenuState(*settingsMainMenu, command, MF_BYCOMMAND);
				if (state != UINT(-1) && (state & MF_CHECKED)) {
					SendMessageW(field, CB_SETCURSEL, index, 0);
					break;
				}
			}
		} else if (id == SettingsReset || id >= 40000) {
			const UINT command = id == SettingsReset ? static_cast<UINT>(GetWindowLongPtrW(field, GWLP_USERDATA)) : id;
			const UINT state = GetMenuState(*settingsMainMenu, command, MF_BYCOMMAND);
			const bool enabled = state != UINT(-1) && !(state & (MF_DISABLED | MF_GRAYED));
			EnableWindow(field, enabled);
			if (id != SettingsReset && Settings_IsSwitch(command)) {
				SendMessageW(field, BM_SETCHECK, enabled && (state & MF_CHECKED) ? BST_CHECKED : BST_UNCHECKED, 0);
			}
		}
	}
	Settings_ApplyTheme(dialog);
}

static void Settings_AddRows(SettingsForm &layout, HMENU menu, LPCWSTR query, LPCWSTR title) {
	std::vector<const SettingsChoice *> drawn;
	for (int index = 0; index < GetMenuItemCount(menu); ++index) {
		WCHAR label[512]{};
		if (!GetMenuStringW(menu, index, label, COUNTOF(label), MF_BYPOSITION)) continue;
		Settings_CleanLabel(label);
		if (const HMENU child = GetSubMenu(menu, index)) {
			if (*query) Settings_AddRows(layout, child, query, label);
			continue;
		}
		const UINT command = GetMenuItemID(menu, index);
		if (!command || command == UINT(-1) || command == IDM_ALL_SETTINGS) continue;
		const int controlWidth = layout.width - layout.padding * 2;
		if (const SettingsChoice *choice = Settings_GetChoice(command)) {
			if (std::find(drawn.begin(), drawn.end(), choice) != drawn.end()) continue;
			drawn.push_back(choice);
			const LPCWSTR fieldName = layout.chinese ? choice->chinese : choice->english;
			bool matches = !*query || StrStrIW(fieldName, query) || StrStrIW(title, query);
			std::vector<std::pair<UINT, std::wstring>> options;
			for (int i = 0; i < GetMenuItemCount(menu); ++i) {
				const UINT option = GetMenuItemID(menu, i);
				if (Settings_GetChoice(option) != choice) continue;
				WCHAR optionName[256]{};
				GetMenuStringW(menu, i, optionName, COUNTOF(optionName), MF_BYPOSITION);
				Settings_CleanLabel(optionName);
				matches |= StrStrIW(optionName, query) != nullptr;
				options.emplace_back(option, optionName);
			}
			if (!matches || options.empty()) continue;
			const int labelWidth = controlWidth / 3;
			layout.Add(WC_STATICW, fieldName, SS_CENTERIMAGE, 0, layout.padding, labelWidth, layout.rowHeight);
			const HWND combo = layout.Add(WC_COMBOBOXW, L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS,
				SettingsCombo, layout.padding + labelWidth, controlWidth - labelWidth, layout.rowHeight * 9);
			for (const auto &[option, name] : options) {
				const LRESULT item = SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
				if (item >= 0) SendMessageW(combo, CB_SETITEMDATA, item, option);
			}
		} else {
			if (*query && !StrStrIW(label, query) && !StrStrIW(title, query)) continue;
			const bool isSwitch = Settings_IsSwitch(command);
			const bool resettable = ToggleFor(command) != nullptr;
			const int buttonWidth = controlWidth / 4;
			const int labelWidth = isSwitch && !resettable ? controlWidth : controlWidth - buttonWidth;
			if (isSwitch) {
				layout.Add(WC_BUTTONW, label, WS_TABSTOP | BS_AUTOCHECKBOX, command,
					layout.padding, labelWidth, layout.rowHeight);
				if (resettable) {
					const HWND reset = layout.Add(WC_BUTTONW, layout.chinese ? L"恢复默认" : L"Reset",
						WS_TABSTOP | BS_PUSHBUTTON, SettingsReset, layout.padding + labelWidth, buttonWidth, layout.rowHeight);
					SetWindowLongPtrW(reset, GWLP_USERDATA, command);
				}
			} else {
				layout.Add(WC_STATICW, label, SS_CENTERIMAGE | SS_ENDELLIPSIS, 0, layout.padding, labelWidth, layout.rowHeight);
				layout.Add(WC_BUTTONW, layout.chinese ? L"打开…" : L"Open…", WS_TABSTOP | BS_PUSHBUTTON,
					command, layout.padding + labelWidth, buttonWidth, layout.rowHeight);
			}
		}
		layout.height += layout.rowHeight + layout.padding / 2;
	}
}

static void Settings_Fill(HWND dialog) {
	const HWND tree = GetDlgItem(dialog, IDC_SETTINGS_TREE);
	const HWND form = GetDlgItem(dialog, IDC_SETTINGS_FORM);
	WCHAR title[256]{}, query[128]{};
	GetDlgItemTextW(dialog, IDC_SETTINGS_QUERY, query, COUNTOF(query));
	const HMENU category = Settings_Category(tree, TreeView_GetSelection(tree), title, COUNTOF(title));
	SendMessageW(form, WM_SETREDRAW, FALSE, 0);
	while (HWND child = GetWindow(form, GW_CHILD)) DestroyWindow(child);
	RECT area{}, units{0, 0, 6, 17};
	GetClientRect(form, &area);
	MapDialogRect(dialog, &units);
	SettingsForm layout{form, reinterpret_cast<HFONT>(SendMessageW(dialog, WM_GETFONT, 0, 0)),
		area.right, units.right, units.right, units.bottom, Settings_IsChinese()};
	if (*query) {
		SetDlgItemTextW(dialog, IDC_SETTINGS_HEADING, layout.chinese ? L"搜索结果" : L"Search results");
		for (HTREEITEM root = TreeView_GetRoot(tree); root; root = TreeView_GetNextSibling(tree, root)) {
			const HMENU menu = Settings_Category(tree, root, title, COUNTOF(title));
			Settings_AddRows(layout, menu, query, title);
		}
	} else {
		SetDlgItemTextW(dialog, IDC_SETTINGS_HEADING, title);
		Settings_AddRows(layout, category, query, title);
	}
	if (layout.height == layout.padding) {
		layout.Add(WC_STATICW, layout.chinese ? L"请选择左侧子分类，或搜索设置。" : L"Select a subcategory or search settings.",
			SS_CENTERIMAGE, 0, layout.padding, layout.width - layout.padding * 2, layout.rowHeight);
	}
	SCROLLINFO scroll{sizeof(scroll), SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL, 0,
		layout.height, static_cast<UINT>(area.bottom), 0, 0};
	SetScrollInfo(form, SB_VERT, &scroll, TRUE);
	EnableWindow(GetDlgItem(dialog, IDC_SETTINGS_RESET_CATEGORY), category && !*query);
	SendMessageW(form, WM_SETREDRAW, TRUE, 0);
	Settings_Refresh(dialog);
}

static void Settings_ResetCategory(HWND dialog, HMENU menu) {
	for (int index = 0; index < GetMenuItemCount(menu); ++index) {
		if (HMENU child = GetSubMenu(menu, index)) {
			Settings_ResetCategory(dialog, child);
			continue;
		}
		const UINT command = GetMenuItemID(menu, index);
		if (const auto *setting = ToggleFor(command)) {
			MsgInitMenu(GetWindow(dialog, GW_OWNER), reinterpret_cast<WPARAM>(*settingsMainMenu), 0);
			const UINT state = GetMenuState(*settingsMainMenu, command, MF_BYCOMMAND);
			if (state != UINT(-1) && !(state & (MF_DISABLED | MF_GRAYED)) && setting->checked != ((state & MF_CHECKED) != 0)) {
				SendWMCommand(GetWindow(dialog, GW_OWNER), command);
			}
		}
	}
}

constexpr UINT ResizeSettingsSearchAfterDpiChange = WM_APP + 16;

static void ResizeSettingsSearch(HWND dialog) noexcept {
	const HWND edit = GetDlgItem(dialog, IDC_SETTINGS_QUERY);
	RECT rect{};
	GetWindowRect(edit, &rect);
	SetWindowPos(edit, nullptr, 0, 0, rect.right - rect.left, GetSingleLineEditHeight(edit),
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static INT_PTR CALLBACK AllSettingsProc(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam) {
	const HWND tree = GetDlgItem(dialog, IDC_SETTINGS_TREE);
	if (message == WM_INITDIALOG) {
		ResizeSettingsSearch(dialog);
		const bool cn = Settings_IsChinese();
		const HWND form = GetDlgItem(dialog, IDC_SETTINGS_FORM);
		SetWindowLongPtrW(form, GWL_EXSTYLE, GetWindowLongPtrW(form, GWL_EXSTYLE) | WS_EX_CONTROLPARENT);
		SetWindowSubclass(form, Settings_FormProc, 0, 0);
		if (HMENU menu = MenuLayout_Create(g_hInstance, true)) {
			SetWindowLongPtrW(dialog, DWLP_USER, reinterpret_cast<LONG_PTR>(menu));
			WCHAR general[] = L"General";
			WCHAR appearance[] = L"Appearance and Toolbar";
			WCHAR editing[] = L"Editing and Documents";
			WCHAR generalChinese[] = L"常规、窗口与备份";
			WCHAR appearanceChinese[] = L"外观、字体与工具栏";
			WCHAR editingChinese[] = L"编辑与文档";
			Settings_AddCategory(tree, TVI_ROOT, GetSubMenu(menu, 5), cn ? generalChinese : general);
			Settings_AddCategory(tree, TVI_ROOT, GetSubMenu(menu, 3), cn ? appearanceChinese : appearance);
			Settings_AddCategory(tree, TVI_ROOT, GetSubMenu(menu, 4), cn ? editingChinese : editing);
			for (HTREEITEM root = TreeView_GetRoot(tree); root; root = TreeView_GetNextSibling(tree, root)) {
				TreeView_Expand(tree, root, TVE_EXPAND);
			}
			TreeView_SelectItem(tree, TreeView_GetRoot(tree));
		}
		CenterDlgInParent(dialog);
		return TRUE;
	}
	if (message == WM_DPICHANGED) {
		PostMessageW(dialog, ResizeSettingsSearchAfterDpiChange, 0, 0);
		return FALSE;
	}
	if (message == ResizeSettingsSearchAfterDpiChange) {
		ResizeSettingsSearch(dialog);
		return TRUE;
	}
	if (message == WM_NCDESTROY) {
		if (const auto menu = reinterpret_cast<HMENU>(GetWindowLongPtrW(dialog, DWLP_USER))) DestroyMenu(menu);
		settingsWindow = nullptr;
		return FALSE;
	}
	if (message == WM_CLOSE || (message == WM_COMMAND && LOWORD(wParam) == IDCANCEL)) {
		DestroyWindow(dialog);
		return TRUE;
	}
	if (message == WM_CTLCOLORDLG || message == WM_CTLCOLORSTATIC || message == WM_CTLCOLOREDIT
		|| message == WM_CTLCOLORLISTBOX || message == WM_CTLCOLORBTN) {
		return PersonalTheme_ControlColor(message, reinterpret_cast<HDC>(wParam));
	}
	if (message == WM_NOTIFY) {
		const LRESULT draw = PersonalTheme_DrawButton(reinterpret_cast<const NMHDR *>(lParam));
		if (draw != -1) {
			SetWindowLongPtrW(dialog, DWLP_MSGRESULT, draw);
			return TRUE;
		}
		const auto *event = reinterpret_cast<const NMHDR *>(lParam);
		if (event->idFrom != IDC_SETTINGS_TREE || event->code != TVN_SELCHANGEDW) return FALSE;
		if (GetWindowTextLengthW(GetDlgItem(dialog, IDC_SETTINGS_QUERY))) {
			SetDlgItemTextW(dialog, IDC_SETTINGS_QUERY, L"");
		} else Settings_Fill(dialog);
		return TRUE;
	}
	if (message != WM_COMMAND) return FALSE;
	const UINT control = LOWORD(wParam);
	if (control == IDC_SETTINGS_QUERY && HIWORD(wParam) == EN_CHANGE) {
		Settings_Fill(dialog);
		return TRUE;
	}
	const bool cn = Settings_IsChinese();
	if (control == IDC_RESET_ALL) {
		if (ShowCenteredMessageBox(dialog, cn ? L"下次启动时恢复全部默认设置？" : L"Restore all factory settings on next launch?",
			L"Notepad4", MB_YESNO | MB_DEFBUTTON2) == IDYES) {
			const bool ok = PersonalStorage_ResetSettings();
			ShowCenteredMessageBox(dialog, ok ? (cn ? L"请关闭应用后重新启动。" : L"Close and restart to apply.")
				: (cn ? L"缺少默认配置文件，未执行重置。" : L"Factory configuration files are unavailable."), L"Notepad4", MB_OK);
		}
		return TRUE;
	}
	if (control == IDC_SETTINGS_RESET_CATEGORY) {
		WCHAR title[256]{};
		const HMENU category = Settings_Category(tree, TreeView_GetSelection(tree), title, COUNTOF(title));
		if (category && ShowCenteredMessageBox(dialog, cn ? L"恢复此分类中支持即时重置的开关？" : L"Reset the supported switches in this category?",
			L"Notepad4", MB_YESNO | MB_DEFBUTTON2) == IDYES) {
			Settings_ResetCategory(dialog, category);
			Settings_Fill(dialog);
		}
		return TRUE;
	}
	const HWND field = reinterpret_cast<HWND>(lParam);
	if (!field || GetParent(field) != GetDlgItem(dialog, IDC_SETTINGS_FORM)) return FALSE;
	UINT command = control;
	if (control == SettingsCombo) {
		if (HIWORD(wParam) != CBN_SELENDOK) return FALSE;
		const LRESULT row = SendMessageW(field, CB_GETCURSEL, 0, 0);
		if (row == CB_ERR) return TRUE;
		command = static_cast<UINT>(SendMessageW(field, CB_GETITEMDATA, row, 0));
	} else if (control == SettingsReset) {
		if (HIWORD(wParam) != BN_CLICKED) return FALSE;
		command = static_cast<UINT>(GetWindowLongPtrW(field, GWLP_USERDATA));
	} else if (control < 40000 || HIWORD(wParam) != BN_CLICKED) return FALSE;
	const UINT state = GetMenuState(*settingsMainMenu, command, MF_BYCOMMAND);
	if (state == UINT(-1) || (state & (MF_DISABLED | MF_GRAYED))) {
		Settings_Refresh(dialog);
		return TRUE;
	}
	if (control == SettingsReset) {
		const auto *setting = ToggleFor(command);
		if (!setting || setting->checked == ((state & MF_CHECKED) != 0)) return TRUE;
	}
	if (control != SettingsCombo || !(state & MF_CHECKED)) SendWMCommand(GetWindow(dialog, GW_OWNER), command);
	if (IsWindow(dialog)) Settings_Refresh(dialog);
	return TRUE;
}

void SettingsDialog_Show(HWND owner, const HMENU &mainMenu) {
	if (!settingsWindow) {
		settingsMainMenu = &mainMenu;
		settingsWindow = CreateDialogParamW(g_hInstance, MAKEINTRESOURCEW(IDD_ALL_SETTINGS), owner, AllSettingsProc, 0);
	}
	if (settingsWindow) {
		ShowWindow(settingsWindow, SW_SHOW);
		SetForegroundWindow(settingsWindow);
	}
}

bool SettingsDialog_HandleMessage(MSG *message) noexcept {
	return settingsWindow && (message->hwnd == settingsWindow || IsChild(settingsWindow, message->hwnd))
		&& IsDialogMessageW(settingsWindow, message);
}

void SettingsDialog_Refresh() {
	if (settingsWindow) Settings_Refresh(settingsWindow);
}
