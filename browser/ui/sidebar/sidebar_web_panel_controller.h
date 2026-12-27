/* Copyright (c) 2025 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_SIDEBAR_SIDEBAR_WEB_PANEL_CONTROLLER_H_
#define BRAVE_BROWSER_UI_SIDEBAR_SIDEBAR_WEB_PANEL_CONTROLLER_H_

#include <memory>

#include "base/callback_list.h"
#include "base/functional/callback.h"
#include "base/functional/callback_helpers.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "brave/components/sidebar/browser/sidebar_item.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "content/public/browser/web_contents_observer.h"

class BrowserView;
class BraveMultiContentsView;

namespace content {
class WebContents;
}  // namespace content

namespace sidebar {

class SidebarWebPanelController : public TabStripModelObserver,
                                  public content::WebContentsObserver {
 public:
  // |web_panel_state_changed| runs whenever the open panel changes.
  SidebarWebPanelController(BrowserView& browser,
                            base::RepeatingClosure web_panel_state_changed);
  ~SidebarWebPanelController() override;

  SidebarWebPanelController(const SidebarWebPanelController&) = delete;
  SidebarWebPanelController& operator=(const SidebarWebPanelController&) =
      delete;

  // |suppress_animations| is for the case where the web panel is taking the
  // side panel's place: the two share the same space, so they have to swap in
  // a single frame rather than one animating over the other.
  void ToggleWebPanel(const SidebarItem& item, bool suppress_animations);

  // Reloads the open panel's existing WebContents in place under `item`'s
  // user-agent choice, preserving whatever page the panel is currently
  // showing (which may not be `item.url` anymore, if the user navigated
  // within the panel).
  void ReapplyUserAgent(const SidebarItem& item);

  // Toggles whether the open panel's WebContents is playing audio muted.
  void ToggleWebPanelAudioMute();

  // True while the open panel's WebContents is muted.
  bool IsWebPanelMuted() const;

  // True while the live panel page is playing audio, or was audible recently.
  // Stays true while the panel UI is hidden, because the page is kept alive.
  bool IsWebPanelRecentlyAudible() const;

  // True only while a panel is open and not animating closed. Callers asking
  // "is a panel on offer to the user" want this.
  bool HasOpenPanel() const;

  // True while the panel's tab is still in the strip, including while the
  // panel UI is hidden and during a close animation. The page stays alive
  // across hide/show; only destroy, shutdown, and replacing the panel URL
  // remove this tab.
  bool HasPanelTab() const;

  // True while the panel occupies the side-panel space: open, or still
  // animating closed. A hidden-but-alive panel does not occupy that space.
  bool IsWebPanelOnScreen() const;

  // Animates the panel closed and hides it, keeping the page and its tab
  // alive so media and in-page state survive. |suppress_animations| skips the
  // animation, for the case where the side panel is taking this panel's
  // place - see ToggleWebPanel() for the other direction of the same swap.
  // That case takes the panel off screen before returning, then finishes the
  // hide from a posted task, because the side panel can open from inside a
  // TabStripModel notification.
  void CloseWebPanel(bool suppress_animations = false);

  // Destroys the panel tab. Used when the panel URL is replaced, the item is
  // no longer a web-panel item, or the window needs a real cleanup.
  void DestroyWebPanel();

  // Skips unload handlers, so the tab is gone by the time this returns.
  void CloseWebPanelForShutdown();

  const SidebarItem& panel_item() const { return panel_item_; }
  const content::WebContents* panel_contents() const {
    return panel_contents_.get();
  }

 private:
  enum class State { kClosed, kOpen, kClosing, kHidden };

  BraveMultiContentsView* GetMultiContentsView();
  const BraveMultiContentsView* GetMultiContentsView() const;

  void OpenWebPanel(const SidebarItem& item, bool animate, bool show = true);
  void ShowHiddenPanel(const SidebarItem& item, bool animate);
  void PreparePanelContentsForDisplay();
  void KeepHiddenPanelAlive();
  void ReleaseHiddenPanelKeepAlive();
  bool PanelMatchesItemContainer(const SidebarItem& item) const;
  std::unique_ptr<content::WebContents> CreatePanelWebContents(
      const SidebarItem& item);

  // Destroys the panel's tab right now, skipping the animation. Used when the
  // panel is being replaced, where the strip width does not change.
  void CloseWebPanelImmediately();

  // Hides the panel once the close animation has finished, keeping the tab.
  void FinishHide();

  void ClearPanelState();

  void StartObservingPanelAudio();
  void StopObservingPanelAudio();
  void NotifyPanelAudioStateChanged();
  void OnPanelRecentlyAudibleChanged(bool was_recently_audible);

  // TabStripModelObserver:
  void OnTabWillBeRemoved(tabs::TabHandle tab) override;

  // content::WebContentsObserver:
  void OnAudioStateChanged(bool audible) override;
  void DidUpdateAudioMutingState(bool muted) override;

  raw_ref<BrowserView> browser_view_;
  base::RepeatingClosure web_panel_state_changed_;
  raw_ptr<content::WebContents> panel_contents_ = nullptr;
  sidebar::SidebarItem panel_item_;
  State state_ = State::kClosed;
  // Held while the panel UI is hidden so the page stays visible to the
  // renderer: media keeps playing and timers are not background-throttled.
  base::ScopedClosureRunner keep_page_visible_;
  base::CallbackListSubscription recently_audible_subscription_;
  base::WeakPtrFactory<SidebarWebPanelController> weak_factory_{this};
};

}  // namespace sidebar

#endif  // BRAVE_BROWSER_UI_SIDEBAR_SIDEBAR_WEB_PANEL_CONTROLLER_H_
