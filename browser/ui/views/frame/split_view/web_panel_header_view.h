/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_VIEWS_FRAME_SPLIT_VIEW_WEB_PANEL_HEADER_VIEW_H_
#define BRAVE_BROWSER_UI_VIEWS_FRAME_SPLIT_VIEW_WEB_PANEL_HEADER_VIEW_H_

#include <string>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "content/public/browser/web_contents_observer.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/controls/textfield/textfield_controller.h"
#include "ui/views/view.h"

namespace views {
class ImageView;
class Textfield;
}  // namespace views

// Reload button and address bar over the sidebar web panel, for the canvas
// layout, which has no toolbar on screen.
class WebPanelHeaderView : public views::View,
                           public views::TextfieldController,
                           public content::WebContentsObserver {
  METADATA_HEADER(WebPanelHeaderView, views::View)
 public:
  // `fullscreen_changed` runs when the page enters or leaves fullscreen.
  explicit WebPanelHeaderView(base::RepeatingClosure fullscreen_changed);
  WebPanelHeaderView(const WebPanelHeaderView&) = delete;
  WebPanelHeaderView& operator=(const WebPanelHeaderView&) = delete;
  ~WebPanelHeaderView() override;

  // The panel's page. Null when the panel is closed.
  void SetWebContents(content::WebContents* web_contents);
  bool is_page_fullscreen() const { return is_page_fullscreen_; }
  void SetTopCornerRadius(float radius);

  // views::View:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;

  // views::TextfieldController:
  void ContentsChanged(views::Textfield* sender,
                       const std::u16string& new_contents) override;
  bool HandleKeyEvent(views::Textfield* sender,
                      const ui::KeyEvent& event) override;

  // content::WebContentsObserver:
  void DidFinishNavigation(content::NavigationHandle* handle) override;
  void DidChangeVisibleSecurityState() override;
  void DidToggleFullscreenModeForTab(bool entered_fullscreen,
                                     bool will_cause_resize) override;

 private:
  class AddressField;

  void Reload();
  // Opens what was typed, the way the omnibox reads it: an address or a search.
  void Navigate();
  // Puts the address of the page back in the field.
  void ShowPageUrl();
  void UpdateSecurityIcon();

  base::RepeatingClosure fullscreen_changed_;
  raw_ptr<views::ImageView> security_icon_ = nullptr;
  raw_ptr<AddressField> address_ = nullptr;
  bool is_page_fullscreen_ = false;
  // Typed in the field and not yet opened or dropped.
  bool is_edited_ = false;
};

#endif  // BRAVE_BROWSER_UI_VIEWS_FRAME_SPLIT_VIEW_WEB_PANEL_HEADER_VIEW_H_
