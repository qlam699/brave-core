/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/webui/brave_canvas/brave_canvas_context_menu.h"

#include <algorithm>
#include <array>
#include <utility>

#include "base/functional/function_ref.h"
#include "base/strings/utf_string_conversions.h"
#include "brave/browser/ui/layout/window_layout_controller.h"
#include "brave/browser/ui/tabs/public/web_panel_marker.h"
#include "brave/grit/brave_generated_resources.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model_delegate.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "components/strings/grit/components_strings.h"
#include "components/tab_groups/tab_group_color.h"
#include "components/tab_groups/tab_group_visual_data.h"
#include "components/tabs/public/tab_group.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/gfx/geometry/point.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/range/range.h"
#include "ui/views/widget/widget.h"
#include "url/gurl.h"

#if BUILDFLAG(ENABLE_CONTAINERS)
#include "brave/browser/containers/containers_service_factory.h"
#include "brave/browser/ui/browser_commands.h"
#include "brave/browser/ui/containers/containers_menu_model.h"
#include "brave/components/containers/core/browser/containers_service.h"
#include "brave/components/containers/core/common/features.h"
#include "chrome/common/webui_url_constants.h"
#include "ui/compositor/compositor.h"
#endif

namespace {

enum Command {
  kOpenPreview = 1,
  kDuplicate,
  kRemoveFromGroup,
  kCloseTabs,
  kCloseOtherTabs,
  kToggleGroup,
  kNewTabInGroup,
  kRenameGroup,
  kUngroup,
  kCloseGroup,
  kNewTab,
  kTidy,
  kAddToNewGroup,
  // Followed by one command for each other group.
  kFirstGroup = 1000,
  // Followed by one command for each color.
  kFirstColor = 2000,
};

struct GroupColor {
  tab_groups::TabGroupColorId id;
  int label;
};

constexpr auto kColors = std::to_array<GroupColor>({
    {tab_groups::TabGroupColorId::kGrey, IDS_TAB_GROUP_COLOR_GREY},
    {tab_groups::TabGroupColorId::kBlue, IDS_TAB_GROUP_COLOR_BLUE},
    {tab_groups::TabGroupColorId::kRed, IDS_TAB_GROUP_COLOR_RED},
    {tab_groups::TabGroupColorId::kYellow, IDS_TAB_GROUP_COLOR_YELLOW},
    {tab_groups::TabGroupColorId::kGreen, IDS_TAB_GROUP_COLOR_GREEN},
    {tab_groups::TabGroupColorId::kPink, IDS_TAB_GROUP_COLOR_PINK},
    {tab_groups::TabGroupColorId::kPurple, IDS_TAB_GROUP_COLOR_PURPLE},
    {tab_groups::TabGroupColorId::kCyan, IDS_TAB_GROUP_COLOR_CYAN},
    {tab_groups::TabGroupColorId::kOrange, IDS_TAB_GROUP_COLOR_ORANGE},
});

}  // namespace

#if BUILDFLAG(ENABLE_CONTAINERS)
// Opens a new tab in the chosen container.
class BraveCanvasContextMenu::NewTabContainersDelegate
    : public containers::ContainersMenuModel::Delegate {
 public:
  NewTabContainersDelegate(BrowserWindowInterface& browser,
                           BraveCanvasContextMenu& menu)
      : browser_(browser), menu_(menu) {}

  // containers::ContainersMenuModel::Delegate:
  void OnContainerSelected(
      const containers::mojom::ContainerPtr& container) override {
    Open([&] {
      brave::OpenUrlInContainer(&*browser_, GURL(chrome::kChromeUINewTabURL),
                                container, /*is_link=*/false);
    });
  }
  void OnNoContainerSelected() override {
    Open([&] {
      brave::OpenUrlWithoutContainer(
          &*browser_, GURL(chrome::kChromeUINewTabURL), /*is_link=*/false);
    });
  }
  void OnNewTemporaryContainerSelected() override {
    Open([&] {
      brave::CreateTemporaryContainerAndOpenUrl(
          &*browser_, GURL(chrome::kChromeUINewTabURL), /*is_link=*/false);
    });
  }
  base::flat_set<std::string> GetCurrentContainerIds() override { return {}; }
  BrowserWindowInterface* GetBrowserToOpenSettings() override {
    return &*browser_;
  }
  float GetScaleFactor() override {
    return BrowserView::GetBrowserViewForBrowser(&*browser_)
        ->GetWidget()
        ->GetCompositor()
        ->device_scale_factor();
  }

 private:
  // Runs `open`, then puts the tab it opened in the menu's group.
  void Open(base::FunctionRef<void()> open) {
    // Read first: the new tab takes over the selection.
    const auto group = menu_->TargetGroup();
    auto* tab_strip = browser_->GetTabStripModel();
    const int count = tab_strip->count();
    open();
    if (group && tab_strip->count() > count &&
        tab_strip->group_model()->ContainsTabGroup(*group)) {
      tab_strip->AddToExistingGroup({tab_strip->active_index()}, *group);
    }
  }

  const raw_ref<BrowserWindowInterface> browser_;
  const raw_ref<BraveCanvasContextMenu> menu_;
};
#endif

BraveCanvasContextMenu::BraveCanvasContextMenu(
    BrowserWindowInterface& browser,
    brave_canvas::mojom::Page& page,
    std::vector<tabs::TabHandle> tabs,
    std::optional<tab_groups::TabGroupId> group,
    bool group_expanded)
    : browser_(browser), page_(page), tabs_(std::move(tabs)), group_(group) {
  if (group_) {
    BuildGroupMenu(group_expanded);
  } else if (!tabs_.empty()) {
    BuildTabMenu();
  } else {
    BuildBackgroundMenu();
  }
}

BraveCanvasContextMenu::~BraveCanvasContextMenu() = default;

void BraveCanvasContextMenu::Show(const gfx::Point& screen_point) {
  auto* view = BrowserView::GetBrowserViewForBrowser(&*browser_);
  if (!view || !view->GetWidget()) {
    return;
  }
  runner_ = std::make_unique<views::MenuRunner>(
      &menu_,
      views::MenuRunner::HAS_MNEMONICS | views::MenuRunner::CONTEXT_MENU);
  runner_->RunMenuAt(
      view->GetWidget(), nullptr, gfx::Rect(screen_point, gfx::Size()),
      views::MenuAnchorPosition::kTopLeft, ui::mojom::MenuSourceType::kMouse);
}

TabStripModel* BraveCanvasContextMenu::model() const {
  return browser_->GetTabStripModel();
}

std::vector<int> BraveCanvasContextMenu::Indices() const {
  std::vector<int> indices;
  for (const auto& handle : tabs_) {
    if (auto* tab = handle.Get()) {
      const int index = model()->GetIndexOfTab(tab);
      if (index != TabStripModel::kNoTab) {
        indices.push_back(index);
      }
    }
  }
  std::ranges::sort(indices);
  return indices;
}

bool BraveCanvasContextMenu::GroupExists() const {
  return group_ && model()->group_model() &&
         model()->group_model()->ContainsTabGroup(*group_);
}

void BraveCanvasContextMenu::BuildTabMenu() {
  if (tabs_.size() == 1) {
    menu_.AddItemWithStringId(kOpenPreview, IDS_BRAVE_CANVAS_MENU_OPEN_PREVIEW);
  }
  menu_.AddItemWithStringId(kDuplicate, IDS_BRAVE_CANVAS_MENU_DUPLICATE);
  AddContainerSubmenu();
  menu_.AddSeparator(ui::NORMAL_SEPARATOR);

  if (auto* groups = model()->group_model()) {
    add_to_group_menu_.AddItemWithStringId(kAddToNewGroup,
                                           IDS_BRAVE_CANVAS_MENU_NEW_GROUP);
    other_groups_ = groups->ListTabGroups();
    for (size_t i = 0; i < other_groups_.size(); ++i) {
      std::u16string title =
          groups->GetTabGroup(other_groups_[i])->visual_data()->title();
      if (title.empty()) {
        title = l10n_util::GetStringUTF16(IDS_BRAVE_CANVAS_UNTITLED_STACK);
      }
      add_to_group_menu_.AddItem(kFirstGroup + i, title);
    }
    menu_.AddSubMenuWithStringId(kAddToNewGroup,
                                 IDS_BRAVE_CANVAS_MENU_ADD_TO_GROUP,
                                 &add_to_group_menu_);
    if (std::ranges::any_of(Indices(), [this](int index) {
          return model()->GetTabGroupForTab(index).has_value();
        })) {
      menu_.AddItemWithStringId(kRemoveFromGroup,
                                IDS_BRAVE_CANVAS_MENU_REMOVE_FROM_GROUP);
    }
    menu_.AddSeparator(ui::NORMAL_SEPARATOR);
  }

  menu_.AddItemWithStringId(kCloseTabs, IDS_BRAVE_CANVAS_MENU_CLOSE_TAB);
  menu_.AddItemWithStringId(kCloseOtherTabs,
                            IDS_BRAVE_CANVAS_MENU_CLOSE_OTHER_TABS);
}

void BraveCanvasContextMenu::BuildGroupMenu(bool expanded) {
  menu_.AddItemWithStringId(kToggleGroup,
                            expanded ? IDS_BRAVE_CANVAS_MENU_COLLAPSE_GROUP
                                     : IDS_BRAVE_CANVAS_MENU_EXPAND_GROUP);
  menu_.AddItemWithStringId(kNewTabInGroup,
                            IDS_BRAVE_CANVAS_MENU_NEW_TAB_IN_GROUP);
  AddContainerSubmenu();
  menu_.AddSeparator(ui::NORMAL_SEPARATOR);
  menu_.AddItemWithStringId(kRenameGroup, IDS_BRAVE_CANVAS_MENU_RENAME_GROUP);
  for (size_t i = 0; i < kColors.size(); ++i) {
    color_menu_.AddRadioItem(kFirstColor + i,
                             l10n_util::GetStringUTF16(kColors[i].label),
                             /*group_id=*/0);
  }
  menu_.AddSubMenuWithStringId(kFirstColor, IDS_BRAVE_CANVAS_MENU_GROUP_COLOR,
                               &color_menu_);
  menu_.AddSeparator(ui::NORMAL_SEPARATOR);
  menu_.AddItemWithStringId(kUngroup, IDS_BRAVE_CANVAS_MENU_UNGROUP);
  menu_.AddItemWithStringId(kCloseGroup, IDS_BRAVE_CANVAS_MENU_CLOSE_GROUP);
}

void BraveCanvasContextMenu::BuildBackgroundMenu() {
  menu_.AddItemWithStringId(kNewTab, IDS_BRAVE_CANVAS_MENU_NEW_TAB);
  AddContainerSubmenu();
  menu_.AddSeparator(ui::NORMAL_SEPARATOR);
  menu_.AddItemWithStringId(kTidy, IDS_BRAVE_CANVAS_MENU_TIDY);
}

std::optional<tab_groups::TabGroupId> BraveCanvasContextMenu::TargetGroup()
    const {
  if (group_) {
    return group_;
  }
  auto* tab = tabs_.empty() ? nullptr : tabs_.front().Get();
  return tab ? tab->GetGroup() : std::nullopt;
}

void BraveCanvasContextMenu::AddContainerSubmenu() {
#if BUILDFLAG(ENABLE_CONTAINERS)
  if (!base::FeatureList::IsEnabled(containers::features::kContainers)) {
    return;
  }
  auto* service =
      ContainersServiceFactory::GetForProfile(browser_->GetProfile());
  if (!service || !service->ShouldShowContainerControls()) {
    return;
  }
  new_tab_delegate_ =
      std::make_unique<NewTabContainersDelegate>(*browser_, *this);
  new_tab_menu_ = std::make_unique<containers::ContainersMenuModel>(
      *new_tab_delegate_, *service);
  menu_.AddSubMenuWithStringId(
      kNewTab, IDS_BRAVE_CANVAS_MENU_NEW_TAB_IN_CONTAINER, new_tab_menu_.get());
#endif
}

bool BraveCanvasContextMenu::IsCommandIdChecked(int command_id) const {
  if (command_id < kFirstColor || !GroupExists()) {
    return false;
  }
  return model()->group_model()->GetTabGroup(*group_)->visual_data()->color() ==
         kColors[command_id - kFirstColor].id;
}

void BraveCanvasContextMenu::ExecuteCommand(int command_id, int event_flags) {
  // The tabs or the group may have gone while the menu was open.
  if (group_ && !GroupExists()) {
    return;
  }
  const std::vector<int> indices = Indices();
  if (!tabs_.empty() && indices.empty()) {
    return;
  }

  if (command_id >= kFirstColor) {
    const auto* data =
        model()->group_model()->GetTabGroup(*group_)->visual_data();
    model()->ChangeTabGroupVisuals(
        *group_,
        tab_groups::TabGroupVisualData(data->title(),
                                       kColors[command_id - kFirstColor].id,
                                       data->is_collapsed()),
        /*is_customized=*/true);
    return;
  }
  if (command_id >= kFirstGroup) {
    const auto& group = other_groups_[command_id - kFirstGroup];
    if (model()->group_model()->ContainsTabGroup(group)) {
      model()->AddToExistingGroup(indices, group);
    }
    return;
  }

  switch (command_id) {
    case kOpenPreview:
      if (auto* layout =
              ninja_layout::WindowLayoutController::From(&*browser_)) {
        layout->OpenCard(indices.front());
      }
      break;
    case kDuplicate:
      // From the last, so the indices still to be done do not move.
      for (auto it = indices.rbegin(); it != indices.rend(); ++it) {
        if (model()->delegate()->CanDuplicateContentsAt(*it)) {
          model()->delegate()->DuplicateContentsAt(*it);
        }
      }
      break;
    case kAddToNewGroup:
      model()->AddToNewGroup(indices);
      break;
    case kRemoveFromGroup:
      model()->RemoveFromGroup(indices);
      break;
    case kCloseTabs:
      for (auto it = indices.rbegin(); it != indices.rend(); ++it) {
        model()->CloseWebContentsAt(
            *it, TabCloseTypes::CLOSE_USER_GESTURE |
                     TabCloseTypes::CLOSE_CREATE_HISTORICAL_TAB);
      }
      break;
    case kCloseOtherTabs:
      CloseOtherTabs();
      break;
    case kToggleGroup:
      page_->OnToggleStack(group_->ToString());
      break;
    case kNewTabInGroup:
      NewTabInGroup();
      break;
    case kRenameGroup:
      page_->OnRenameStack(group_->ToString());
      break;
    case kUngroup:
    case kCloseGroup: {
      if (command_id == kCloseGroup) {
        model()->CloseAllTabsInGroup(*group_);
        break;
      }
      const gfx::Range range =
          model()->group_model()->GetTabGroup(*group_)->ListTabs();
      std::vector<int> members;
      for (size_t i = range.start(); i < range.end(); ++i) {
        members.push_back(i);
      }
      model()->RemoveFromGroup(members);
      break;
    }
    case kNewTab:
      chrome::NewTab(&*browser_, NewTabTypes::kNewTabContextMenu);
      break;
    case kTidy:
      page_->OnTidy();
      break;
  }
}

void BraveCanvasContextMenu::CloseOtherTabs() {
  const std::vector<int> kept = Indices();
  for (int i = model()->count() - 1; i >= 0; --i) {
    // Pinned tabs stay, as with the tab strip's command. Web panel tabs have no
    // card.
    if (std::ranges::binary_search(kept, i) || model()->IsTabPinned(i) ||
        WebPanelMarker::FromWebContents(model()->GetWebContentsAt(i))) {
      continue;
    }
    model()->CloseWebContentsAt(i,
                                TabCloseTypes::CLOSE_USER_GESTURE |
                                    TabCloseTypes::CLOSE_CREATE_HISTORICAL_TAB);
  }
}

void BraveCanvasContextMenu::NewTabInGroup() {
  const gfx::Range range =
      model()->group_model()->GetTabGroup(*group_)->ListTabs();
  chrome::AddTabAt(&*browser_, GURL(), static_cast<int>(range.end()),
                   /*foreground=*/true, group_);
}
