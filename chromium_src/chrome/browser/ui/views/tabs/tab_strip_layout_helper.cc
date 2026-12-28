/* Copyright (c) 2022 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "chrome/browser/ui/views/tabs/tab_strip_layout_helper.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "base/check.h"
#include "brave/browser/ui/sidebar/sidebar_utils.h"
#include "brave/browser/ui/views/tabs/brave_tab_strip.h"
#include "chrome/browser/ui/views/tabs/tab.h"
#include "components/tabs/public/tab_interface.h"

#include <chrome/browser/ui/views/tabs/tab_strip_layout_helper.cc>

BraveTabStrip* TabStripLayoutHelper::GetBraveTabStrip() {
  return static_cast<BraveTabStrip*>(tab_strip_.get());
}

// Unfortunately, TabStripLayout::TabSlot is declared and defined in the .cc
// file, we can't move this method out of this file.
void TabStripLayoutHelper::FillGroupInfo(
    std::vector<TabWidthConstraints>& tab_widths) {
  DCHECK(use_vertical_tabs_)
      << "Must be called only when |use_vertical_tabs_| is true";

  for (auto i = 0u; i < tab_widths.size(); i++) {
    auto& tab_width_constraints = tab_widths.at(i);
    tab_width_constraints.set_is_tab_in_group(
        slots_.at(i).type == TabSlotView::ViewType::kTab &&
        slots_.at(i).view->group().has_value());
  }
}

void TabStripLayoutHelper::FillNestingInfo(
    std::vector<TabWidthConstraints>& tab_widths) {
  if (!use_vertical_tabs_ || !use_tree_tabs_) {
    return;
  }

  for (int i = 0; i < static_cast<int>(slots_.size()); i++) {
    auto& tab_width = tab_widths[i];
    auto& slot_view = slots_.at(i).view;
    tab_width.state().set_nesting_info(slot_view->GetTabNestingInfo());
    if (slot_view->IsInCollapsedTreeTabNode()) {
      tab_width.state().set_open(TabOpen::kClosed);
    }
  }
}

std::pair<std::vector<gfx::Rect>, LayoutDomain>
TabStripLayoutHelper::CalculateBoundsExcludingHiddenWebPanels(
    std::vector<TabWidthConstraints>& tab_widths,
    std::optional<int> available_width) {
  if (use_vertical_tabs_) {
    FillGroupInfo(tab_widths);
    FillNestingInfo(tab_widths);
  }

  auto calculate = [&](const std::vector<TabWidthConstraints>& widths) {
    if (use_vertical_tabs_) {
      return tabs::CalculateVerticalTabBounds(
          widths, available_width,
          GetBraveTabStrip()->ShouldShowPinnedTabsInGrid(),
          GetBraveTabStrip()->GetVerticalTabSize());
    }
    return CalculateTabBounds(widths, available_width);
  };

  std::vector<bool> hidden(slots_.size(), false);
  bool any_hidden = false;
  for (size_t i = 0; i < slots_.size(); ++i) {
    if (slots_[i].type == TabSlotView::ViewType::kTab && slots_[i].view) {
      const Tab* tab = static_cast<const Tab*>(slots_[i].view.get());
      const tabs::TabInterface* tab_interface = tab->tab_handle().Get();
      if (tab_interface &&
          sidebar::HasWebPanelMarker(tab_interface->GetContents())) {
        hidden[i] = true;
        any_hidden = true;
      }
    }
  }

  if (!any_hidden) {
    return calculate(tab_widths);
  }

  std::vector<TabWidthConstraints> visible_widths;
  visible_widths.reserve(tab_widths.size());
  for (size_t i = 0; i < tab_widths.size(); ++i) {
    if (!hidden[i]) {
      visible_widths.push_back(tab_widths[i]);
    }
  }

  if (visible_widths.empty()) {
    return {std::vector<gfx::Rect>(slots_.size()),
            LayoutDomain::kInactiveWidthEqualsActiveWidth};
  }

  auto [visible_bounds, layout_domain] = calculate(visible_widths);
  std::vector<gfx::Rect> full_bounds(slots_.size());
  size_t visible_idx = 0;
  int trailing_x = 0;
  int trailing_y = 0;
  for (size_t i = 0; i < slots_.size(); ++i) {
    if (!hidden[i]) {
      full_bounds[i] = visible_bounds[visible_idx++];
      trailing_x = std::max(trailing_x, full_bounds[i].right());
      trailing_y = std::max(trailing_y, full_bounds[i].bottom());
    } else {
      full_bounds[i] = gfx::Rect(trailing_x, trailing_y, 0, 0);
    }
  }
  return {std::move(full_bounds), layout_domain};
}
