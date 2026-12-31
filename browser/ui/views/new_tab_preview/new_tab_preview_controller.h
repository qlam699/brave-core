/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_VIEWS_NEW_TAB_PREVIEW_NEW_TAB_PREVIEW_CONTROLLER_H_
#define BRAVE_BROWSER_UI_VIEWS_NEW_TAB_PREVIEW_NEW_TAB_PREVIEW_CONTROLLER_H_

#include <memory>

#include "base/callback_list.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "base/timer/timer.h"
#include "content/public/browser/web_contents_observer.h"
#include "ui/views/view.h"
#include "ui/views/view_observer.h"
#include "ui/views/widget/widget.h"
#include "ui/views/widget/widget_observer.h"

class BrowserWindowInterface;

// Canvas layout only: when a link in the open card is opened in a background
// tab (Ctrl+click, middle click), shows that tab live and small in the bottom right corner of
// the contents area. Clicking it switches to the tab. It goes away on its own.
class NewTabPreviewController : public content::WebContentsObserver,
                                public views::ViewObserver,
                                public views::WidgetObserver {
 public:
  // `contents_area` is the view the preview stays in the corner of.
  NewTabPreviewController(BrowserWindowInterface& browser,
                          views::View& contents_area);
  NewTabPreviewController(const NewTabPreviewController&) = delete;
  NewTabPreviewController& operator=(const NewTabPreviewController&) = delete;
  ~NewTabPreviewController() override;

  // content::WebContentsObserver, of the active tab:
  void DidOpenRequestedURL(content::WebContents* new_contents,
                           content::RenderFrameHost* source_render_frame_host,
                           const GURL& url,
                           const content::Referrer& referrer,
                           WindowOpenDisposition disposition,
                           ui::PageTransition transition,
                           bool started_from_context_menu,
                           bool renderer_initiated) override;

  // views::ViewObserver:
  void OnViewBoundsChanged(views::View* observed_view) override;
  void OnViewIsDeleting(views::View* observed_view) override;

  // views::WidgetObserver:
  void OnWidgetBoundsChanged(views::Widget* widget,
                             const gfx::Rect& new_bounds) override;
  void OnWidgetDestroying(views::Widget* widget) override;

 private:
  class Preview;

  void OnActiveTabChanged(BrowserWindowInterface* browser);
  void OnLayoutChanged();
  // The window shows the canvas with a card open.
  bool IsCanvasCardOpen() const;
  // Shows the tab opened last, once no other was opened for a moment.
  void ShowPending();
  void SwitchToPreviewedTab();
  void Close();

  const raw_ref<BrowserWindowInterface> browser_;
  base::OneShotTimer debounce_timer_;
  base::WeakPtr<content::WebContents> pending_contents_;
  std::unique_ptr<Preview> preview_;
  base::CallbackListSubscription active_tab_subscription_;
  base::CallbackListSubscription layout_subscription_;
  base::ScopedObservation<views::View, views::ViewObserver>
      contents_area_observation_{this};
  base::ScopedObservation<views::Widget, views::WidgetObserver>
      widget_observation_{this};
  base::WeakPtrFactory<NewTabPreviewController> weak_factory_{this};
};

#endif  // BRAVE_BROWSER_UI_VIEWS_NEW_TAB_PREVIEW_NEW_TAB_PREVIEW_CONTROLLER_H_
