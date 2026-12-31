/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_WEBUI_BRAVE_CANVAS_BRAVE_CANVAS_CONTEXT_MENU_H_
#define BRAVE_BROWSER_UI_WEBUI_BRAVE_CANVAS_BRAVE_CANVAS_CONTEXT_MENU_H_

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/memory/raw_ref.h"
#include "brave/components/brave_canvas/common/brave_canvas.mojom.h"
#include "brave/components/containers/buildflags/buildflags.h"
#include "components/tab_groups/tab_group_id.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/menus/simple_menu_model.h"
#include "ui/views/controls/menu/menu_runner.h"

class BrowserWindowInterface;
class TabStripModel;

namespace gfx {
class Point;
}  // namespace gfx

#if BUILDFLAG(ENABLE_CONTAINERS)
namespace containers {
class ContainersMenuModel;
}  // namespace containers
#endif

// The right-click menu of the canvas: of tabs, of a stack (a tab group), or of
// the bare canvas when it is given neither.
class BraveCanvasContextMenu : public ui::SimpleMenuModel::Delegate {
 public:
  // `page` does what only changes what the canvas shows.
  BraveCanvasContextMenu(BrowserWindowInterface& browser,
                         brave_canvas::mojom::Page& page,
                         std::vector<tabs::TabHandle> tabs,
                         std::optional<tab_groups::TabGroupId> group,
                         bool group_expanded);
  BraveCanvasContextMenu(const BraveCanvasContextMenu&) = delete;
  BraveCanvasContextMenu& operator=(const BraveCanvasContextMenu&) = delete;
  ~BraveCanvasContextMenu() override;

  void Show(const gfx::Point& screen_point);

  // ui::SimpleMenuModel::Delegate:
  bool IsCommandIdChecked(int command_id) const override;
  void ExecuteCommand(int command_id, int event_flags) override;

 private:
  class NewTabContainersDelegate;

  TabStripModel* model() const;
  // Tab strip indices of the tabs still there, in order.
  std::vector<int> Indices() const;
  bool GroupExists() const;
  void BuildTabMenu();
  void BuildGroupMenu(bool expanded);
  void BuildBackgroundMenu();
  // Adds nothing if the profile has no containers to offer.
  void AddContainerSubmenu();
  // The group a tab opened from this menu belongs to: the group clicked, or
  // that of the tab clicked.
  std::optional<tab_groups::TabGroupId> TargetGroup() const;
  void CloseOtherTabs();
  void NewTabInGroup();

  const raw_ref<BrowserWindowInterface> browser_;
  const raw_ref<brave_canvas::mojom::Page> page_;
  const std::vector<tabs::TabHandle> tabs_;
  const std::optional<tab_groups::TabGroupId> group_;
  // The groups offered by "Add to group".
  std::vector<tab_groups::TabGroupId> other_groups_;

  ui::SimpleMenuModel menu_{this};
  ui::SimpleMenuModel add_to_group_menu_{this};
  ui::SimpleMenuModel color_menu_{this};
#if BUILDFLAG(ENABLE_CONTAINERS)
  std::unique_ptr<NewTabContainersDelegate> new_tab_delegate_;
  std::unique_ptr<containers::ContainersMenuModel> new_tab_menu_;
#endif
  // Last, so it goes before the models.
  std::unique_ptr<views::MenuRunner> runner_;
};

#endif  // BRAVE_BROWSER_UI_WEBUI_BRAVE_CANVAS_BRAVE_CANVAS_CONTEXT_MENU_H_
