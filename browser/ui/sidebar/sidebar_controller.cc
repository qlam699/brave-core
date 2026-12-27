/* Copyright (c) 2021 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/sidebar/sidebar_controller.h"

#include <optional>
#include <string>
#include <vector>

#include "base/check.h"
#include "base/check_op.h"
#include "base/feature_list.h"
#include "base/functional/bind.h"
#include "brave/browser/misc_metrics/profile_misc_metrics_service.h"
#include "brave/browser/misc_metrics/profile_misc_metrics_service_factory.h"
#include "brave/browser/ui/sidebar/sidebar.h"
#include "brave/browser/ui/sidebar/sidebar_model.h"
#include "brave/browser/ui/sidebar/sidebar_service_factory.h"
#include "brave/browser/ui/sidebar/sidebar_utils.h"
#include "brave/browser/ui/sidebar/sidebar_web_panel_controller.h"
#include "brave/browser/ui/tabs/public/web_panel_marker.h"
#include "brave/components/ai_chat/core/common/buildflags/buildflags.h"
#include "brave/components/containers/buildflags/buildflags.h"
#include "brave/components/sidebar/browser/pref_names.h"
#include "brave/components/sidebar/browser/sidebar_service.h"
#include "brave/components/sidebar/common/features.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/browser_window.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/profile_browser_collection.h"
#include "chrome/browser/ui/navigator/browser_navigator.h"
#include "chrome/browser/ui/navigator/browser_navigator_params.h"
#include "chrome/browser/ui/navigator/browser_navigator_params_utils.h"
#include "chrome/browser/ui/side_panel/side_panel_entry.h"
#include "chrome/browser/ui/side_panel/side_panel_enums.h"
#include "chrome/browser/ui/side_panel/side_panel_ui.h"
#include "chrome/browser/ui/singleton_tabs.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/mojom/window_open_disposition.mojom.h"

#if BUILDFLAG(ENABLE_AI_CHAT)
#include "brave/components/ai_chat/core/browser/ai_chat_metrics.h"
#endif  // BUILDFLAG(ENABLE_AI_CHAT)

#if BUILDFLAG(ENABLE_CONTAINERS)
#include "brave/browser/containers/container_specifier_utils.h"
#include "brave/components/containers/content/browser/storage_partition_utils.h"
#include "brave/components/containers/core/browser/container_specifier.h"
#include "brave/components/containers/core/common/features.h"
#include "content/public/browser/storage_partition_config.h"
#endif

namespace sidebar {

namespace {

#if BUILDFLAG(ENABLE_AI_CHAT)
void RecordLeoOpenedViaSidebar(Profile* profile) {
  auto* profile_metrics =
      misc_metrics::ProfileMiscMetricsServiceFactory::GetServiceForContext(
          profile);
  if (!profile_metrics) {
    return;
  }

  if (auto* ai_chat_metrics = profile_metrics->GetAIChatMetrics()) {
    ai_chat_metrics->HandleOpenViaEntryPoint(ai_chat::EntryPoint::kSidebar);
  }
}
#endif  // BUILDFLAG(ENABLE_AI_CHAT)

std::vector<int> GetAllExistingTabIndexForHost(TabStripModel* tab_strip_model,
                                               std::string_view host) {
  const int tab_count = tab_strip_model->count();
  std::vector<int> all_index;
  for (int i = 0; i < tab_count; ++i) {
    content::WebContents* tab = tab_strip_model->GetWebContentsAt(i);
    if (tab->GetVisibleURL().host() == host) {
      all_index.push_back(i);
    }
  }

  return all_index;
}

}  // namespace

DEFINE_USER_DATA(SidebarController);

SidebarController::SidebarController(BrowserWindowInterface* browser,
                                     Profile* profile)
    : tab_strip_model_(browser->GetTabStripModel()),
      profile_(profile),
      browser_(browser),
      sidebar_model_(new SidebarModel(profile_)),
      scoped_unowned_user_data_(browser->GetUnownedUserDataHost(), *this) {
  sidebar_service_observed_.Observe(GetSidebarService());
  tab_strip_model_->AddObserver(this);
}

SidebarController::~SidebarController() = default;

// static
SidebarController* SidebarController::From(BrowserWindowInterface* browser) {
  return Get(browser->GetUnownedUserDataHost());
}

bool SidebarController::IsActiveIndex(std::optional<size_t> index) const {
  return sidebar_model_->active_index() == index;
}

bool SidebarController::DoesBrowserHaveOpenedTabForItem(
    const SidebarItem& item) const {
  // This method is only for builtin item's icon state updating.
  DCHECK(item.is_built_in_type());
  DCHECK(!item.opens_in_panel());

  bool result = false;
  ProfileBrowserCollection::GetForProfile(profile_)->ForEach(
      [&item, &result](BrowserWindowInterface* browser) {
        const auto all_index = GetAllExistingTabIndexForHost(
            browser->GetTabStripModel(), item.url.host());
        if (!all_index.empty()) {
          result = true;
          return false;
        }
        return true;
      });

  return result;
}

void SidebarController::TearDownPreBrowserWindowDestruction() {
  web_panel_controller_.reset();
  sidebar_service_observed_.Reset();
  sidebar_ = nullptr;
}

void SidebarController::CloseWebPanelForShutdown() {
  if (web_panel_controller_) {
    web_panel_controller_->CloseWebPanelForShutdown();
  }
}

bool SidebarController::IsWebPanelTab(
    const content::WebContents* contents) const {
  // Deliberately not GetWebPanelController(), which would lazily create a
  // controller for a window that never opened a panel.
  return web_panel_controller_ &&
         web_panel_controller_->IsPanelContents(contents);
}

void SidebarController::OnItemPressed(
    size_t index,
    ui::mojom::WindowOpenDisposition disposition) {
  CHECK_LT(index, sidebar_model_->GetAllSidebarItems().size());
  const auto& item = sidebar_model_->GetAllSidebarItems()[index];

  if (item.is_web_panel_type()) {
    auto* web_panel_controller = GetWebPanelController();
    CHECK(web_panel_controller);

    // Try to close side panel as we could open web panel.
    // Otherwise, it's no-op. The side panel shouldn't animate out while the
    // web panel takes over its space - the two should swap in one frame, which
    // means the web panel must not animate in either.
    // Unlike the open direction (ShouldSuppressSidePanelOpenAnimation()), the
    // coordinator can't decide this: Close() runs for every close reason and
    // the web panel isn't open yet, so only this call site knows it's a swap.
    const bool replacing_side_panel = GetSidePanelUI()->IsSidePanelShowing();
    GetSidePanelUI()->Close(SidePanelEntryHideReason::kSidePanelClosed,
                            /*suppress_animations=*/true);
    web_panel_controller->ToggleWebPanel(item, replacing_side_panel);
    return;
  }

  // Built-in panel items are handled by SidePanelCoordinator.
  if (item.is_side_panel_type()) {
#if BUILDFLAG(ENABLE_AI_CHAT)
    if (item.built_in_item_type == SidebarItem::BuiltInItemType::kChatUI) {
      RecordLeoOpenedViaSidebar(profile_);
    }
#endif  // BUILDFLAG(ENABLE_AI_CHAT)

    GetSidePanelUI()->Toggle(
        SidePanelEntry::Key(sidebar::SidePanelIdFromSideBarItem(item)),
        SidePanelOpenTrigger::kToolbarButton);
    return;
  }

  if (disposition != ui::mojom::WindowOpenDisposition::kCurrentTab) {
    DCHECK_NE(ui::mojom::WindowOpenDisposition::kUnknown, disposition);
    NavigateParams params(profile_, item.url,
                          ui::PAGE_TRANSITION_AUTO_BOOKMARK);
    params.disposition = disposition;
    params.browser = browser_;
#if BUILDFLAG(ENABLE_CONTAINERS)
    if (!item.container_id.empty() &&
        base::FeatureList::IsEnabled(containers::features::kContainers)) {
      params.storage_partition_config =
          containers::GetStoragePartitionConfigForContainerSpecifier(
              profile_, containers::ContainerId(item.container_id));
    }
#endif
    Navigate(&params);
    return;
  }

  // Iterate whenever builtin shortcut type item icon clicks.
  if (item.is_built_in_type()) {
    IterateOrLoadAtActiveTab(item.url);
    return;
  }

  LoadAtTab(item.url, item.container_id);
}

SidePanelUI* SidebarController::GetSidePanelUI() {
  // For panel item activation, SidePanelUI is the single source of truth.
  auto* side_panel_ui = side_panel_ui_for_testing_
                            ? side_panel_ui_for_testing_.get()
                            : SidePanelUI::From(browser_);
  CHECK(side_panel_ui);
  return side_panel_ui;
}

void SidebarController::ToggleSidebarPinning() {
  sidebar_pinned_ = !sidebar_pinned_;
  sidebar_->UpdateSidebarVisibility();
}

bool SidebarController::ActiveTabFromOtherBrowsersForHost(const GURL& url) {
  bool found = false;
  ProfileBrowserCollection::GetForProfile(profile_)->ForEach(
      [this, &found, &url](BrowserWindowInterface* browser) {
        // Skip current browser. we are here because current active browser
        // doesn't have a tab that loads |url|.
        if (browser == browser_) {
          return true;
        }

        const auto all_index = GetAllExistingTabIndexForHost(
            browser->GetTabStripModel(), url.host());
        if (all_index.empty()) {
          return true;
        }

        // Pick first tab for simplicity.
        browser->GetTabStripModel()->ActivateTabAt(all_index[0]);
        BrowserWindow::FromBrowser(browser)->Activate();
        found = true;
        return false;
      });

  return found;
}

void SidebarController::IterateOrLoadAtActiveTab(const GURL& url) {
  // Get target tab index
  const auto all_index =
      GetAllExistingTabIndexForHost(tab_strip_model_, url.host());
  if (all_index.empty()) {
    if (ActiveTabFromOtherBrowsersForHost(url)) {
      return;
    }

    // Load at current active tab if there is no tab that loaded |url|.
    auto params = GetSingletonTabNavigateParams(browser_, url);
    params.disposition = ui::mojom::WindowOpenDisposition::kCurrentTab;
    Navigate(&params);
    return;
  }

  const int active_index = tab_strip_model_->active_index();
  for (const auto i : all_index) {
    if (i > active_index) {
      tab_strip_model_->ActivateTabAt(i);
      return;
    }
  }

  tab_strip_model_->ActivateTabAt(all_index[0]);
}

void SidebarController::LoadAtTab(const GURL& url,
                                  const std::string& container_id) {
  auto params = GetSingletonTabNavigateParams(browser_, url);
#if BUILDFLAG(ENABLE_CONTAINERS)
  if (!container_id.empty() &&
      base::FeatureList::IsEnabled(containers::features::kContainers)) {
    params.storage_partition_config =
        containers::GetStoragePartitionConfigForContainerSpecifier(
            profile_, containers::ContainerId(container_id));
  }
#endif

  int tab_index = -1;
  for (int i = 0; i < tab_strip_model_->count(); ++i) {
    content::WebContents* contents = tab_strip_model_->GetWebContentsAt(i);
    if (!contents || WebPanelMarker::FromWebContents(contents)) {
      continue;
    }
    if (contents->GetVisibleURL() != url &&
        contents->GetLastCommittedURL() != url) {
      continue;
    }
#if BUILDFLAG(ENABLE_CONTAINERS)
    if (containers::GetContainerIdForWebContents(contents) != container_id) {
      continue;
    }
#endif
    tab_index = i;
    break;
  }

  // If browser has a tab that already loaded |item.url| in this container,
  // just activate it.
  if (tab_index >= 0) {
    tab_strip_model_->ActivateTabAt(tab_index);
  } else {
    // Load on current tab.
    params.disposition = ui::mojom::WindowOpenDisposition::kCurrentTab;
    Navigate(&params);
  }
}

void SidebarController::OnWillRemoveItem(const SidebarItem& item,
                                         size_t index) {
  if (web_panel_controller_ && web_panel_controller_->HasPanelForItem(item)) {
    web_panel_controller_->DestroyWebPanelForItem(item);
  }
}

void SidebarController::OnItemUpdated(const SidebarItem& item,
                                      const SidebarItemUpdate& update) {
  if (update.panel_type_updated && web_panel_controller_ &&
      !item.is_web_panel_type() &&
      web_panel_controller_->HasPanelForItem(item)) {
    // The panel item just switched away from web-panel type. Hide is not
    // enough here: the live panel tab would otherwise stay around for an item
    // that no longer opens in the panel.
    const bool was_active = sidebar_model_->active_index() == update.index;
    web_panel_controller_->DestroyWebPanelForItem(item);
    if (was_active) {
      sidebar_model_->SetActiveIndex(std::nullopt);
    }
  }

  if (update.url_updated && web_panel_controller_ &&
      web_panel_controller_->HasPanelTab()) {
    web_panel_controller_->DestroyOrphanedPanels(
        sidebar_model_->GetAllSidebarItems());
  }

  if (update.use_mobile_user_agent_updated && web_panel_controller_ &&
      web_panel_controller_->HasPanelForItem(item)) {
    // The web panel's user-agent choice just changed. Reload its existing
    // WebContents under the new user agent while leaving other live panels
    // untouched.
    web_panel_controller_->ReapplyUserAgent(item);
  }

  if (update.freeze_timeout_updated && web_panel_controller_ &&
      web_panel_controller_->HasPanelForItem(item)) {
    web_panel_controller_->UpdateFreezeTimeout(item);
  }
}

void SidebarController::OnShowSidebarOptionChanged(
    SidebarService::ShowSidebarOption option) {
  // WebUI browser windows have no sidebar UI.
  if (!sidebar_) {
    return;
  }
  sidebar_pinned_ = false;
  sidebar_->SetSidebarShowOption(option);
}

void SidebarController::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  if (!sidebar_) {
    return;
  }

  // Item state depends on the tabs that are open and on the active tab.
  if (change.type() == TabStripModelChange::Type::kInserted ||
      change.type() == TabStripModelChange::Type::kRemoved ||
      selection.active_tab_changed()) {
    sidebar_->UpdateSidebarItemsState();
  }
}

void SidebarController::AddItemWithCurrentTab() {
  if (!sidebar::CanAddCurrentActiveTabToSidebar(browser_)) {
    return;
  }

  auto* active_contents = tab_strip_model_->GetActiveWebContents();
  DCHECK(active_contents);
  const GURL url = active_contents->GetVisibleURL();
  const std::u16string title = active_contents->GetTitle();
  SidebarItem item = IsWebPanelFeatureEnabled()
                         ? SidebarItem::CreateWebPanelItem(url, title)
                         : SidebarItem::CreateWebTabItem(url, title);
#if BUILDFLAG(ENABLE_CONTAINERS)
  if (base::FeatureList::IsEnabled(containers::features::kContainers)) {
    item.container_id =
        containers::GetContainerIdForWebContents(active_contents);
  }
#endif
  GetSidebarService()->AddItem(item);
}

void SidebarController::HandleSidePanelOpened(SidePanelEntryId id) {
  // We open side panel so close web panel if existed. The side panel is taking
  // the web panel's space, so the two swap in one frame - the matching
  // suppression for the side panel's own open is
  // ShouldSuppressSidePanelOpenAnimation().
  if (web_panel_controller_) {
    web_panel_controller_->CloseWebPanel(/*suppress_animations=*/true);
  }

  const auto item_type = BuiltInItemTypeFromSidePanelId(id);
  if (!item_type) {
    // An entry without a sidebar item is showing, so no item is active.
    sidebar_model_->SetActiveIndex(std::nullopt);
    return;
  }

  if (auto index = sidebar_model_->GetIndexOf(*item_type)) {
    sidebar_model_->SetActiveIndex(*index);
  }

#if BUILDFLAG(ENABLE_AI_CHAT)
  if (sidebar::features::kOpenOneShotLeoPanel.Get() &&
      item_type == SidebarItem::BuiltInItemType::kChatUI) {
    // Prevent one-time Leo panel open.
    profile_->GetPrefs()->SetBoolean(kLeoPanelOneShotOpen, true);
  }
#endif  // BUILDFLAG(ENABLE_AI_CHAT)
}

void SidebarController::HandleSidePanelClosed() {
  sidebar_model_->SetActiveIndex(std::nullopt);
}

bool SidebarController::ShouldSuppressSidePanelOpenAnimation() const {
  // The side panel shouldn't animate in over a web panel already occupying its
  // space. A hidden panel keeps its tab but is off screen, so it must not
  // suppress the side panel animation.
  return web_panel_controller_ && web_panel_controller_->IsWebPanelOnScreen();
}

void SidebarController::OnWebPanelStateChanged() {
  CHECK(web_panel_controller_);

  if (web_panel_controller_->HasOpenPanel()) {
    sidebar_model_->SetActiveIndex(
        sidebar_model_->GetIndexOf(web_panel_controller_->panel_item()));
  } else {
    // Panel closed. Only clear if the active item is still the panel's - a side
    // panel may already have taken over the active state.
    const auto index = sidebar_model_->active_index();
    if (index &&
        sidebar_model_->GetAllSidebarItems()[*index].is_web_panel_type()) {
      sidebar_model_->SetActiveIndex(std::nullopt);
    }
  }

  // Audio can keep playing after the panel UI is hidden, so the item badge has
  // to refresh even when the active index does not change.
  if (sidebar_) {
    sidebar_->UpdateSidebarItemsState();
  }
}

void SidebarController::SetSidebar(Sidebar& sidebar) {
  DCHECK(!sidebar_);
  sidebar_ = &sidebar;
}

SidebarWebPanelController* SidebarController::GetCreatedWebPanelController() {
  return web_panel_controller_.get();
}

SidebarWebPanelController* SidebarController::GetWebPanelController() {
  CHECK(IsWebPanelFeatureEnabled());

  // It's too early or late to get web panel controller.
  if (!sidebar_) {
    return nullptr;
  }

  if (!web_panel_controller_) {
    web_panel_controller_ = std::make_unique<SidebarWebPanelController>(
        *BrowserView::GetBrowserViewForBrowser(browser_),
        base::BindRepeating(&SidebarController::OnWebPanelStateChanged,
                            base::Unretained(this)));
  }

  return web_panel_controller_.get();
}

SidebarService* SidebarController::GetSidebarService() {
  return SidebarServiceFactory::GetForProfile(profile_);
}

}  // namespace sidebar
