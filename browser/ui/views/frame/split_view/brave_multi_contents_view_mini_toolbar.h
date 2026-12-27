/* Copyright (c) 2025 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_VIEWS_FRAME_SPLIT_VIEW_BRAVE_MULTI_CONTENTS_VIEW_MINI_TOOLBAR_H_
#define BRAVE_BROWSER_UI_VIEWS_FRAME_SPLIT_VIEW_BRAVE_MULTI_CONTENTS_VIEW_MINI_TOOLBAR_H_

#include "base/callback_list.h"
#include "base/memory/raw_ptr.h"
#include "chrome/browser/ui/views/frame/multi_contents_view_mini_toolbar.h"
#include "content/public/browser/web_contents_observer.h"
#include "ui/base/metadata/metadata_header_macros.h"

namespace ui {
class Event;
}  // namespace ui

class BraveMultiContentsViewMiniToolbar : public MultiContentsViewMiniToolbar,
                                          public content::WebContentsObserver {
  METADATA_HEADER(BraveMultiContentsViewMiniToolbar,
                  MultiContentsViewMiniToolbar)
 public:
  // Describes the contents area that hosts this toolbar.
  enum class Style {
    // One side of a split. Meets the split border and offers the split menu.
    kSplit,
    // The web panel. Meets a split-style border, but has no split menu.
    kWebPanel,
    // A contents area that stands alone, surrounded by the thinner contents
    // outline.
    kStandalone,
  };

  BraveMultiContentsViewMiniToolbar(BrowserView* browser_view,
                                    ContentsWebView* web_view);
  ~BraveMultiContentsViewMiniToolbar() override;

  static BraveMultiContentsViewMiniToolbar* From(
      MultiContentsViewMiniToolbar* toolbar);

  // Keeps the favicon and domain visible while this toolbar's contents area is
  // active. By default they are shown only while it is inactive. Takes effect
  // on the next `UpdateState()` call.
  void SetAlwaysShowDomain(bool always_show_domain);

  // Sets how this toolbar is decorated and which controls it offers. Defaults
  // to `Style::kSplit`. Takes effect on the next `UpdateState()` call.
  void SetStyle(Style style);

  views::ImageButton* back_button_for_testing() { return back_button_; }
  views::ImageButton* forward_button_for_testing() { return forward_button_; }
  views::ImageButton* reload_button_for_testing() { return reload_button_; }
  views::ImageButton* open_in_tab_button_for_testing() {
    return open_in_tab_button_;
  }

  // MultiContentsViewMiniToolbar:
  void UpdateContents() override;
  void UpdateState(bool is_active, bool is_highlighted) override;

 private:
  // content::WebContentsObserver:
  void DidStartLoading() override;
  void DidStopLoading() override;
  void NavigationEntryCommitted(
      const content::LoadCommittedDetails& load_details) override;
  void NavigationListPruned(
      const content::PrunedDetails& pruned_details) override;
  void NavigationEntriesDeleted() override;
  void WebContentsDestroyed() override;

  bool UsesSplitBorder() const;
  void OnWebContentsAttached(views::WebView* web_view);
  void OnWebContentsDetached(views::WebView* web_view);
  void UpdateNavigationControls();
  void UpdateReloadButton(bool is_loading);

  void GoBack();
  void GoForward();
  void ReloadOrStop(const ui::Event& event);
  void OpenInTab();
  void CloseWebPanel();

  raw_ptr<views::ImageButton> back_button_ = nullptr;
  raw_ptr<views::ImageButton> forward_button_ = nullptr;
  raw_ptr<views::ImageButton> reload_button_ = nullptr;
  raw_ptr<views::ImageButton> open_in_tab_button_ = nullptr;

  base::CallbackListSubscription brave_web_contents_attached_subscription_;
  base::CallbackListSubscription brave_web_contents_detached_subscription_;

  bool is_active_ = false;
  bool always_show_domain_ = false;
  bool reload_button_shows_stop_ = false;
  Style style_ = Style::kSplit;
};

#endif  // BRAVE_BROWSER_UI_VIEWS_FRAME_SPLIT_VIEW_BRAVE_MULTI_CONTENTS_VIEW_MINI_TOOLBAR_H_
