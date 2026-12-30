/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/layout/tab_position.h"

#include "brave/browser/ui/tabs/brave_tab_prefs.h"
#include "build/build_config.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/common/pref_names.h"
#include "components/prefs/pref_service.h"

namespace ninja_layout {

TabPosition GetTabPosition(const PrefService& prefs) {
  if (prefs.GetBoolean(prefs::kBraveVerticalTabsEnabled)) {
    return prefs.GetBoolean(prefs::kVerticalTabsOnRight) ? TabPosition::kRight
                                                         : TabPosition::kLeft;
  }
  return prefs.GetBoolean(brave_tabs::kHorizontalTabsAtBottom)
             ? TabPosition::kBottom
             : TabPosition::kTop;
}

void SetTabPosition(PrefService& prefs, TabPosition position) {
  const bool vertical =
      position == TabPosition::kLeft || position == TabPosition::kRight;
  if (vertical) {
    prefs.SetBoolean(prefs::kVerticalTabsOnRight,
                     position == TabPosition::kRight);
  } else {
    prefs.SetBoolean(brave_tabs::kHorizontalTabsAtBottom,
                     position == TabPosition::kBottom);
  }
  prefs.SetBoolean(prefs::kBraveVerticalTabsEnabled, vertical);
}

bool IsTabStripAtBottom(const BrowserWindowInterface* browser) {
#if BUILDFLAG(IS_MAC)
  return false;
#else
  return browser &&
         browser->GetType() == BrowserWindowInterface::Type::TYPE_NORMAL &&
         GetTabPosition(*browser->GetProfile()->GetPrefs()) ==
             TabPosition::kBottom;
#endif
}

}  // namespace ninja_layout
