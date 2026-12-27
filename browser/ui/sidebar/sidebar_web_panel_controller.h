/* Copyright (c) 2025 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_SIDEBAR_SIDEBAR_WEB_PANEL_CONTROLLER_H_
#define BRAVE_BROWSER_UI_SIDEBAR_SIDEBAR_WEB_PANEL_CONTROLLER_H_

#include <memory>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "brave/components/sidebar/browser/sidebar_item.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"

class BrowserView;
class BraveMultiContentsView;

namespace content {
class WebContents;
}  // namespace content

namespace sidebar {

class SidebarWebPanelController : public TabStripModelObserver {
 public:
  // |web_panel_state_changed| runs whenever the open panel or any live panel's
  // state (such as audio or lifecycle) changes.
  SidebarWebPanelController(BrowserView& browser,
                            base::RepeatingClosure web_panel_state_changed);
  ~SidebarWebPanelController() override;

  SidebarWebPanelController(const SidebarWebPanelController&) = delete;
  SidebarWebPanelController& operator=(const SidebarWebPanelController&) =
      delete;

  // |suppress_animations| is for the case where the web panel is taking the
  // side panel's place: the two share the same space, so they have to swap in
  // a single frame rather than one animating over the other.
  // Each sidebar item keeps its own live WebContents; switching to another item
  // hides the previous item (keeping it alive) and shows or creates the new
  // item's WebContents.
  void ToggleWebPanel(const SidebarItem& item, bool suppress_animations);

  // Reloads `item`'s existing WebContents in place under `item`'s user-agent
  // choice, preserving whatever page the panel is currently showing (which may
  // not be `item.url` anymore, if the user navigated within the panel).
  void ReapplyUserAgent(const SidebarItem& item);

  // Applies an updated auto-freeze timeout to `item`'s live panel (canceling
  // or rescheduling its inactivity freeze timer).
  void UpdateFreezeTimeout(const SidebarItem& item);

  // True when `item`'s live panel is currently frozen in the background.
  bool IsWebPanelFrozen(const SidebarItem& item) const;

  // True when `item` has a hidden, non-audible live panel that is not yet
  // frozen.
  bool CanFreezeWebPanel(const SidebarItem& item) const;

  // True when at least one hidden live panel can be frozen right now.
  bool HasFreezableInactivePanel() const;

  // Immediately freezes `item`'s hidden, non-audible live panel.
  void FreezeWebPanelForItem(const SidebarItem& item);

  // Immediately freezes every hidden, non-audible live panel.
  void FreezeAllInactivePanels();

  // Toggles whether the active/current panel's WebContents is playing audio
  // muted, or targets a specific sidebar item's live panel.
  void ToggleWebPanelAudioMute();
  void ToggleWebPanelAudioMute(const SidebarItem& item);

  // True while the active/current panel's (or `item`'s) WebContents is muted.
  bool IsWebPanelMuted() const;
  bool IsWebPanelMuted(const SidebarItem& item) const;

  // True while the active/current panel (or `item`'s live panel) is playing
  // audio, or was audible recently. Stays true while hidden in the background.
  bool IsWebPanelRecentlyAudible() const;
  bool IsWebPanelRecentlyAudible(const SidebarItem& item) const;

  // True only while a panel is open and not animating closed. Callers asking
  // "is a panel on offer to the user" want this.
  bool HasOpenPanel() const;

  // True while at least one panel tab is alive in the strip, including while
  // hidden in the background and during a close animation.
  bool HasPanelTab() const;

  // True when `item` currently has a live panel WebContents in this window
  // (either visible on screen or kept alive in the background).
  bool HasPanelForItem(const SidebarItem& item) const;

  // True when `contents` belongs to any live panel managed by this controller.
  bool IsPanelContents(const content::WebContents* contents) const;

  // True while a panel occupies the side-panel space: open, or still animating
  // closed. Hidden-but-alive panels do not occupy that space.
  bool IsWebPanelOnScreen() const;

  // Animates the currently visible panel closed and hides it, keeping all live
  // panel pages and their tabs alive so media and in-page state survive.
  // |suppress_animations| skips the animation, for the case where the side
  // panel is taking this panel's place - see ToggleWebPanel() for the other
  // direction of the same swap.
  void CloseWebPanel(bool suppress_animations = false);

  // Destroys all live panel tabs in this window.
  void DestroyWebPanel();

  // Destroys only `item`'s live panel tab, leaving all other live panels
  // untouched.
  void DestroyWebPanelForItem(const SidebarItem& item);

  // Destroys any live panel whose (url, container_id) is no longer present in
  // `valid_items` (for example after an item's URL was edited).
  void DestroyOrphanedPanels(const std::vector<SidebarItem>& valid_items);

  // Skips unload handlers, so all panel tabs are gone by the time this returns.
  void CloseWebPanelForShutdown();

  const SidebarItem& panel_item() const;
  const content::WebContents* panel_contents() const;

 private:
  class OutsideClickEventObserver;
  struct PanelEntry;

  enum class State { kClosed, kOpen, kClosing };

  BraveMultiContentsView* GetMultiContentsView();
  const BraveMultiContentsView* GetMultiContentsView() const;

  PanelEntry* CurrentPanelEntry();
  const PanelEntry* CurrentPanelEntry() const;
  PanelEntry* FindPanelByItem(const SidebarItem& item);
  const PanelEntry* FindPanelByItem(const SidebarItem& item) const;
  PanelEntry* FindPanelByContents(const content::WebContents* contents);
  const PanelEntry* FindPanelByContents(
      const content::WebContents* contents) const;

  void OpenWebPanel(const SidebarItem& item,
                    bool animate,
                    bool show = true,
                    bool activate_in_tab_strip = false);
  void ShowExistingPanel(PanelEntry& entry,
                         const SidebarItem& item,
                         bool animate,
                         bool activate_in_tab_strip);
  void PreparePanelContentsForDisplay(content::WebContents* contents);
  bool PanelMatchesItemContainer(const PanelEntry& entry,
                                 const SidebarItem& item) const;
  std::unique_ptr<content::WebContents> CreatePanelWebContents(
      const SidebarItem& item);

  void DestroyPanelEntry(PanelEntry* entry);
  void ActivatePanelInTabStrip(content::WebContents* contents);
  void ActivateMainContentsIfPanelWasActive(
      content::WebContents* hiding_contents);

  // Hides the active panel once the close animation has finished, keeping the
  // tab alive in the background.
  void FinishHide();

  void RemovePanelEntry(PanelEntry* entry);
  void NotifyPanelStateChanged();
  void UpdateOutsideClickMonitor();
  void OnClickedMainContentsOutsideWebPanel();

  // TabStripModelObserver:
  void OnTabWillBeRemoved(tabs::TabHandle tab) override;

  raw_ref<BrowserView> browser_view_;
  base::RepeatingClosure web_panel_state_changed_;
  std::vector<std::unique_ptr<PanelEntry>> panels_;
  raw_ptr<PanelEntry> active_panel_ = nullptr;
  raw_ptr<PanelEntry> last_active_panel_ = nullptr;
  sidebar::SidebarItem empty_item_;
  State state_ = State::kClosed;
  std::unique_ptr<OutsideClickEventObserver> outside_click_observer_;
  base::WeakPtrFactory<SidebarWebPanelController> weak_factory_{this};
};

}  // namespace sidebar

#endif  // BRAVE_BROWSER_UI_SIDEBAR_SIDEBAR_WEB_PANEL_CONTROLLER_H_
