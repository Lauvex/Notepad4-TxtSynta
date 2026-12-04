#pragma once

#include <windows.h>

int TabBar_HitButton(HWND tabBar, POINT point, int &index) noexcept;
void TabBar_UpdateLayout(HWND tabBar) noexcept;
void TabBar_DrawItem(HWND tabBar, const DRAWITEMSTRUCT *item, bool pinned, bool hidePin, int hoveredButton) noexcept;
