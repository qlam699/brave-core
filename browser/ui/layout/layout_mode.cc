/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/layout/layout_mode.h"

#include "base/notreached.h"

namespace ninja_layout {

std::string_view LayoutModeToString(LayoutMode mode) {
  switch (mode) {
    case LayoutMode::kTabs:
      return "tabs";
    case LayoutMode::kCanvas:
      return "canvas";
  }
  NOTREACHED();
}

std::optional<LayoutMode> LayoutModeFromString(std::string_view value) {
  for (LayoutMode mode : {LayoutMode::kTabs, LayoutMode::kCanvas}) {
    if (LayoutModeToString(mode) == value) {
      return mode;
    }
  }
  return std::nullopt;
}

}  // namespace ninja_layout
