/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/tabs/public/domain_tab_group_controller.h"

#include <algorithm>
#include <iterator>
#include <vector>

#include "base/auto_reset.h"
#include "base/functional/bind.h"
#include "base/strings/utf_string_conversions.h"
#include "brave/browser/ui/tabs/brave_tab_prefs.h"
#include "brave/browser/ui/tabs/public/web_panel_marker.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/tabs/dragging/tab_drag_controller.h"
#include "components/prefs/pref_service.h"
#include "components/tab_groups/tab_group_visual_data.h"
#include "components/tabs/public/tab_group.h"
#include "content/public/browser/web_contents.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"
#include "ui/gfx/range/range.h"
#include "url/gurl.h"

DEFINE_USER_DATA(DomainTabGroupController);

DomainTabGroupController::DomainTabGroupController(
    BrowserWindowInterface& browser)
    : browser_(browser),
      scoped_unowned_user_data_(browser.GetUnownedUserDataHost(), *this) {
  pref_change_registrar_.Init(browser.GetProfile()->GetPrefs());
  pref_change_registrar_.Add(
      brave_tabs::kAutoGroupTabsByDomain,
      base::BindRepeating(&DomainTabGroupController::OnPrefChanged,
                          base::Unretained(this)));
  browser.GetTabStripModel()->AddObserver(this);
}

DomainTabGroupController::~DomainTabGroupController() = default;

// static
DomainTabGroupController* DomainTabGroupController::From(
    BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

// static
std::string DomainTabGroupController::GetGroupingDomain(const GURL& url) {
  if (!url.is_valid() || !url.SchemeIsHTTPOrHTTPS()) {
    return std::string();
  }
  std::string domain = net::registry_controlled_domains::GetDomainAndRegistry(
      url, net::registry_controlled_domains::INCLUDE_PRIVATE_REGISTRIES);
  if (domain.empty()) {
    domain = std::string(url.host());
  }
  return domain;
}

bool DomainTabGroupController::IsAutoGroup(
    const tab_groups::TabGroupId& group) const {
  return auto_groups_.contains(group);
}

void DomainTabGroupController::RegroupForTesting() {
  regroup_timer_.Stop();
  Regroup();
}

void DomainTabGroupController::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  switch (change.type()) {
    case TabStripModelChange::kInserted:
    case TabStripModelChange::kReplaced:
      ScheduleRegroup();
      return;
    case TabStripModelChange::kRemoved:
      for (const auto& removed : change.GetRemove()->contents) {
        const tabs::TabHandle handle = removed.tab->GetHandle();
        tab_domains_.erase(handle);
        opted_out_tabs_.erase(handle);
      }
      // A group may be down to a single tab.
      ScheduleRegroup();
      return;
    case TabStripModelChange::kMoved:
    case TabStripModelChange::kSelectionOnly:
      return;
  }
}

void DomainTabGroupController::OnTabChanged(tabs::TabHandle tab,
                                            TabChangeType change_type) {
  tabs::TabInterface* tab_interface = tab.Get();
  if (!tab_interface || !tab_interface->GetContents()) {
    return;
  }
  const std::string domain = GetGroupingDomain(
      tab_interface->GetContents()->GetLastCommittedURL());
  auto [it, inserted] = tab_domains_.try_emplace(tab, domain);
  if (!inserted && it->second == domain) {
    return;
  }
  it->second = domain;
  ScheduleRegroup();
}

void DomainTabGroupController::TabGroupedStateChanged(
    TabStripModel* tab_strip_model,
    std::optional<tab_groups::TabGroupId> old_group,
    std::optional<tab_groups::TabGroupId> new_group,
    tabs::TabHandle tab) {
  if (regrouping_) {
    return;
  }
  tabs::TabInterface* tab_interface = tab.Get();
  if (!tab_interface || !tab_interface->GetContents()) {
    return;
  }
  opted_out_tabs_[tab] = GetGroupingDomain(
      tab_interface->GetContents()->GetLastCommittedURL());
  ScheduleRegroup();
}

void DomainTabGroupController::OnTabGroupWillBeRemoved(
    const tab_groups::TabGroupId& group_id) {
  auto_groups_.erase(group_id);
}

bool DomainTabGroupController::IsEnabled() const {
  return browser_->GetProfile()->GetPrefs()->GetBoolean(
      brave_tabs::kAutoGroupTabsByDomain);
}

void DomainTabGroupController::OnPrefChanged() {
  if (IsEnabled()) {
    ScheduleRegroup();
  } else {
    regroup_timer_.Stop();
  }
}

void DomainTabGroupController::ScheduleRegroup() {
  if (!IsEnabled()) {
    return;
  }
  // The tab strip model doesn't allow changes from its observer callbacks.
  regroup_timer_.Start(FROM_HERE, kRegroupDelay,
                       base::BindOnce(&DomainTabGroupController::Regroup,
                                      base::Unretained(this)));
}

void DomainTabGroupController::Regroup() {
  if (!IsEnabled() || regrouping_) {
    return;
  }
  TabStripModel* model = browser_->GetTabStripModel();
  if (!model->SupportsTabGroups() || model->closing_all() ||
      model->GetFocusedGroup()) {
    return;
  }
  // Moving tabs under an ongoing drag would fight the user.
  if (TabDragController::IsActive()) {
    ScheduleRegroup();
    return;
  }

  base::AutoReset<bool> regrouping(&regrouping_, true);
  TabGroupModel* group_model = model->group_model();

  std::erase_if(auto_groups_, [group_model](const auto& entry) {
    return !group_model->ContainsTabGroup(entry.first);
  });
  std::erase_if(tab_domains_,
                [](const auto& entry) { return !entry.first.Get(); });
  std::erase_if(opted_out_tabs_,
                [](const auto& entry) { return !entry.first.Get(); });

  std::map<std::string, std::vector<tabs::TabHandle>> tabs_by_domain;
  for (int i = 0; i < model->count(); ++i) {
    tabs::TabInterface* tab = model->GetTabAtIndex(i);
    const std::string domain = GetEligibleDomain(tab);
    if (!domain.empty()) {
      tabs_by_domain[domain].push_back(tab->GetHandle());
    }
  }

  for (const auto& [domain, handles] : tabs_by_domain) {
    const std::optional<tab_groups::TabGroupId> group =
        FindGroupForDomain(domain);

    std::vector<tabs::TabHandle> to_add;
    for (const tabs::TabHandle& handle : handles) {
      if (handle.Get()->GetGroup() != group) {
        to_add.push_back(handle);
      }
    }
    // Tabs already in the group that weren't collected, e.g. ones the user
    // moved there, still count towards the group's size.
    const size_t group_size =
        group ? group_model->GetTabGroup(*group)->tab_count() + to_add.size()
              : handles.size();

    if (group_size < 2) {
      std::vector<tabs::TabHandle> grouped;
      std::ranges::copy_if(handles, std::back_inserter(grouped),
                           [](const tabs::TabHandle& handle) {
                             return handle.Get()->GetGroup().has_value();
                           });
      if (!grouped.empty()) {
        model->RemoveFromGroup(grouped);
      }
      continue;
    }

    if (!group) {
      const tab_groups::TabGroupId new_group = model->AddToNewGroup(handles);
      const tab_groups::TabGroupVisualData* visual_data =
          group_model->GetTabGroup(new_group)->visual_data();
      model->ChangeTabGroupVisuals(
          new_group, tab_groups::TabGroupVisualData(base::UTF8ToUTF16(domain),
                                                    visual_data->color()));
      auto_groups_[new_group] = domain;
      continue;
    }

    if (to_add.empty()) {
      continue;
    }
    const tab_groups::TabGroupVisualData* visual_data =
        group_model->GetTabGroup(*group)->visual_data();
    tabs::TabInterface* active_tab = model->GetActiveTab();
    if (visual_data->is_collapsed() && active_tab &&
        std::ranges::contains(to_add, active_tab->GetHandle())) {
      model->ChangeTabGroupVisuals(
          *group, tab_groups::TabGroupVisualData(visual_data->title(),
                                                 visual_data->color(),
                                                 /*is_collapsed=*/false));
    }
    model->AddToExistingGroup(to_add, *group);
  }
}

std::string DomainTabGroupController::GetEligibleDomain(
    tabs::TabInterface* tab) {
  content::WebContents* contents = tab->GetContents();
  if (!contents || tab->IsPinned() || tab->IsSplit() ||
      WebPanelMarker::FromWebContents(contents)) {
    return std::string();
  }
  if (const std::optional<tab_groups::TabGroupId> group = tab->GetGroup();
      group && !auto_groups_.contains(*group)) {
    return std::string();
  }
  const std::string domain =
      GetGroupingDomain(contents->GetLastCommittedURL());
  if (domain.empty()) {
    return std::string();
  }
  if (auto it = opted_out_tabs_.find(tab->GetHandle());
      it != opted_out_tabs_.end()) {
    if (it->second == domain) {
      return std::string();
    }
    opted_out_tabs_.erase(it);
  }
  return domain;
}

std::optional<tab_groups::TabGroupId>
DomainTabGroupController::FindGroupForDomain(const std::string& domain) {
  for (const auto& [group, group_domain] : auto_groups_) {
    if (group_domain == domain) {
      return group;
    }
  }

  TabStripModel* model = browser_->GetTabStripModel();
  const std::u16string title = base::UTF8ToUTF16(domain);
  for (const tab_groups::TabGroupId& group :
       model->group_model()->ListTabGroups()) {
    if (auto_groups_.contains(group) || model->IsEphemeralTabGroup(group)) {
      continue;
    }
    const TabGroup* tab_group = model->group_model()->GetTabGroup(group);
    if (tab_group->visual_data()->title() != title) {
      continue;
    }
    const gfx::Range range = tab_group->ListTabs();
    bool all_on_domain = !range.is_empty();
    for (uint32_t i = range.start(); all_on_domain && i < range.end(); ++i) {
      content::WebContents* contents =
          model->GetTabAtIndex(static_cast<int>(i))->GetContents();
      all_on_domain =
          contents &&
          GetGroupingDomain(contents->GetLastCommittedURL()) == domain;
    }
    if (all_on_domain) {
      auto_groups_[group] = domain;
      return group;
    }
  }
  return std::nullopt;
}
