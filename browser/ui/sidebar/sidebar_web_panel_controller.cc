/* Copyright (c) 2025 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/sidebar/sidebar_web_panel_controller.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "base/check_op.h"
#include "base/feature_list.h"
#include "base/functional/bind.h"
#include "base/task/sequenced_task_runner.h"
#include "brave/browser/ui/sidebar/sidebar_utils.h"
#include "brave/browser/ui/tabs/brave_tab_strip_model.h"
#include "brave/browser/ui/tabs/public/web_panel_marker.h"
#include "brave/browser/ui/views/frame/split_view/brave_multi_contents_view.h"
#include "brave/components/containers/buildflags/buildflags.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/resource_coordinator/tab_lifecycle_unit_external.h"
#include "chrome/browser/tab_contents/tab_util.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/navigator/browser_navigator.h"
#include "chrome/browser/ui/navigator/browser_navigator_params.h"
#include "chrome/browser/ui/recently_audible_helper.h"
#include "chrome/browser/ui/tabs/tab_muted_utils.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/contents_web_view.h"
#include "components/embedder_support/user_agent_utils.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_entry.h"
#include "content/public/browser/site_instance.h"
#include "content/public/browser/web_contents.h"
#include "extensions/buildflags/buildflags.h"
#include "third_party/blink/public/common/user_agent/user_agent_metadata.h"

#if BUILDFLAG(ENABLE_EXTENSIONS_CORE)
#include "extensions/browser/view_type_utils.h"
#include "extensions/common/mojom/view_type.mojom.h"
#endif

#if BUILDFLAG(ENABLE_CONTAINERS)
#include "brave/browser/containers/container_specifier_utils.h"
#include "brave/components/containers/content/browser/storage_partition_utils.h"
#include "brave/components/containers/core/browser/container_specifier.h"
#include "brave/components/containers/core/common/features.h"
#include "content/public/browser/storage_partition_config.h"
#endif

namespace sidebar {

namespace {

// Mirrors Chromium's own desktop "request mobile/tablet site" user-agent
// construction (chrome/browser/ui/browser_commands.cc,
// SetAndroidOsForTabletSite()) as OpenWebPanel() sets the UA override on a
// new WebContents before its first navigation. If we use
// SetAndroidOsForTabletSite(), we add extra cost - navigation first and then
// reapply.
constexpr char kOsOverrideForMobileSite[] = "Linux; Android 9; Chrome tablet";
constexpr char kChPlatformOverrideForTabletSite[] = "Android";

blink::UserAgentOverride BuildMobileUserAgentOverride() {
  blink::UserAgentOverride ua_override;
  const std::string product =
      embedder_support::GetProductAndVersion() + " Mobile";
  ua_override.ua_string_override =
      embedder_support::BuildUserAgentFromOSAndProduct(kOsOverrideForMobileSite,
                                                       product);
  ua_override.ua_metadata_override = embedder_support::GetUserAgentMetadata();
  ua_override.ua_metadata_override->mobile = true;
  ua_override.ua_metadata_override->form_factors = {blink::kTabletFormFactor};
  ua_override.ua_metadata_override->platform = kChPlatformOverrideForTabletSite;
  ua_override.ua_metadata_override->platform_version = std::string();
  return ua_override;
}

}  // namespace

SidebarWebPanelController::SidebarWebPanelController(
    BrowserView& browser_view,
    base::RepeatingClosure web_panel_state_changed)
    : browser_view_(browser_view),
      web_panel_state_changed_(std::move(web_panel_state_changed)) {
  CHECK(IsWebPanelFeatureEnabled());
  browser_view_->browser()->GetTabStripModel()->AddObserver(this);
}

SidebarWebPanelController::~SidebarWebPanelController() {
  // When browser closes while panel is open, tab strip model will be cleared
  // and panel_contents_ is also will be cleared out from
  // SidebarWebPanelController::OnTabRemoved()
  CHECK(!panel_contents_);
}

void SidebarWebPanelController::ToggleWebPanel(const SidebarItem& item,
                                               bool suppress_animations) {
  const bool same_item = panel_contents_ && panel_item_.url == item.url &&
                         panel_item_.container_id == item.container_id;

  // Pressing the item again mid-close reverses the animation in place: the tab
  // is still there, so there is nothing to recreate.
  if (state_ == State::kClosing && same_item) {
    state_ = State::kOpen;
    GetMultiContentsView()->CancelWebPanelCloseAnimation();
    web_panel_state_changed_.Run();
    return;
  }

  if (state_ == State::kOpen && same_item) {
    CloseWebPanel(suppress_animations);
    return;
  }

  // Reopening the same item reuses the live page instead of loading it again,
  // unless the stored container no longer matches the live panel page.
  if (state_ == State::kHidden && same_item) {
    if (!PanelMatchesItemContainer(item)) {
      CloseWebPanelImmediately();
      OpenWebPanel(item, /*animate=*/!suppress_animations);
      return;
    }
    ShowHiddenPanel(item, /*animate=*/!suppress_animations);
    return;
  }

  // Either a cold open, or one panel replacing another - including when the
  // item is the same but its url changed. Only a cold open that isn't taking
  // over the side panel's space animates; in every other case the strip is
  // already the width it will end up at.
  const bool had_panel_on_screen = IsWebPanelOnScreen();
  CloseWebPanelImmediately();
  OpenWebPanel(item, /*animate=*/!had_panel_on_screen && !suppress_animations);
}

bool SidebarWebPanelController::HasOpenPanel() const {
  return HasPanelTab() && panel_item_.IsValidItem() && state_ == State::kOpen;
}

bool SidebarWebPanelController::HasPanelTab() const {
  return !!panel_contents_;
}

bool SidebarWebPanelController::IsWebPanelOnScreen() const {
  return HasPanelTab() && (state_ == State::kOpen || state_ == State::kClosing);
}

std::unique_ptr<content::WebContents>
SidebarWebPanelController::CreatePanelWebContents(const SidebarItem& item) {
  Profile* profile = browser_view_->browser()->GetProfile();

  scoped_refptr<content::SiteInstance> site_instance;
#if BUILDFLAG(ENABLE_CONTAINERS)
  std::optional<content::StoragePartitionConfig> storage_partition_config;
  if (!item.container_id.empty() &&
      base::FeatureList::IsEnabled(containers::features::kContainers)) {
    storage_partition_config =
        containers::GetStoragePartitionConfigForContainerSpecifier(
            profile, containers::ContainerId(item.container_id));
  }
  site_instance = tab_util::GetSiteInstanceForNewTab(profile, item.url,
                                                     storage_partition_config);
#else
  site_instance = tab_util::GetSiteInstanceForNewTab(profile, item.url);
#endif

  content::WebContents::CreateParams create_params(profile, site_instance);
  return content::WebContents::Create(create_params);
}

bool SidebarWebPanelController::PanelMatchesItemContainer(
    const SidebarItem& item) const {
#if BUILDFLAG(ENABLE_CONTAINERS)
  if (!base::FeatureList::IsEnabled(containers::features::kContainers) ||
      !panel_contents_) {
    return true;
  }

  return containers::GetContainerIdForWebContents(panel_contents_) ==
         item.container_id;
#else
  return true;
#endif
}

void SidebarWebPanelController::OpenWebPanel(const SidebarItem& item,
                                             bool animate,
                                             bool show) {
  NavigateParams nav_params(browser_view_->browser(), item.url,
                            ui::PAGE_TRANSITION_TYPED);
  nav_params.disposition = ui::mojom::WindowOpenDisposition::kNewBackgroundTab;
  nav_params.tabstrip_index = 0;
  nav_params.tabstrip_add_types = AddTabTypes::ADD_PINNED;
#if BUILDFLAG(ENABLE_CONTAINERS)
  if (!item.container_id.empty() &&
      base::FeatureList::IsEnabled(containers::features::kContainers)) {
    nav_params.storage_partition_config =
        containers::GetStoragePartitionConfigForContainerSpecifier(
            browser_view_->browser()->GetProfile(),
            containers::ContainerId(item.container_id));
  }
#endif

  // Always pre-create the WebContents, so the exclusion marker is attached
  // before Navigate() inserts it into the tab strip. That insertion notifies
  // TabStripModelObservers (e.g. SharedPinnedTabService and
  // PinnedTabResetController) synchronously, so attaching the marker only
  // afterwards would already be too late.
  std::unique_ptr<content::WebContents> web_contents =
      CreatePanelWebContents(item);
  WebPanelMarker::CreateForWebContents(web_contents.get());

  content::NavigationController::LoadURLParams load_url_params(item.url);
  load_url_params.transition_type = ui::PAGE_TRANSITION_TYPED;
  if (item.use_mobile_user_agent) {
    web_contents->SetUserAgentOverride(BuildMobileUserAgentOverride(),
                                       /*override_in_new_tabs=*/false);
    load_url_params.override_user_agent =
        content::NavigationController::UA_OVERRIDE_TRUE;
  }
  nav_params.contents_to_insert = std::move(web_contents);

  Navigate(&nav_params);

  // Navigate(&nav_params) has several early-return paths that leave
  // nav_params.navigated_or_inserted_contents as nullptr.
  if (!nav_params.navigated_or_inserted_contents.get()) {
    return;
  }

  panel_contents_ = nav_params.navigated_or_inserted_contents.get();
  panel_item_ = item;
  state_ = show ? State::kOpen : State::kHidden;
  StartObservingPanelAudio();
  if (show) {
    GetMultiContentsView()->SetWebPanelContents(panel_contents_, animate);
  }
  PreparePanelContentsForDisplay();

  // Navigate() skips loading `url` when `contents_to_insert` is set, so start
  // the load here. It has to happen after Navigate() inserted the contents: a
  // chrome:// url creates its WebUI controller synchronously from this call,
  // and that controller expects a fully set up tab (TabFeatures, autofill
  // client, WebUI embedding context) which only the insertion provides.
  panel_contents_->GetController().LoadURLWithParams(load_url_params);
  if (!show) {
    KeepHiddenPanelAlive();
  }
  web_panel_state_changed_.Run();
}

void SidebarWebPanelController::ShowHiddenPanel(const SidebarItem& item,
                                                bool animate) {
  CHECK(panel_contents_);
  CHECK_EQ(state_, State::kHidden);

  ReleaseHiddenPanelKeepAlive();
  const bool user_agent_changed =
      panel_item_.use_mobile_user_agent != item.use_mobile_user_agent;
  panel_item_ = item;
  state_ = State::kOpen;
  GetMultiContentsView()->SetWebPanelContents(panel_contents_, animate);
  PreparePanelContentsForDisplay();
  if (user_agent_changed) {
    ReapplyUserAgent(item);
  }
  web_panel_state_changed_.Run();
}

void SidebarWebPanelController::PreparePanelContentsForDisplay() {
  CHECK(panel_contents_);

  // The panel is inserted as a background tab, so Chromium would otherwise
  // leave it hidden. Extensions, hover, and media all need a shown page.
  panel_contents_->WasShown();

  if (auto* lifecycle =
          resource_coordinator::TabLifecycleUnitExternal::FromWebContents(
              panel_contents_)) {
    lifecycle->SetAutoDiscardable(false);
  }

#if BUILDFLAG(ENABLE_EXTENSIONS_CORE)
  // Content scripts only run in tab contents. TabFeatures sets this on
  // insertion; keep it explicit so a later navigation still sees a tab.
  if (extensions::GetViewType(panel_contents_) ==
      extensions::mojom::ViewType::kInvalid) {
    extensions::SetViewType(panel_contents_,
                            extensions::mojom::ViewType::kTabContents);
  }
#endif
}

void SidebarWebPanelController::KeepHiddenPanelAlive() {
  if (!panel_contents_ || keep_page_visible_) {
    return;
  }
  keep_page_visible_ = panel_contents_->KeepPageVisible();
}

void SidebarWebPanelController::ReleaseHiddenPanelKeepAlive() {
  keep_page_visible_.RunAndReset();
}

void SidebarWebPanelController::ReapplyUserAgent(const SidebarItem& item) {
  CHECK(panel_contents_);
  panel_item_ = item;

  content::NavigationController& controller = panel_contents_->GetController();
  content::NavigationEntry* entry = controller.GetLastCommittedEntry();
  if (!entry) {
    return;
  }

  entry->SetIsOverridingUserAgent(item.use_mobile_user_agent);
  panel_contents_->SetUserAgentOverride(item.use_mobile_user_agent
                                            ? BuildMobileUserAgentOverride()
                                            : blink::UserAgentOverride(),
                                        /*override_in_new_tabs=*/false);
  controller.LoadOriginalRequestURL();
}

void SidebarWebPanelController::ToggleWebPanelAudioMute() {
  if (!panel_contents_) {
    return;
  }

  SetTabAudioMuted(panel_contents_, !panel_contents_->IsAudioMuted(),
                   TabMutedReason::kAudioIndicator, std::string());
}

bool SidebarWebPanelController::IsWebPanelMuted() const {
  return panel_contents_ && panel_contents_->IsAudioMuted();
}

bool SidebarWebPanelController::IsWebPanelRecentlyAudible() const {
  if (!panel_contents_) {
    return false;
  }

  if (auto* helper = RecentlyAudibleHelper::FromWebContents(panel_contents_)) {
    return helper->WasRecentlyAudible();
  }

  return panel_contents_->IsCurrentlyAudible();
}

void SidebarWebPanelController::StartObservingPanelAudio() {
  if (!panel_contents_) {
    return;
  }

  Observe(panel_contents_);
  recently_audible_subscription_ = {};
  if (auto* helper = RecentlyAudibleHelper::FromWebContents(panel_contents_)) {
    recently_audible_subscription_ =
        helper->RegisterRecentlyAudibleChangedCallback(base::BindRepeating(
            &SidebarWebPanelController::OnPanelRecentlyAudibleChanged,
            base::Unretained(this)));
  }
}

void SidebarWebPanelController::StopObservingPanelAudio() {
  recently_audible_subscription_ = {};
  Observe(nullptr);
}

void SidebarWebPanelController::NotifyPanelAudioStateChanged() {
  web_panel_state_changed_.Run();
}

void SidebarWebPanelController::OnPanelRecentlyAudibleChanged(
    bool was_recently_audible) {
  NotifyPanelAudioStateChanged();
}

void SidebarWebPanelController::OnAudioStateChanged(bool audible) {
  // RecentlyAudibleHelper already notifies through
  // OnPanelRecentlyAudibleChanged() when it is attached to the panel tab.
  if (RecentlyAudibleHelper::FromWebContents(panel_contents_)) {
    return;
  }
  NotifyPanelAudioStateChanged();
}

void SidebarWebPanelController::DidUpdateAudioMutingState(bool muted) {
  NotifyPanelAudioStateChanged();
}

void SidebarWebPanelController::CloseWebPanel(bool suppress_animations) {
  if (suppress_animations) {
    if (!HasOpenPanel() && state_ != State::kClosing) {
      return;
    }

    state_ = State::kClosing;

    // The side panel takes this space in the same frame, so the panel has to be
    // off screen before this returns. Finishing the hide can wait.
    GetMultiContentsView()->SetWebPanelContents(nullptr);

    // When CloseWebPanel() is invoked in a TabStripModel's notification,
    // finishing hide from this callstack is still safe because the tab stays,
    // but posting keeps the same ordering as the previous close path.
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&SidebarWebPanelController::FinishHide,
                                  weak_factory_.GetWeakPtr()));
    return;
  }

  if (!HasOpenPanel()) {
    return;
  }

  state_ = State::kClosing;
  if (GetMultiContentsView()->StartWebPanelCloseAnimation(
          base::BindOnce(&SidebarWebPanelController::FinishHide,
                         weak_factory_.GetWeakPtr()))) {
    // The panel is on its way out, so stop presenting it as active while it
    // animates.
    web_panel_state_changed_.Run();
    return;
  }

  FinishHide();
}

void SidebarWebPanelController::CloseWebPanelImmediately() {
  if (!HasPanelTab()) {
    return;
  }

  state_ = State::kClosing;
  GetMultiContentsView()->ResetWebPanelAnimation();
  GetMultiContentsView()->SetWebPanelContents(nullptr);
  ReleaseHiddenPanelKeepAlive();
  chrome::CloseWebContents(browser_view_->browser(), panel_contents_, false);
}

void SidebarWebPanelController::DestroyWebPanel() {
  CloseWebPanelImmediately();
}

void SidebarWebPanelController::FinishHide() {
  // The tab may already be gone - closed from the tab strip, or taken by
  // shutdown, while the animation was still running.
  if (state_ != State::kClosing || !panel_contents_) {
    return;
  }

  GetMultiContentsView()->SetWebPanelContents(nullptr);
  state_ = State::kHidden;
  KeepHiddenPanelAlive();
  web_panel_state_changed_.Run();
}

void SidebarWebPanelController::CloseWebPanelForShutdown() {
  // Deliberately HasPanelTab(), not HasOpenPanel(): a hidden or animating
  // panel still has its tab in the strip, and leaving it there would both
  // restore it next launch and trip the destructor's CHECK.
  if (!HasPanelTab()) {
    return;
  }

  ReleaseHiddenPanelKeepAlive();

  // chrome::CloseWebContents() hands the tab to the renderer whenever any frame
  // of the panel page has a beforeunload, unload, pagehide or visibilitychange
  // handler - most of the web - because TabStripModel::CloseWebContentses()
  // then skips the detach and waits for the reply. The tab would still be in
  // the strip while the caller snapshots the session on its next statement.
  // Detaching skips those handlers and removes the tab synchronously, which is
  // safe here because the shutdown paths have already run beforeunload for
  // every tab and the close can no longer be cancelled.
  auto* tab_strip_model = browser_view_->browser()->GetTabStripModel();
  const int index = tab_strip_model->GetIndexOfWebContents(panel_contents_);
  CHECK_NE(index, TabStripModel::kNoTab);
  tab_strip_model->DetachAndDeleteWebContentsAt(index);
}

void SidebarWebPanelController::ClearPanelState() {
  state_ = State::kClosed;
  ReleaseHiddenPanelKeepAlive();
  StopObservingPanelAudio();
  GetMultiContentsView()->SetWebPanelContents(nullptr);
  panel_contents_ = nullptr;
  panel_item_ = sidebar::SidebarItem();
  web_panel_state_changed_.Run();
}

BraveMultiContentsView* SidebarWebPanelController::GetMultiContentsView() {
  return const_cast<BraveMultiContentsView*>(
      std::as_const(*this).GetMultiContentsView());
}

const BraveMultiContentsView* SidebarWebPanelController::GetMultiContentsView()
    const {
  return static_cast<BraveMultiContentsView*>(
      browser_view_->multi_contents_view());
}

void SidebarWebPanelController::OnTabWillBeRemoved(tabs::TabHandle tab_handle) {
  if (!HasPanelTab()) {
    return;
  }

  tabs::TabInterface* tab = tab_handle.Get();
  CHECK(tab);
  if (panel_contents_ == tab->GetContents()) {
    ClearPanelState();
    return;
  }

  // If the panel's tab isn't active, OnActiveTabChanged() already refreshes
  // the main pane when needed.
  // OnActveTabChanged() won't be called while the panel tab is active.
  // And it results in main pane blank so we need to set web contents
  // in OnTabRemoved() manually.
  auto* tab_strip_model = browser_view_->browser()->GetTabStripModel();
  if (tab_strip_model->GetActiveWebContents() != panel_contents_) {
    return;
  }

  auto* multi_contents_view = GetMultiContentsView();
  auto* main_view = multi_contents_view->GetMainContentsView();
  if (main_view->web_contents() != tab->GetContents()) {
    return;
  }

  if (tab->IsSplit() && multi_contents_view->IsInSplitView()) {
    // |tab| is the split half currently in the main slot, about to be
    // destroyed. BraveBrowserView::OnSplitTabChanged() will collapse the
    // split next via MultiContentsView::CloseSplitView(), which just keeps
    // whatever slot is "main" and discards the other one - it has no way
    // to tell which half is closing. Left alone, that would keep |tab| and
    // throw away the surviving half. Normally a closing active tab also
    // changes TabStripModel's active tab, which triggers a real
    // OnActiveTabChanged() that fixes this up afterward; here the active
    // tab stays the panel's throughout, so that correction never runs.
    // Flip the main slot to the surviving half now, before the collapse.
    multi_contents_view->SwapMainContentsSlot();
    return;
  }

  std::optional<int> new_index =
      static_cast<BraveTabStripModel*>(tab_strip_model)
          ->DetermineNewSelectedIndexExcluding(tab, panel_contents_);
  content::WebContents* replacement = nullptr;
  if (new_index.has_value()) {
    // DetermineNewSelectedIndex() returns an index valid once |tab| has
    // actually been removed - this fires before that removal, while
    // |tab_strip_model| still has |tab| in it, so indices at or after
    // |tab|'s current slot are still one higher than the returned value.
    const int post_removal_index = new_index.value();
    const int index = tab_strip_model->GetIndexOfTab(tab);
    const int current_index = post_removal_index >= index
                                  ? post_removal_index + 1
                                  : post_removal_index;
    replacement = tab_strip_model->GetWebContentsAt(current_index);
  }
  main_view->SetWebContents(replacement);
}

}  // namespace sidebar
