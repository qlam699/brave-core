/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_PEEK_PEEK_CONTROLLER_IMPL_H_
#define BRAVE_BROWSER_UI_PEEK_PEEK_CONTROLLER_IMPL_H_

#include <memory>
#include <vector>

#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "brave/browser/ui/peek/public/peek_controller.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "content/public/browser/global_routing_id.h"
#include "ui/views/view_observer.h"
#include "ui/views/widget/widget_observer.h"
#include "url/gurl.h"

class BrowserView;
class PeekDropZoneView;
class PeekLinkGestureDetector;
class PeekView;

namespace gfx {
class Rect;
}  // namespace gfx

namespace views {
class Widget;
}  // namespace views

// Hosts each Peek in a frameless child widget placed over the browser's
// contents area. A separate widget is needed because views can't paint above
// the native web contents view on every platform.
//
// Each tab can have one Peek. Only the active tab's is shown; the others are
// hidden, with their pages kept, until their tab is active again.
class PeekControllerImpl : public PeekController,
                           public TabStripModelObserver,
                           public views::ViewObserver,
                           public views::WidgetObserver {
 public:
  PeekControllerImpl(BrowserWindowInterface& browser,
                     BrowserView& browser_view);
  PeekControllerImpl(const PeekControllerImpl&) = delete;
  PeekControllerImpl& operator=(const PeekControllerImpl&) = delete;
  ~PeekControllerImpl() override;

  // The active tab's Peek view and widget.
  PeekView* peek_view_for_testing();
  views::Widget* widget_for_testing();
  // The contents of `tab`'s Peek, shown or hidden.
  content::WebContents* GetWebContentsForTesting(tabs::TabInterface& tab);
  // The link under the pointer in the tab showing `contents`.
  GURL GetTargetURLForTesting(content::WebContents* contents) const;
  // The drop zone of the link being dragged, or nullptr.
  views::Widget* drop_zone_for_testing();

  // PeekController:
  bool CanOpenFrom(content::WebContents* source) override;
  bool Open(content::WebContents& source,
            const content::OpenURLParams& params) override;
  void SetTargetURL(content::WebContents* source, const GURL& url) override;
  void OnLinkDragStarted(content::RenderFrameHost& source_frame,
                         const GURL& url) override;
  void OnLinkDragEnded() override;
  void Close() override;
  bool IsShowing() const override;
  content::WebContents* GetWebContents() override;

  // TabStripModelObserver:
  void OnTabStripModelChanged(
      TabStripModel* tab_strip_model,
      const TabStripModelChange& change,
      const TabStripSelectionChange& selection) override;

  // views::ViewObserver:
  void OnViewBoundsChanged(views::View* observed_view) override;
  void OnViewIsDeleting(views::View* observed_view) override;

  // views::WidgetObserver:
  void OnWidgetBoundsChanged(views::Widget* widget,
                             const gfx::Rect& new_bounds) override;

 private:
  class Peek;

  // Keeps one long press detector per tab of the window.
  void UpdateDetectors();
  PeekLinkGestureDetector* FindDetector(content::WebContents* contents) const;

  void ShowDropZone();
  // Opens the dragged link, once the drop is done with the drop zone.
  void OnLinkDropped();
  void OpenDroppedLink(content::GlobalRenderFrameHostId source_frame_id,
                       const GURL& url);

  Peek* GetActivePeek() const;
  Peek* FindPeek(const tabs::TabInterface& source_tab) const;
  Peek* FindPeek(const content::WebContents& peek_contents) const;

  // Shows the active tab's Peek, if it has one, and hides the others.
  void UpdateVisibility();

  // Moves `peek`'s page, without reloading it, into a new active tab next to
  // its source tab, and optionally splits the two.
  void MoveToTab(Peek& peek, bool split_with_source);

  // Destroys `peek` and its page.
  void ClosePeek(Peek& peek);

  gfx::Rect GetTargetBoundsInScreen() const;

  const raw_ref<BrowserWindowInterface> browser_;
  const raw_ref<BrowserView> browser_view_;

  std::vector<std::unique_ptr<Peek>> peeks_;
  std::vector<std::unique_ptr<PeekLinkGestureDetector>> detectors_;

  base::ScopedObservation<views::View, views::ViewObserver>
      contents_area_observation_{this};
  base::ScopedObservation<views::Widget, views::WidgetObserver>
      browser_widget_observation_{this};

  // The link being dragged and the frame it is in.
  content::GlobalRenderFrameHostId dragged_link_frame_;
  GURL dragged_link_;
  std::unique_ptr<views::Widget> drop_zone_widget_;
  raw_ptr<PeekDropZoneView> drop_zone_view_ = nullptr;

  base::WeakPtrFactory<PeekControllerImpl> weak_factory_{this};
};

#endif  // BRAVE_BROWSER_UI_PEEK_PEEK_CONTROLLER_IMPL_H_
