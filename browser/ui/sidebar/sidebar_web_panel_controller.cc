/* Copyright (c) 2025 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/sidebar/sidebar_web_panel_controller.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/callback_list.h"
#include "base/check.h"
#include "base/check_op.h"
#include "base/feature_list.h"
#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/scoped_observation.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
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
#include "content/public/browser/visibility.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_observer.h"
#include "extensions/buildflags/buildflags.h"
#include "third_party/blink/public/common/user_agent/user_agent_metadata.h"
#include "ui/events/event.h"
#include "ui/events/types/event_type.h"
#include "ui/gfx/geometry/point.h"
#include "ui/views/widget/widget.h"

#if defined(USE_AURA)
#include "ui/aura/client/screen_position_client.h"
#include "ui/aura/window.h"
#include "ui/aura/window_observer.h"
#include "ui/events/event_handler.h"
#include "ui/events/event_target.h"
#include "ui/gfx/geometry/point_conversions.h"
#include "ui/gfx/geometry/point_f.h"
#else
#include "ui/events/event_observer.h"
#include "ui/views/event_monitor.h"
#include "ui/views/view.h"
#endif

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

bool ItemsMatchPanelIdentity(const SidebarItem& a, const SidebarItem& b) {
  return a.url == b.url && a.container_id == b.container_id;
}

bool ShouldClosePanelForPointerEvent(const ui::Event& event) {
  if (event.type() == ui::EventType::kTouchPressed) {
    return true;
  }
  if (event.type() != ui::EventType::kMousePressed) {
    return false;
  }
  const auto* mouse_event = event.AsMouseEvent();
  return mouse_event->IsLeftMouseButton() ||
         mouse_event->IsRightMouseButton() ||
         mouse_event->IsMiddleMouseButton();
}

}  // namespace

#if defined(USE_AURA)
class SidebarWebPanelController::OutsideClickEventObserver
    : public ui::EventHandler,
      public aura::WindowObserver {
 public:
  explicit OutsideClickEventObserver(SidebarWebPanelController& owner)
      : owner_(owner) {
    auto* widget = owner_->browser_view_->GetWidget();
    if (!widget || !widget->GetNativeWindow()) {
      return;
    }
    content_window_ = widget->GetNativeWindow();
    root_window_ = content_window_->GetRootWindow();
    if (!root_window_) {
      content_window_ = nullptr;
      return;
    }
    // Register on the root window at system priority so this runs before
    // wm::FocusController (default priority on the root window). When the web
    // panel is active and the user clicks the main contents, FocusController
    // synchronously activates the main tab and BrowserView::OnActiveTabChanged
    // detaches/reattaches the clicked WebContents, invalidating the event
    // target and stopping dispatch before content-window handlers can run.
    root_window_->AddPreTargetHandler(this,
                                      ui::EventTarget::Priority::kSystem);
    root_window_observation_.Observe(root_window_);
    if (content_window_ != root_window_) {
      content_window_observation_.Observe(content_window_);
    }
  }

  ~OutsideClickEventObserver() override { TearDown(); }

  OutsideClickEventObserver(const OutsideClickEventObserver&) = delete;
  OutsideClickEventObserver& operator=(const OutsideClickEventObserver&) =
      delete;

 private:
  void TearDown() {
    root_window_observation_.Reset();
    content_window_observation_.Reset();
    if (root_window_) {
      root_window_->RemovePreTargetHandler(this);
      root_window_ = nullptr;
    }
    content_window_ = nullptr;
  }

  // aura::WindowObserver:
  void OnWindowDestroying(aura::Window* window) override { TearDown(); }

  // ui::EventHandler:
  void OnEvent(ui::Event* event) override {
    if (!root_window_ || !content_window_ || !owner_->HasOpenPanel() ||
        !ShouldClosePanelForPointerEvent(*event)) {
      return;
    }
    auto* target_window = static_cast<aura::Window*>(event->target());
    if (!target_window || !content_window_->Contains(target_window)) {
      return;
    }
    gfx::PointF screen_location = event->AsLocatedEvent()->root_location_f();
    if (auto* screen_position_client =
            aura::client::GetScreenPositionClient(root_window_)) {
      screen_position_client->ConvertPointToScreen(root_window_,
                                                   &screen_location);
    }
    const gfx::Point screen_point = gfx::ToFlooredPoint(screen_location);
    if (owner_->GetMultiContentsView()->IsPointInMainContentsOutsideWebPanel(
            screen_point)) {
      owner_->OnClickedMainContentsOutsideWebPanel();
    }
  }

  raw_ref<SidebarWebPanelController> owner_;
  raw_ptr<aura::Window> root_window_ = nullptr;
  raw_ptr<aura::Window> content_window_ = nullptr;
  base::ScopedObservation<aura::Window, aura::WindowObserver>
      root_window_observation_{this};
  base::ScopedObservation<aura::Window, aura::WindowObserver>
      content_window_observation_{this};
};
#else
class SidebarWebPanelController::OutsideClickEventObserver
    : public ui::EventObserver {
 public:
  explicit OutsideClickEventObserver(SidebarWebPanelController& owner)
      : owner_(owner) {
    auto* widget = owner_->browser_view_->GetWidget();
    if (!widget || !widget->GetNativeWindow()) {
      return;
    }
    event_monitor_ = views::EventMonitor::CreateWindowMonitor(
        this, widget->GetNativeWindow(),
        {ui::EventType::kMousePressed, ui::EventType::kTouchPressed});
  }

  ~OutsideClickEventObserver() override = default;

  OutsideClickEventObserver(const OutsideClickEventObserver&) = delete;
  OutsideClickEventObserver& operator=(const OutsideClickEventObserver&) =
      delete;

 private:
  void OnEvent(const ui::Event& event) override {
    if (!owner_->HasOpenPanel() || !ShouldClosePanelForPointerEvent(event)) {
      return;
    }
    auto* widget = owner_->browser_view_->GetWidget();
    gfx::Point screen_point = event.AsLocatedEvent()->location();
    if (widget && widget->GetRootView()) {
      views::View::ConvertPointToScreen(widget->GetRootView(), &screen_point);
    }
    if (owner_->GetMultiContentsView()->IsPointInMainContentsOutsideWebPanel(
            screen_point)) {
      owner_->OnClickedMainContentsOutsideWebPanel();
    }
  }

  raw_ref<SidebarWebPanelController> owner_;
  std::unique_ptr<views::EventMonitor> event_monitor_;
};
#endif

struct SidebarWebPanelController::PanelEntry
    : public content::WebContentsObserver {
  PanelEntry(SidebarWebPanelController& owner,
             const SidebarItem& item,
             content::WebContents* contents)
      : owner_(owner), item(item), contents(contents) {}

  ~PanelEntry() override {
    CancelFreeze();
    StopObservingAudio();
  }

  void StartObservingAudio() {
    if (!contents) {
      return;
    }

    Observe(contents);
    recently_audible_subscription = {};
    if (auto* helper = RecentlyAudibleHelper::FromWebContents(contents)) {
      recently_audible_subscription =
          helper->RegisterRecentlyAudibleChangedCallback(base::BindRepeating(
              &PanelEntry::OnRecentlyAudibleChanged, base::Unretained(this)));
    }
  }

  void StopObservingAudio() {
    recently_audible_subscription = {};
    Observe(nullptr);
  }

  bool IsHidden() const { return owner_->active_panel_ != this; }

  bool IsFrozen() const { return is_frozen; }

  bool IsMuted() const { return contents && contents->IsAudioMuted(); }

  bool IsRecentlyAudible() const {
    if (!contents) {
      return false;
    }

    if (auto* helper = RecentlyAudibleHelper::FromWebContents(contents)) {
      return helper->WasRecentlyAudible();
    }

    return contents->IsCurrentlyAudible();
  }

  bool IsAudibleNowOrRecently() const {
    return IsRecentlyAudible() || (contents && contents->IsCurrentlyAudible());
  }

  bool CanFreezeNow() const {
    return contents && IsHidden() && !IsFrozen() && !IsAudibleNowOrRecently() &&
           contents->GetVisibility() != content::Visibility::VISIBLE;
  }

  bool CancelFreeze() {
    freeze_timer.Stop();
    if (!is_frozen) {
      return false;
    }
    is_frozen = false;
    if (contents && !contents->IsBeingDestroyed() &&
        contents->GetVisibility() != content::Visibility::VISIBLE) {
      contents->SetPageFrozen(false);
    }
    return true;
  }

  bool FreezeNow() {
    freeze_timer.Stop();
    if (!CanFreezeNow()) {
      return false;
    }
    contents->SetPageFrozen(true);
    is_frozen = true;
    return true;
  }

  void ScheduleFreeze() {
    freeze_timer.Stop();
    if (!contents || !IsHidden() || IsAudibleNowOrRecently() ||
        item.freeze_timeout_minutes <= 0) {
      if (CancelFreeze()) {
        owner_->NotifyPanelStateChanged();
      }
      return;
    }
    if (IsFrozen()) {
      return;
    }
    freeze_timer.Start(FROM_HERE, base::Minutes(item.freeze_timeout_minutes),
                       base::BindOnce(&PanelEntry::OnFreezeTimerFired,
                                      base::Unretained(this)));
  }

  void OnFreezeTimerFired() {
    if (FreezeNow()) {
      owner_->NotifyPanelStateChanged();
    }
  }

  void HandleAudioStateUpdate() {
    if (IsHidden()) {
      if (IsAudibleNowOrRecently()) {
        CancelFreeze();
      } else if (!IsFrozen() && !freeze_timer.IsRunning() &&
                 item.freeze_timeout_minutes > 0) {
        ScheduleFreeze();
      }
    }
    owner_->NotifyPanelStateChanged();
  }

  // content::WebContentsObserver:
  void OnVisibilityChanged(content::Visibility visibility) override {
    if (visibility == content::Visibility::VISIBLE && is_frozen) {
      is_frozen = false;
      freeze_timer.Stop();
      owner_->NotifyPanelStateChanged();
    }
  }

  void OnAudioStateChanged(bool audible) override {
    if (contents && RecentlyAudibleHelper::FromWebContents(contents)) {
      return;
    }
    HandleAudioStateUpdate();
  }

  void DidUpdateAudioMutingState(bool muted) override {
    owner_->NotifyPanelStateChanged();
  }

  void OnRecentlyAudibleChanged(bool was_recently_audible) {
    HandleAudioStateUpdate();
  }

  raw_ref<SidebarWebPanelController> owner_;
  SidebarItem item;
  raw_ptr<content::WebContents> contents = nullptr;
  // Schedules automatic freezing once this panel has stayed hidden and
  // non-audible for `item.freeze_timeout_minutes`.
  base::OneShotTimer freeze_timer;
  // True while this hidden panel has been explicitly frozen via
  // `WebContents::SetPageFrozen(true)` to pause background JS CPU usage
  // without discarding or reloading the page.
  bool is_frozen = false;
  base::CallbackListSubscription recently_audible_subscription;
};

SidebarWebPanelController::SidebarWebPanelController(
    BrowserView& browser_view,
    base::RepeatingClosure web_panel_state_changed)
    : browser_view_(browser_view),
      web_panel_state_changed_(std::move(web_panel_state_changed)) {
  CHECK(IsWebPanelFeatureEnabled());
  browser_view_->browser()->GetTabStripModel()->AddObserver(this);
}

SidebarWebPanelController::~SidebarWebPanelController() {
  outside_click_observer_.reset();
  // When the browser closes while panels are alive, TabStripModel clears all
  // tabs and OnTabWillBeRemoved() removes every PanelEntry first.
  CHECK(panels_.empty());
}

void SidebarWebPanelController::ToggleWebPanel(const SidebarItem& item,
                                               bool suppress_animations) {
  PanelEntry* existing = FindPanelByItem(item);

  // Pressing the item again mid-close reverses the animation in place: the tab
  // is still there, so there is nothing to recreate.
  if (state_ == State::kClosing && active_panel_ && active_panel_ == existing) {
    state_ = State::kOpen;
    GetMultiContentsView()->CancelWebPanelCloseAnimation();
    NotifyPanelStateChanged();
    return;
  }

  // Clicking the currently open item hides it while keeping it alive.
  if (state_ == State::kOpen && active_panel_ && active_panel_ == existing) {
    CloseWebPanel(suppress_animations);
    return;
  }

  const bool had_panel_on_screen = IsWebPanelOnScreen();
  bool previous_panel_was_active_tab = false;

  // Park any currently displayed (or closing) panel in the background without
  // destroying its WebContents. Detaching lets it become Visibility::HIDDEN so
  // Chromium throttles timers and frees GPU surfaces while preserving audio
  // and in-page state, then starts its auto-freeze countdown.
  if (active_panel_) {
    auto* tab_strip_model = browser_view_->browser()->GetTabStripModel();
    previous_panel_was_active_tab =
        tab_strip_model->GetActiveWebContents() == active_panel_->contents;
    if (state_ == State::kClosing) {
      GetMultiContentsView()->ResetWebPanelAnimation();
    }
    PanelEntry* parked_panel = active_panel_;
    last_active_panel_ = parked_panel;
    active_panel_ = nullptr;
    state_ = State::kClosed;
    parked_panel->ScheduleFreeze();
  }

  if (existing && !PanelMatchesItemContainer(*existing, item)) {
    DestroyPanelEntry(existing);
    existing = FindPanelByItem(item);
    if (existing) {
      existing = nullptr;
    }
  }

  const bool animate = !had_panel_on_screen && !suppress_animations;
  if (existing) {
    ShowExistingPanel(*existing, item, animate, previous_panel_was_active_tab);
    return;
  }

  OpenWebPanel(item, animate, /*show=*/true, previous_panel_was_active_tab);
}

bool SidebarWebPanelController::HasOpenPanel() const {
  return active_panel_ && active_panel_->item.IsValidItem() &&
         state_ == State::kOpen;
}

bool SidebarWebPanelController::HasPanelTab() const {
  return !panels_.empty();
}

bool SidebarWebPanelController::HasPanelForItem(const SidebarItem& item) const {
  return FindPanelByItem(item) != nullptr;
}

bool SidebarWebPanelController::IsPanelContents(
    const content::WebContents* contents) const {
  return contents && FindPanelByContents(contents) != nullptr;
}

bool SidebarWebPanelController::IsWebPanelOnScreen() const {
  return active_panel_ &&
         (state_ == State::kOpen || state_ == State::kClosing);
}

const SidebarItem& SidebarWebPanelController::panel_item() const {
  const PanelEntry* entry = CurrentPanelEntry();
  return entry ? entry->item : empty_item_;
}

const content::WebContents* SidebarWebPanelController::panel_contents() const {
  const PanelEntry* entry = CurrentPanelEntry();
  return entry ? entry->contents.get() : nullptr;
}

SidebarWebPanelController::PanelEntry*
SidebarWebPanelController::CurrentPanelEntry() {
  return active_panel_ ? active_panel_.get() : last_active_panel_.get();
}

const SidebarWebPanelController::PanelEntry*
SidebarWebPanelController::CurrentPanelEntry() const {
  return active_panel_ ? active_panel_.get() : last_active_panel_.get();
}

SidebarWebPanelController::PanelEntry*
SidebarWebPanelController::FindPanelByItem(const SidebarItem& item) {
  return const_cast<PanelEntry*>(
      std::as_const(*this).FindPanelByItem(item));
}

const SidebarWebPanelController::PanelEntry*
SidebarWebPanelController::FindPanelByItem(const SidebarItem& item) const {
  const auto it = std::ranges::find_if(panels_, [&item](const auto& entry) {
    return ItemsMatchPanelIdentity(entry->item, item);
  });
  return it != panels_.end() ? it->get() : nullptr;
}

SidebarWebPanelController::PanelEntry*
SidebarWebPanelController::FindPanelByContents(
    const content::WebContents* contents) {
  return const_cast<PanelEntry*>(
      std::as_const(*this).FindPanelByContents(contents));
}

const SidebarWebPanelController::PanelEntry*
SidebarWebPanelController::FindPanelByContents(
    const content::WebContents* contents) const {
  if (!contents) {
    return nullptr;
  }
  const auto it = std::ranges::find_if(panels_, [contents](const auto& entry) {
    return entry->contents == contents;
  });
  return it != panels_.end() ? it->get() : nullptr;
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
    const PanelEntry& entry,
    const SidebarItem& item) const {
#if BUILDFLAG(ENABLE_CONTAINERS)
  if (!base::FeatureList::IsEnabled(containers::features::kContainers) ||
      !entry.contents) {
    return true;
  }

  return containers::GetContainerIdForWebContents(entry.contents) ==
         item.container_id;
#else
  return true;
#endif
}

void SidebarWebPanelController::OpenWebPanel(const SidebarItem& item,
                                             bool animate,
                                             bool show,
                                             bool activate_in_tab_strip) {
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
  content::WebContents* inserted_contents =
      nav_params.navigated_or_inserted_contents.get();
  if (!inserted_contents) {
    return;
  }

  auto entry = std::make_unique<PanelEntry>(*this, item, inserted_contents);
  PanelEntry* entry_ptr = entry.get();
  panels_.push_back(std::move(entry));
  entry_ptr->StartObservingAudio();

  if (show) {
    active_panel_ = entry_ptr;
    last_active_panel_ = entry_ptr;
    state_ = State::kOpen;
    GetMultiContentsView()->SetWebPanelContents(entry_ptr->contents, animate);
  }
  PreparePanelContentsForDisplay(entry_ptr->contents);

  // Navigate() skips loading `url` when `contents_to_insert` is set, so start
  // the load here. It has to happen after Navigate() inserted the contents: a
  // chrome:// url creates its WebUI controller synchronously from this call,
  // and that controller expects a fully set up tab (TabFeatures, autofill
  // client, WebUI embedding context) which only the insertion provides.
  entry_ptr->contents->GetController().LoadURLWithParams(load_url_params);
  if (!show) {
    entry_ptr->contents->WasHidden();
    entry_ptr->ScheduleFreeze();
  } else if (activate_in_tab_strip) {
    ActivatePanelInTabStrip(entry_ptr->contents);
  }
  NotifyPanelStateChanged();
}

void SidebarWebPanelController::ShowExistingPanel(PanelEntry& entry,
                                                  const SidebarItem& item,
                                                  bool animate,
                                                  bool activate_in_tab_strip) {
  CHECK(entry.contents);

  const bool user_agent_changed =
      entry.item.use_mobile_user_agent != item.use_mobile_user_agent;
  entry.item = item;
  active_panel_ = &entry;
  last_active_panel_ = &entry;
  state_ = State::kOpen;

  entry.CancelFreeze();
  GetMultiContentsView()->SetWebPanelContents(entry.contents, animate);
  PreparePanelContentsForDisplay(entry.contents);

  if (activate_in_tab_strip) {
    ActivatePanelInTabStrip(entry.contents);
  }
  if (user_agent_changed) {
    ReapplyUserAgent(item);
  }
  NotifyPanelStateChanged();
}

void SidebarWebPanelController::PreparePanelContentsForDisplay(
    content::WebContents* contents) {
  CHECK(contents);

  // The panel is inserted as a background tab, so Chromium would otherwise
  // leave it hidden. Extensions, hover, and media all need a shown page.
  contents->WasShown();

  if (auto* lifecycle =
          resource_coordinator::TabLifecycleUnitExternal::FromWebContents(
              contents)) {
    lifecycle->SetAutoDiscardable(false);
  }

#if BUILDFLAG(ENABLE_EXTENSIONS_CORE)
  // Content scripts only run in tab contents. TabFeatures sets this on
  // insertion; keep it explicit so a later navigation still sees a tab.
  if (extensions::GetViewType(contents) ==
      extensions::mojom::ViewType::kInvalid) {
    extensions::SetViewType(contents,
                            extensions::mojom::ViewType::kTabContents);
  }
#endif
}

void SidebarWebPanelController::ReapplyUserAgent(const SidebarItem& item) {
  PanelEntry* entry = FindPanelByItem(item);
  if (!entry) {
    entry = CurrentPanelEntry();
  }
  if (!entry || !entry->contents) {
    return;
  }

  entry->item = item;

  content::NavigationController& controller = entry->contents->GetController();
  content::NavigationEntry* nav_entry = controller.GetLastCommittedEntry();
  if (!nav_entry) {
    return;
  }

  nav_entry->SetIsOverridingUserAgent(item.use_mobile_user_agent);
  entry->contents->SetUserAgentOverride(item.use_mobile_user_agent
                                            ? BuildMobileUserAgentOverride()
                                            : blink::UserAgentOverride(),
                                        /*override_in_new_tabs=*/false);
  controller.LoadOriginalRequestURL();
}

void SidebarWebPanelController::UpdateFreezeTimeout(const SidebarItem& item) {
  PanelEntry* entry = FindPanelByItem(item);
  if (!entry) {
    return;
  }

  entry->item.freeze_timeout_minutes = std::max(0, item.freeze_timeout_minutes);
  if (entry->IsHidden()) {
    entry->ScheduleFreeze();
  }
}

bool SidebarWebPanelController::IsWebPanelFrozen(
    const SidebarItem& item) const {
  const PanelEntry* entry = FindPanelByItem(item);
  return entry && entry->IsFrozen();
}

bool SidebarWebPanelController::CanFreezeWebPanel(
    const SidebarItem& item) const {
  const PanelEntry* entry = FindPanelByItem(item);
  return entry && entry->CanFreezeNow();
}

bool SidebarWebPanelController::HasFreezableInactivePanel() const {
  return std::ranges::any_of(
      panels_, [](const auto& entry) { return entry->CanFreezeNow(); });
}

void SidebarWebPanelController::FreezeWebPanelForItem(const SidebarItem& item) {
  PanelEntry* entry = FindPanelByItem(item);
  if (entry && entry->FreezeNow()) {
    NotifyPanelStateChanged();
  }
}

void SidebarWebPanelController::FreezeAllInactivePanels() {
  bool any_changed = false;
  for (const auto& entry : panels_) {
    if (entry->FreezeNow()) {
      any_changed = true;
    }
  }
  if (any_changed) {
    NotifyPanelStateChanged();
  }
}

void SidebarWebPanelController::ToggleWebPanelAudioMute() {
  PanelEntry* entry = CurrentPanelEntry();
  if (!entry || !entry->contents) {
    return;
  }

  SetTabAudioMuted(entry->contents, !entry->contents->IsAudioMuted(),
                   TabMutedReason::kAudioIndicator, std::string());
}

void SidebarWebPanelController::ToggleWebPanelAudioMute(
    const SidebarItem& item) {
  PanelEntry* entry = FindPanelByItem(item);
  if (!entry || !entry->contents) {
    return;
  }

  SetTabAudioMuted(entry->contents, !entry->contents->IsAudioMuted(),
                   TabMutedReason::kAudioIndicator, std::string());
}

bool SidebarWebPanelController::IsWebPanelMuted() const {
  const PanelEntry* entry = CurrentPanelEntry();
  return entry && entry->IsMuted();
}

bool SidebarWebPanelController::IsWebPanelMuted(
    const SidebarItem& item) const {
  const PanelEntry* entry = FindPanelByItem(item);
  return entry && entry->IsMuted();
}

bool SidebarWebPanelController::IsWebPanelRecentlyAudible() const {
  const PanelEntry* entry = CurrentPanelEntry();
  return entry && entry->IsRecentlyAudible();
}

bool SidebarWebPanelController::IsWebPanelRecentlyAudible(
    const SidebarItem& item) const {
  const PanelEntry* entry = FindPanelByItem(item);
  return entry && entry->IsRecentlyAudible();
}

void SidebarWebPanelController::NotifyPanelStateChanged() {
  UpdateOutsideClickMonitor();
  web_panel_state_changed_.Run();
}

void SidebarWebPanelController::UpdateOutsideClickMonitor() {
  if (HasOpenPanel()) {
    if (!outside_click_observer_) {
      outside_click_observer_ =
          std::make_unique<OutsideClickEventObserver>(*this);
    }
  } else {
    outside_click_observer_.reset();
  }
}

void SidebarWebPanelController::OnClickedMainContentsOutsideWebPanel() {
  if (!HasOpenPanel()) {
    return;
  }
  // Post closing to the next turn so the triggering pointer press finishes
  // dispatching to the main content cleanly (and the EventMonitor is not torn
  // down from inside its own OnEvent() callstack).
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE,
      base::BindOnce(&SidebarWebPanelController::CloseWebPanel,
                     weak_factory_.GetWeakPtr(), /*suppress_animations=*/false));
}

void SidebarWebPanelController::CloseWebPanel(bool suppress_animations) {
  if (suppress_animations) {
    if (!active_panel_ ||
        (state_ != State::kOpen && state_ != State::kClosing)) {
      return;
    }

    state_ = State::kClosing;
    UpdateOutsideClickMonitor();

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
  UpdateOutsideClickMonitor();
  if (GetMultiContentsView()->StartWebPanelCloseAnimation(
          base::BindOnce(&SidebarWebPanelController::FinishHide,
                         weak_factory_.GetWeakPtr()))) {
    // The panel is on its way out, so stop presenting it as active while it
    // animates.
    NotifyPanelStateChanged();
    return;
  }

  FinishHide();
}

void SidebarWebPanelController::DestroyPanelEntry(PanelEntry* entry) {
  if (!entry || !entry->contents) {
    return;
  }

  content::WebContents* contents = entry->contents;
  if (active_panel_ == entry) {
    state_ = State::kClosing;
    GetMultiContentsView()->ResetWebPanelAnimation();
    GetMultiContentsView()->SetWebPanelContents(nullptr);
    ActivateMainContentsIfPanelWasActive(contents);
  }
  entry->CancelFreeze();
  chrome::CloseWebContents(browser_view_->browser(), contents, false);
}

void SidebarWebPanelController::DestroyWebPanel() {
  if (panels_.empty()) {
    return;
  }

  std::vector<content::WebContents*> to_close;
  to_close.reserve(panels_.size());
  for (const auto& entry : panels_) {
    entry->CancelFreeze();
    to_close.push_back(entry->contents);
  }

  if (active_panel_) {
    content::WebContents* active_contents = active_panel_->contents;
    state_ = State::kClosing;
    GetMultiContentsView()->ResetWebPanelAnimation();
    GetMultiContentsView()->SetWebPanelContents(nullptr);
    ActivateMainContentsIfPanelWasActive(active_contents);
  }

  for (content::WebContents* contents : to_close) {
    if (FindPanelByContents(contents)) {
      chrome::CloseWebContents(browser_view_->browser(), contents, false);
    }
  }
}

void SidebarWebPanelController::DestroyWebPanelForItem(
    const SidebarItem& item) {
  DestroyPanelEntry(FindPanelByItem(item));
}

void SidebarWebPanelController::DestroyOrphanedPanels(
    const std::vector<SidebarItem>& valid_items) {
  std::vector<content::WebContents*> orphaned;
  for (const auto& entry : panels_) {
    const bool still_exists =
        std::ranges::any_of(valid_items, [&entry](const SidebarItem& item) {
          return item.is_web_panel_type() &&
                 ItemsMatchPanelIdentity(entry->item, item);
        });
    if (!still_exists) {
      orphaned.push_back(entry->contents);
    }
  }

  for (content::WebContents* contents : orphaned) {
    DestroyPanelEntry(FindPanelByContents(contents));
  }
}

void SidebarWebPanelController::ActivatePanelInTabStrip(
    content::WebContents* contents) {
  auto* tab_strip_model = browser_view_->browser()->GetTabStripModel();
  const int index = tab_strip_model->GetIndexOfWebContents(contents);
  if (index != TabStripModel::kNoTab &&
      tab_strip_model->active_index() != index) {
    tab_strip_model->ActivateTabAt(index);
  }
}

void SidebarWebPanelController::ActivateMainContentsIfPanelWasActive(
    content::WebContents* hiding_contents) {
  auto* tab_strip_model = browser_view_->browser()->GetTabStripModel();
  if (tab_strip_model->GetActiveWebContents() != hiding_contents) {
    return;
  }

  content::WebContents* main_contents =
      GetMultiContentsView()->GetMainContentsView()->web_contents();
  if (!main_contents) {
    return;
  }

  const int main_index = tab_strip_model->GetIndexOfWebContents(main_contents);
  if (main_index != TabStripModel::kNoTab &&
      tab_strip_model->active_index() != main_index) {
    tab_strip_model->ActivateTabAt(main_index);
  }
}

void SidebarWebPanelController::FinishHide() {
  // The tab may already be gone - closed from the tab strip, or taken by
  // shutdown, while the animation was still running.
  if (state_ != State::kClosing || !active_panel_) {
    return;
  }

  PanelEntry* hiding_entry = active_panel_;
  content::WebContents* hiding_contents = hiding_entry->contents;
  last_active_panel_ = hiding_entry;
  active_panel_ = nullptr;
  state_ = State::kClosed;

  GetMultiContentsView()->SetWebPanelContents(nullptr);
  hiding_entry->ScheduleFreeze();
  ActivateMainContentsIfPanelWasActive(hiding_contents);
  NotifyPanelStateChanged();
}

void SidebarWebPanelController::CloseWebPanelForShutdown() {
  outside_click_observer_.reset();
  // Deliberately remove every panel tab in `panels_`, not just the visible
  // panel: hidden panels still live in the strip, and leaving them there would
  // both restore them next launch and trip the destructor's CHECK.
  auto* tab_strip_model = browser_view_->browser()->GetTabStripModel();
  while (!panels_.empty()) {
    PanelEntry* entry = panels_.back().get();
    entry->CancelFreeze();

    // chrome::CloseWebContents() hands the tab to the renderer whenever any
    // frame of the panel page has a beforeunload, unload, pagehide or
    // visibilitychange handler - most of the web - because
    // TabStripModel::CloseWebContentses() then skips the detach and waits for
    // the reply. The tab would still be in the strip while the caller snapshots
    // the session on its next statement. Detaching skips those handlers and
    // removes the tab synchronously, which is safe here because the shutdown
    // paths have already run beforeunload for every tab and the close can no
    // longer be cancelled.
    const int index = tab_strip_model->GetIndexOfWebContents(entry->contents);
    CHECK_NE(index, TabStripModel::kNoTab);
    tab_strip_model->DetachAndDeleteWebContentsAt(index);
  }
}

void SidebarWebPanelController::RemovePanelEntry(PanelEntry* entry) {
  const bool was_active = (active_panel_ == entry);
  if (was_active) {
    active_panel_ = nullptr;
    state_ = State::kClosed;
    GetMultiContentsView()->SetWebPanelContents(nullptr);
  }
  if (last_active_panel_ == entry) {
    last_active_panel_ = nullptr;
  }

  const auto it = std::ranges::find_if(
      panels_, [entry](const auto& item) { return item.get() == entry; });
  CHECK(it != panels_.end());
  panels_.erase(it);

  if (!last_active_panel_ && !panels_.empty()) {
    last_active_panel_ = panels_.back().get();
  }

  NotifyPanelStateChanged();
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
  if (panels_.empty()) {
    return;
  }

  tabs::TabInterface* tab = tab_handle.Get();
  CHECK(tab);
  if (PanelEntry* panel_entry = FindPanelByContents(tab->GetContents())) {
    RemovePanelEntry(panel_entry);
    return;
  }

  // If no panel tab is active, OnActiveTabChanged() already refreshes the main
  // pane when needed. OnActiveTabChanged() won't be called while a panel tab is
  // active, which would leave the main pane blank, so replace main_view's web
  // contents manually here.
  auto* tab_strip_model = browser_view_->browser()->GetTabStripModel();
  content::WebContents* active_contents =
      tab_strip_model->GetActiveWebContents();
  if (!IsPanelContents(active_contents)) {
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
          ->DetermineNewSelectedIndexExcluding(tab, active_contents);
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
