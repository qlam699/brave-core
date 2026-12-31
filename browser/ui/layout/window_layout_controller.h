/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_LAYOUT_WINDOW_LAYOUT_CONTROLLER_H_
#define BRAVE_BROWSER_UI_LAYOUT_WINDOW_LAYOUT_CONTROLLER_H_

#include <string>

#include "base/callback_list.h"
#include "base/functional/callback.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "brave/browser/ui/layout/canvas_model.h"
#include "brave/browser/ui/layout/layout_mode.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "content/public/browser/web_contents_observer.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

class BrowserWindowInterface;
class SkBitmap;

namespace base {
class ScopedClosureRunner;
}  // namespace base

namespace ninja_layout {

// Owns the layout of one normal browser window. A new window takes the layout
// last chosen in its profile; a restored window takes the one in the session.
class WindowLayoutController : public TabStripModelObserver,
                               public content::WebContentsObserver {
 public:
  // How the page of the open card is shown. Both have the header over it.
  enum class CardView { kNone, kPreview, kFull };

  DECLARE_USER_DATA(WindowLayoutController);

  explicit WindowLayoutController(BrowserWindowInterface& browser);
  WindowLayoutController(const WindowLayoutController&) = delete;
  WindowLayoutController& operator=(const WindowLayoutController&) = delete;
  ~WindowLayoutController() override;

  // Null for windows that have no layouts.
  static WindowLayoutController* From(BrowserWindowInterface* browser);

  LayoutMode mode() const { return mode_; }

  // The user's choice: also becomes the layout for new windows.
  void SetMode(LayoutMode mode);
  // Session restore: affects this window only.
  void RestoreMode(LayoutMode mode);
  void RestoreViewport(const CanvasViewport& viewport);

  // Called when the mode changes, and when a card is opened or closed.
  base::CallbackListSubscription AddModeChangedCallback(
      base::RepeatingClosure callback);

  CardView card_view() const { return card_view_; }
  // Opens the preview of a card. The page is the tab itself, not a copy.
  void OpenCard(int index);
  // Switches the open card between the panel and the whole window.
  void ToggleCardExpanded();
  // Returns false if no card was open.
  bool CloseCard();

  const CanvasViewport& viewport() const { return viewport_; }
  // Also saves it; call when a pan or zoom gesture ends.
  void SetViewport(const CanvasViewport& viewport);
  // Writes a tab's card to the session.
  void SaveCard(content::WebContents* contents);
  // Called when saved cards arrive after the canvas may have been built.
  base::CallbackListSubscription AddCardsRestoredCallback(
      base::RepeatingClosure callback);
  void NotifyCardsRestored();
  // Keeps an image of the page as it looks now. The page must be on screen.
  void CaptureSnapshot(content::WebContents* contents);
  // Reads the stored image of a tab that has none in memory.
  void LoadSnapshot(content::WebContents* contents,
                    base::OnceClosure on_loaded);

  // TabStripModelObserver:
  void OnTabStripModelChanged(
      TabStripModel* tab_strip_model,
      const TabStripModelChange& change,
      const TabStripSelectionChange& selection) override;

  // content::WebContentsObserver, of the active tab:
  void DidStartNavigation(
      content::NavigationHandle* navigation_handle) override;

 private:
  void ApplyMode(LayoutMode mode);
  void SaveToSession();
  void OnSnapshotCaptured(base::WeakPtr<content::WebContents> contents,
                          base::ScopedClosureRunner capture_handle,
                          const SkBitmap& bitmap);

  const raw_ref<BrowserWindowInterface> browser_;
  LayoutMode mode_ = LayoutMode::kTabs;
  CardView card_view_ = CardView::kNone;
  CanvasViewport viewport_;
  base::RepeatingClosureList mode_changed_callbacks_;
  base::RepeatingClosureList cards_restored_callbacks_;
  ui::ScopedUnownedUserData<WindowLayoutController> scoped_unowned_user_data_;
  base::WeakPtrFactory<WindowLayoutController> weak_factory_{this};
};

}  // namespace ninja_layout

#endif  // BRAVE_BROWSER_UI_LAYOUT_WINDOW_LAYOUT_CONTROLLER_H_
