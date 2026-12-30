/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_VIEWS_LAYOUT_CANVAS_PREVIEW_FRAME_H_
#define BRAVE_BROWSER_UI_VIEWS_LAYOUT_CANVAS_PREVIEW_FRAME_H_

#include "base/memory/raw_ref.h"
#include "brave/browser/ui/layout/window_layout_controller.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/views/view.h"

class BrowserWindowInterface;

namespace views {
class ImageButton;
}  // namespace views

// Dims the canvas and draws the header of an open card. The page is the tab's
// own contents view, which the host lays out at `PageBounds()` above this view.
// The address field is the window's toolbar, which the window layout puts at
// `ToolbarBounds()`.
class CanvasPreviewFrame : public views::View {
  METADATA_HEADER(CanvasPreviewFrame, views::View)

 public:
  CanvasPreviewFrame(BrowserWindowInterface* browser,
                     ninja_layout::WindowLayoutController* controller);
  CanvasPreviewFrame(const CanvasPreviewFrame&) = delete;
  CanvasPreviewFrame& operator=(const CanvasPreviewFrame&) = delete;
  ~CanvasPreviewFrame() override;

  using CardView = ninja_layout::WindowLayoutController::CardView;

  // Where the page and the toolbar go in a host of `size`. `caption` is the
  // area of the window buttons, which float over the top trailing corner.
  static gfx::Rect PageBounds(const gfx::Size& size,
                              CardView card_view,
                              const gfx::Size& caption);
  static gfx::Rect ToolbarBounds(const gfx::Size& size,
                                 CardView card_view,
                                 const gfx::Size& caption);

  void SetCardView(CardView card_view, const gfx::Size& caption);
  CardView card_view() const { return card_view_; }
  const gfx::Size& caption() const { return caption_; }

  // views::View:
  void Layout(PassKey) override;
  bool OnMousePressed(const ui::MouseEvent& event) override;
  bool OnKeyPressed(const ui::KeyEvent& event) override;

 private:
  const raw_ref<BrowserWindowInterface> browser_;
  const raw_ref<ninja_layout::WindowLayoutController> controller_;
  CardView card_view_ = CardView::kNone;
  gfx::Size caption_;
  raw_ptr<views::View> header_ = nullptr;
  raw_ptr<views::ImageButton> expand_button_ = nullptr;
};

#endif  // BRAVE_BROWSER_UI_VIEWS_LAYOUT_CANVAS_PREVIEW_FRAME_H_
