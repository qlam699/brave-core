/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_LAYOUT_LAYOUT_MODE_H_
#define BRAVE_BROWSER_UI_LAYOUT_LAYOUT_MODE_H_

#include <optional>
#include <string_view>

namespace ninja_layout {

// How a browser window presents its tabs.
enum class LayoutMode {
  kTabs,
  kCanvas,
};

// The strings are persisted in prefs and session files; do not change them.
std::string_view LayoutModeToString(LayoutMode mode);
std::optional<LayoutMode> LayoutModeFromString(std::string_view value);

}  // namespace ninja_layout

#endif  // BRAVE_BROWSER_UI_LAYOUT_LAYOUT_MODE_H_
