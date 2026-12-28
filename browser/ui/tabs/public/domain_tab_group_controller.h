/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_TABS_PUBLIC_DOMAIN_TAB_GROUP_CONTROLLER_H_
#define BRAVE_BROWSER_UI_TABS_PUBLIC_DOMAIN_TAB_GROUP_CONTROLLER_H_

#include <map>
#include <optional>
#include <string>

#include "base/memory/raw_ref.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "components/prefs/pref_change_registrar.h"
#include "components/tab_groups/tab_group_id.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

class BrowserWindowInterface;
class GURL;

// Groups the web tabs of a window by site: once two or more tabs share a
// registrable domain (eTLD+1), they are put in one tab group titled with that
// domain, whatever container each tab is in. Only groups this controller
// created are managed. Pinned, split and web panel tabs, tabs in groups the
// user made, and tabs the user moved in or out of a group (until they navigate
// to another site) are left alone. Controlled by
// brave_tabs::kAutoGroupTabsByDomain.
class DomainTabGroupController : public TabStripModelObserver {
 public:
  DECLARE_USER_DATA(DomainTabGroupController);

  // Delay that coalesces bursts of tab changes into one grouping pass.
  static constexpr base::TimeDelta kRegroupDelay = base::Milliseconds(300);

  explicit DomainTabGroupController(BrowserWindowInterface& browser);
  DomainTabGroupController(const DomainTabGroupController&) = delete;
  DomainTabGroupController& operator=(const DomainTabGroupController&) = delete;
  ~DomainTabGroupController() override;

  // Returns the instance owned by `browser`, or nullptr when `browser` isn't a
  // normal window.
  static DomainTabGroupController* From(BrowserWindowInterface* browser);

  // Returns the key tabs are grouped by: the registrable domain of `url`, or
  // its host when it has none (IP addresses, localhost). Empty for URLs that
  // aren't http(s).
  static std::string GetGroupingDomain(const GURL& url);

  // Returns true when `group` was created or adopted by this controller.
  bool IsAutoGroup(const tab_groups::TabGroupId& group) const;

  void RegroupForTesting();

 private:
  // TabStripModelObserver:
  void OnTabStripModelChanged(
      TabStripModel* tab_strip_model,
      const TabStripModelChange& change,
      const TabStripSelectionChange& selection) override;
  void OnTabChanged(tabs::TabHandle tab, TabChangeType change_type) override;
  void TabGroupedStateChanged(TabStripModel* tab_strip_model,
                              std::optional<tab_groups::TabGroupId> old_group,
                              std::optional<tab_groups::TabGroupId> new_group,
                              tabs::TabHandle tab) override;
  void OnTabGroupWillBeRemoved(const tab_groups::TabGroupId& group_id) override;

  bool IsEnabled() const;
  void OnPrefChanged();
  void ScheduleRegroup();
  void Regroup();

  // Returns the grouping domain of `tab`, or an empty string when `tab` must
  // not be moved by this controller.
  std::string GetEligibleDomain(tabs::TabInterface* tab);

  // Returns this controller's group for `domain`. Adopts an existing group
  // titled `domain` whose tabs are all on `domain`, such as a group this
  // controller created before the browser restarted.
  std::optional<tab_groups::TabGroupId> FindGroupForDomain(
      const std::string& domain);

  const raw_ref<BrowserWindowInterface> browser_;
  PrefChangeRegistrar pref_change_registrar_;
  base::OneShotTimer regroup_timer_;

  // True while Regroup() changes the tab strip, so the resulting
  // TabGroupedStateChanged() calls aren't taken for user actions.
  bool regrouping_ = false;

  // Groups managed by this controller, with the domain each one is for.
  std::map<tab_groups::TabGroupId, std::string> auto_groups_;

  // Last grouping domain seen for each tab, to regroup only when it changes.
  std::map<tabs::TabHandle, std::string> tab_domains_;

  // Tabs the user moved in or out of a group, with their domain at that time.
  std::map<tabs::TabHandle, std::string> opted_out_tabs_;

  ui::ScopedUnownedUserData<DomainTabGroupController> scoped_unowned_user_data_;
};

#endif  // BRAVE_BROWSER_UI_TABS_PUBLIC_DOMAIN_TAB_GROUP_CONTROLLER_H_
