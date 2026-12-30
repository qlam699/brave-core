/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/views/layout/canvas_preview_frame.h"

#include <algorithm>
#include <memory>
#include <utility>

#include "base/functional/bind.h"
#include "base/strings/utf_string_conversions.h"
#include "brave/browser/ui/layout/window_layout_controller.h"
#include "brave/components/vector_icons/vector_icons.h"
#include "brave/grit/brave_generated_resources.h"
#include "brave/ui/color/nala/nala_color_id.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/clipboard/scoped_clipboard_writer.h"
#include "url/gurl.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/compositor/layer.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/rounded_corners_f.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/view_class_properties.h"

namespace {

constexpr int kHeaderHeight = 44;
constexpr int kMargin = 8;
constexpr int kCornerRadius = 8;
constexpr int kButtonSize = 28;
constexpr int kButtonSpacing = 4;
constexpr int kButtonCount = 3;
constexpr int kButtonsWidth =
    kButtonCount * (kButtonSize + kButtonSpacing) + kButtonSpacing;
constexpr int kButtonIconSize = 16;
// Share of the width left on each side, so the canvas stays in sight.
constexpr float kSideInsetRatio = 0.1f;

gfx::Rect PanelBounds(const gfx::Size& size,
                      CanvasPreviewFrame::CardView card_view,
                      const gfx::Size& caption) {
  gfx::Rect bounds(size);
  if (card_view == CanvasPreviewFrame::CardView::kPreview) {
    // Below the window buttons.
    bounds.Inset(gfx::Insets::TLBR(
        std::max(kMargin, caption.height()),
        static_cast<int>(size.width() * kSideInsetRatio), kMargin,
        static_cast<int>(size.width() * kSideInsetRatio)));
  }
  return bounds;
}

// The header without the part under the window buttons.
gfx::Rect HeaderContentBounds(const gfx::Size& size,
                              CanvasPreviewFrame::CardView card_view,
                              const gfx::Size& caption) {
  gfx::Rect bounds = PanelBounds(size, card_view, caption);
  bounds.set_height(kHeaderHeight);
  if (card_view == CanvasPreviewFrame::CardView::kFull) {
    bounds.Inset(gfx::Insets::TLBR(0, 0, 0, caption.width()));
  }
  return bounds;
}

std::unique_ptr<views::ImageButton> CreateHeaderButton(
    views::Button::PressedCallback callback,
    const gfx::VectorIcon& icon,
    int message_id) {
  auto button = views::CreateVectorImageButtonWithNativeTheme(
      std::move(callback), icon, kButtonIconSize, kColorToolbarButtonIcon);
  const std::u16string text = l10n_util::GetStringUTF16(message_id);
  button->SetTooltipText(text);
  button->GetViewAccessibility().SetName(text);
  button->SetImageHorizontalAlignment(views::ImageButton::ALIGN_CENTER);
  button->SetImageVerticalAlignment(views::ImageButton::ALIGN_MIDDLE);
  return button;
}

}  // namespace

CanvasPreviewFrame::CanvasPreviewFrame(
    BrowserWindowInterface* browser,
    ninja_layout::WindowLayoutController* controller)
    : browser_(*browser), controller_(*controller) {
  // A layer keeps the dimming above a canvas that is itself a web page.
  SetPaintToLayer();
  layer()->SetFillsBoundsOpaquely(false);
  SetBackground(
      views::CreateSolidBackground(nala::kColorDialogsScrimBackground));

  header_ = AddChildView(std::make_unique<views::View>());

  header_->AddChildView(CreateHeaderButton(
      base::BindRepeating(
          [](BrowserWindowInterface* browser) {
            if (auto* contents =
                    browser->GetTabStripModel()->GetActiveWebContents()) {
              ui::ScopedClipboardWriter(ui::ClipboardBuffer::kCopyPaste)
                  .WriteText(base::UTF8ToUTF16(
                      contents->GetLastCommittedURL().spec()));
            }
          },
          base::Unretained(browser)),
      kLeoCopyIcon, IDS_BRAVE_CANVAS_COPY_URL));
  expand_button_ = header_->AddChildView(CreateHeaderButton(
      base::BindRepeating(
          [](ninja_layout::WindowLayoutController* controller) {
            controller->ToggleCardExpanded();
          },
          base::Unretained(controller)),
      kLeoExpandIcon, IDS_BRAVE_CANVAS_OPEN_FULL));
  header_->AddChildView(CreateHeaderButton(
      base::BindRepeating(
          [](ninja_layout::WindowLayoutController* controller) {
            controller->CloseCard();
          },
          base::Unretained(controller)),
      kLeoCloseIcon, IDS_BRAVE_CANVAS_CLOSE_PREVIEW));
}

CanvasPreviewFrame::~CanvasPreviewFrame() = default;

// static
gfx::Rect CanvasPreviewFrame::PageBounds(const gfx::Size& size,
                                         CardView card_view,
                                         const gfx::Size& caption) {
  gfx::Rect bounds = PanelBounds(size, card_view, caption);
  bounds.Inset(gfx::Insets::TLBR(kHeaderHeight, 0, 0, 0));
  return bounds;
}

// static
gfx::Rect CanvasPreviewFrame::ToolbarBounds(const gfx::Size& size,
                                            CardView card_view,
                                            const gfx::Size& caption) {
  gfx::Rect bounds = HeaderContentBounds(size, card_view, caption);
  bounds.Inset(gfx::Insets::TLBR(0, 0, 0, kButtonsWidth));
  return bounds;
}

void CanvasPreviewFrame::SetCardView(CardView card_view,
                                     const gfx::Size& caption) {
  card_view_ = card_view;
  caption_ = caption;
  const bool full = card_view == CardView::kFull;
  const std::u16string text = l10n_util::GetStringUTF16(
      full ? IDS_BRAVE_CANVAS_COLLAPSE : IDS_BRAVE_CANVAS_OPEN_FULL);
  expand_button_->SetTooltipText(text);
  expand_button_->GetViewAccessibility().SetName(text);
  const gfx::VectorIcon& icon = full ? kLeoContractIcon : kLeoExpandIcon;
  expand_button_->SetImageModel(
      views::Button::STATE_NORMAL,
      ui::ImageModel::FromVectorIcon(icon, kColorToolbarButtonIcon,
                                     kButtonIconSize));
  header_->SetBackground(views::CreateRoundedRectBackground(
      kColorToolbar, gfx::RoundedCornersF(full ? 0 : kCornerRadius,
                                          full ? 0 : kCornerRadius, 0, 0)));
  InvalidateLayout();
}

void CanvasPreviewFrame::Layout(PassKey) {
  gfx::Rect header = PanelBounds(size(), card_view_, caption_);
  header.set_height(kHeaderHeight);
  header_->SetBoundsRect(header);

  // The buttons follow the toolbar.
  int x = ToolbarBounds(size(), card_view_, caption_).right() - header.x() +
          kButtonSpacing;
  for (views::View* button : header_->children()) {
    button->SetBounds(x, (kHeaderHeight - kButtonSize) / 2, kButtonSize,
                      kButtonSize);
    x += kButtonSize + kButtonSpacing;
  }
}

bool CanvasPreviewFrame::OnMousePressed(const ui::MouseEvent& event) {
  // Nothing behind the preview can be clicked.
  return true;
}

bool CanvasPreviewFrame::OnKeyPressed(const ui::KeyEvent& event) {
  // Escape with focus on the header; the page's own is handled by the window.
  return event.key_code() == ui::VKEY_ESCAPE && controller_->CloseCard();
}

BEGIN_METADATA(CanvasPreviewFrame)
END_METADATA
