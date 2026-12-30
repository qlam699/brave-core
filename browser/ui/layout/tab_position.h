/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_LAYOUT_TAB_POSITION_H_
#define BRAVE_BROWSER_UI_LAYOUT_TAB_POSITION_H_

class BrowserWindowInterface;
class PrefService;

namespace ninja_layout {

// Where the tabs layout puts its tabs. Profile-wide. Left and right are Brave
// vertical tabs; bottom is the horizontal tab strip moved down.
enum class TabPosition {
  kTop,
  kBottom,
  kLeft,
  kRight,
};

TabPosition GetTabPosition(const PrefService& prefs);
void SetTabPosition(PrefService& prefs, TabPosition position);

// Whether `browser` shows its horizontal tab strip at the bottom.
bool IsTabStripAtBottom(const BrowserWindowInterface* browser);

}  // namespace ninja_layout

#endif  // BRAVE_BROWSER_UI_LAYOUT_TAB_POSITION_H_
