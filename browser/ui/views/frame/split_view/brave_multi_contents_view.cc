/* Copyright (c) 2025 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/views/frame/split_view/brave_multi_contents_view.h"

#include <algorithm>
#include <optional>
#include <utility>

#include "base/auto_reset.h"
#include "base/check.h"
#include "base/functional/bind.h"
#include "base/i18n/rtl.h"
#include "base/memory/raw_ref.h"
#include "base/numerics/safe_conversions.h"
#include "brave/browser/ui/views/animations/web_panel_animations.h"
#include "brave/browser/ui/views/brave_layout_provider.h"
#include "brave/browser/ui/views/frame/brave_browser_view.h"
#include "brave/browser/ui/views/frame/split_view/brave_contents_container_view.h"
#include "brave/browser/ui/views/layout/canvas_preview_frame.h"
#include "brave/browser/ui/views/layout/canvas_web_view.h"
#include "chrome/browser/devtools/devtools_ui_controller.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/animation/browser_animation_controller.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/side_panel/side_panel_entry.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/contents_capture_border_view.h"
#include "chrome/browser/ui/views/frame/contents_web_view.h"
#include "chrome/browser/ui/views/frame/multi_contents_view_delegate.h"
#include "chrome/browser/ui/views/frame/multi_contents_view_mini_toolbar.h"
#include "components/split_tabs/split_tab_visual_data.h"
#include "components/tabs/public/tab_interface.h"
#include "third_party/skia/include/core/SkColor.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/color/color_id.h"
#include "ui/compositor/layer.h"
#include "ui/gfx/animation/animation.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/views/background.h"
#include "ui/views/controls/resize_area.h"
#include "ui/views/controls/resize_area_delegate.h"
#include "ui/views/layout/layout_provider.h"
#include "ui/views/widget/widget.h"

namespace {

// Overlay places this strip on top of the panel page. The visual edge is a
// 2px focus-colored border; the 8px hit target lives in
// BraveContentsContainerView.
constexpr int kWebPanelResizeBorderThickness = 2;
// Windows maps the Views focused-border color to native button text, which
// reads as a light line here. Paint the same dark blue Chromium uses for a
// focused text field.
constexpr SkColor kWebPanelResizeBorderColor = SkColorSetRGB(0x0B, 0x57, 0xD0);

// Self-delegating because BraveMultiContentsView already inherits
// MultiContentsView's OnResize() for the split view divider.
class WebPanelResizeArea : public views::ResizeArea,
                           public views::ResizeAreaDelegate {
  METADATA_HEADER(WebPanelResizeArea, views::ResizeArea)
 public:
  explicit WebPanelResizeArea(BraveMultiContentsView& multi_contents_view)
      : ResizeArea(this), multi_contents_view_(multi_contents_view) {
    // Native WebContents sit above unlayered Views. Paint this strip to a
    // layer so dragging the overlay edge resizes the panel instead of hitting
    // the page underneath.
    SetPaintToLayer();
    layer()->SetFillsBoundsOpaquely(false);
  }
  ~WebPanelResizeArea() override = default;

  // views::View:
  void OnPaint(gfx::Canvas* canvas) override {
    ResizeArea::OnPaint(canvas);
    // Draw the border on the edge that faces the main contents. Stored
    // coordinates are mirrored for RTL by GetMirroredRect().
    const bool leading = multi_contents_view_->IsWebPanelLeading();
    gfx::Rect border(leading ? width() - kWebPanelResizeBorderThickness : 0, 0,
                     kWebPanelResizeBorderThickness, height());
    canvas->FillRect(GetMirroredRect(border), kWebPanelResizeBorderColor);
  }

 private:
  // views::ResizeAreaDelegate:
  void OnResize(int resize_amount, bool done_resizing) override {
    multi_contents_view_->OnWebPanelResize(resize_amount, done_resizing);
  }

  const raw_ref<BraveMultiContentsView> multi_contents_view_;
};

BEGIN_METADATA(WebPanelResizeArea)
END_METADATA

}  // namespace

// static
gfx::RoundedCornersF BraveMultiContentsView::GetSplitContentsCornerRadii(
    const gfx::RoundedCornersF& corner_radii,
    split_tabs::SplitTabLayout layout,
    bool is_first,
    bool is_last) {
  if (corner_radii.IsEmpty()) {
    return corner_radii;
  }

  const float adjacent_edge_radius =
      views::LayoutProvider::Get()->GetCornerRadiusMetric(
          ExtendedShapeContextTokens::kRoundedCornersBorderRadius);

  gfx::RoundedCornersF split_radii = corner_radii;
  if (layout == split_tabs::SplitTabLayout::kSideBySide) {
    // In RTL, the first split view is on the right and the last is on the left.
    // Swap directions before setting the visual right and left radii.
    if (base::i18n::IsRTL()) {
      is_last = std::exchange(is_first, is_last);
    }

    if (!is_first) {
      split_radii.set_upper_left(adjacent_edge_radius);
      split_radii.set_lower_left(adjacent_edge_radius);
    }
    if (!is_last) {
      split_radii.set_upper_right(adjacent_edge_radius);
      split_radii.set_lower_right(adjacent_edge_radius);
    }
  } else {
    if (!is_first) {
      split_radii.set_upper_left(adjacent_edge_radius);
      split_radii.set_upper_right(adjacent_edge_radius);
    }
    if (!is_last) {
      split_radii.set_lower_left(adjacent_edge_radius);
      split_radii.set_lower_right(adjacent_edge_radius);
    }
  }

  return split_radii;
}

// static
BraveMultiContentsView* BraveMultiContentsView::From(MultiContentsView* view) {
  CHECK(view);
  return static_cast<BraveMultiContentsView*>(view);
}

BraveMultiContentsView::BraveMultiContentsView(
    BrowserView* browser_view,
    std::unique_ptr<MultiContentsViewDelegate> delegate)
    : MultiContentsView(browser_view, std::move(delegate)) {}

BraveMultiContentsView::~BraveMultiContentsView() = default;

void BraveMultiContentsView::UseContentsContainerViewForWebPanel() {
  if (!contents_container_view_for_web_panel_) {
    contents_container_view_for_web_panel_ =
        AddChildView(std::make_unique<BraveContentsContainerView>(
            browser_view_, /*for_web_panel*/ true));
    contents_container_view_for_web_panel_->SetVisible(false);

    // An open web panel is a rounded corners trigger of its own, so the browser
    // view tracks the container's visibility the same way it tracks the side
    // panel's. The container is created on first use, which is why the browser
    // view cannot subscribe to it directly.
    web_panel_visible_subscription_ =
        contents_container_view_for_web_panel_->AddVisibleChangedCallback(
            base::BindRepeating(
                &BraveMultiContentsView::OnWebPanelVisibilityChanged,
                base::Unretained(this)));

    // Host the handle inside the panel container. A sibling of the main
    // contents sits under that WebContents HWND and never receives the drag.
    // Insert above the outline so the 2px border paints on top of that ring.
    // The capture border must stay the highest child.
    const auto capture_border_index =
        contents_container_view_for_web_panel_->GetIndexOf(
            contents_container_view_for_web_panel_
                ->capture_contents_border_view());
    CHECK(capture_border_index);
    web_panel_resize_area_ =
        contents_container_view_for_web_panel_->AddChildViewAt(
            std::make_unique<WebPanelResizeArea>(*this), *capture_border_index);
    web_panel_resize_area_->SetVisible(false);
    contents_container_view_for_web_panel_->SetWebPanelResizeArea(
        web_panel_resize_area_);
    contents_container_view_for_web_panel_->SetWebPanelLeading(
        IsWebPanelLeading());

    web_panel_animation_subscription_ = GetAnimationController()->Subscribe(
        WebPanelAnimations::kWebPanel,
        base::BindRepeating(
            &BraveMultiContentsView::OnWebPanelAnimationProgressed,
            base::Unretained(this)));

    SetWebPanelWidth(SidePanelEntry::kSidePanelDefaultContentWidth);

    auto& view_map =
        container_focusable_map_[contents_container_view_for_web_panel_];
    auto* contents_view =
        contents_container_view_for_web_panel_->contents_view();
    view_map[contents_view->GetClassName()] = contents_view;

    contents_focused_subscriptions_.push_back(
        contents_container_view_for_web_panel_->contents_view()
            ->AddWebContentsFocusedCallback(base::BindRepeating(
                &BraveMultiContentsView::OnWebContentsFocused,
                base::Unretained(this))));
    DevtoolsUIController::From(browser_view_->browser())
        ->MakeSureControllerExists(contents_container_view_for_web_panel_);
  }
}

void BraveMultiContentsView::SetWebPanelContents(
    content::WebContents* web_contents,
    bool animate) {
  UseContentsContainerViewForWebPanel();

  contents_container_view_for_web_panel_->contents_view()->SetWebContents(
      web_contents);
  contents_container_view_for_web_panel_->SetWebPanelHeaderContents(
      web_contents);
  contents_container_view_for_web_panel_->SetWebPanelHeaderEnabled(
      canvas_view_ && canvas_view_->GetVisible());
  contents_container_view_for_web_panel_->SetVisible(web_contents);
  web_panel_resize_area_->SetVisible(web_contents);

  if (!web_contents) {
    // The panel is gone, so nothing is left to animate. This also covers the
    // tail of a close animation and a tab removed from under us mid-motion.
    ResetWebPanelAnimation();
  } else if (animate && ShouldAnimateWebPanel()) {
    GetAnimationController()->Start(WebPanelAnimations::kWebPanel,
                                    WebPanelAnimations::kOpen);
  }

  UpdateContentsBorderAndOverlay();
}

bool BraveMultiContentsView::StartWebPanelCloseAnimation(
    base::OnceClosure on_finished) {
  if (!IsWebPanelVisible() || !ShouldAnimateWebPanel()) {
    return false;
  }

  web_panel_close_animation_finished_ = std::move(on_finished);
  GetAnimationController()->Start(WebPanelAnimations::kWebPanel,
                                  WebPanelAnimations::kClose);
  return true;
}

void BraveMultiContentsView::CancelWebPanelCloseAnimation() {
  web_panel_close_animation_finished_.Reset();
  GetAnimationController()->Start(WebPanelAnimations::kWebPanel,
                                  WebPanelAnimations::kOpen);
}

void BraveMultiContentsView::ResetWebPanelAnimation() {
  web_panel_close_animation_finished_.Reset();

  // A motion that runs to its end leaves 0.0 behind, which is already what the
  // next open wants to start from, and calling Clear() from inside that
  // motion's own end notification would re-enter the controller.
  if (in_web_panel_animation_notification_) {
    return;
  }

  // Sequence values persist, and the next motion starts from the value it
  // finds. Anything left over - an abandoned motion, or a full width from an
  // open that was never animated away - would otherwise make the next open
  // start part-done, or skip entirely.
  GetAnimationController()->Clear(WebPanelAnimations::kWebPanel);
}

BrowserAnimationController* BraveMultiContentsView::GetAnimationController()
    const {
  auto* controller = BrowserAnimationController::From(browser_view_->browser());
  CHECK(controller);
  return controller;
}

double BraveMultiContentsView::GetWebPanelAnimationValue() const {
  // The container is visible throughout both motions, so the fallback only
  // ever applies when nothing is animating: fully open or fully closed.
  return GetAnimationController()
      ->GetCurrentValue(WebPanelAnimations::kWebPanel,
                        WebPanelAnimations::kPanelWidth)
      .value_or(IsWebPanelVisible() ? 1.0 : 0.0);
}

bool BraveMultiContentsView::ShouldAnimateWebPanel() const {
  return gfx::Animation::ShouldRenderRichAnimation();
}

void BraveMultiContentsView::OnWebPanelAnimationProgressed(
    const BrowserAnimationController* controller,
    BrowserAnimationUpdate status) {
  switch (status) {
    case BrowserAnimationUpdate::kStarted:
      break;
    case BrowserAnimationUpdate::kProgressed:
      InvalidateLayout();
      break;
    case BrowserAnimationUpdate::kEnded:
      InvalidateLayout();
      if (web_panel_close_animation_finished_ &&
          controller->GetCurrentMotion(WebPanelAnimations::kWebPanel) ==
              WebPanelAnimations::kClose) {
        // Closing the tab runs synchronously back into the view, so mark that
        // the controller is mid-notification.
        base::AutoReset<bool> in_notification(
            &in_web_panel_animation_notification_, true);
        std::move(web_panel_close_animation_finished_).Run();
      }
      break;
    case BrowserAnimationUpdate::kCanceled:
      // Whoever interrupted the motion owns the outcome; it has already
      // dropped the callback.
      InvalidateLayout();
      break;
  }
}

bool BraveMultiContentsView::IsWebPanelVisible() const {
  return contents_container_view_for_web_panel_ &&
         contents_container_view_for_web_panel_->GetVisible();
}

bool BraveMultiContentsView::IsPointInMainContentsOutsideWebPanel(
    const gfx::Point& screen_point) const {
  if (!IsWebPanelVisible()) {
    return false;
  }
  if (!GetBoundsInScreen().Contains(screen_point)) {
    return false;
  }
  if (contents_container_view_for_web_panel_->GetBoundsInScreen().Contains(
          screen_point)) {
    return false;
  }
  return true;
}

views::View*
BraveMultiContentsView::GetWebPanelContentsViewForTesting()  // IN-TEST
    const {
  return contents_container_view_for_web_panel_
             ? contents_container_view_for_web_panel_->contents_view()
             : nullptr;
}

views::View*
BraveMultiContentsView::GetWebPanelContainerForTesting()  // IN-TEST
    const {
  return contents_container_view_for_web_panel_;
}

void BraveMultiContentsView::SetWebPanelWidth(int width) {
  web_panel_width_ = width;
  InvalidateLayout();
}

void BraveMultiContentsView::SetWebPanelOnLeft(bool left) {
  web_panel_on_left_ = left;
  if (contents_container_view_for_web_panel_) {
    contents_container_view_for_web_panel_->SetWebPanelLeading(
        IsWebPanelLeading());
  }
  InvalidateLayout();
}

void BraveMultiContentsView::OnWebPanelResize(int resize_amount,
                                              bool done_resizing) {
  if (!web_panel_width_on_resize_start_) {
    // Not |web_panel_width_|: if the window shrank below it, the drag would
    // have to make up the difference before the panel moved at all.
    web_panel_width_on_resize_start_ =
        ClampWebPanelWidth(GetWebPanelWidth(), width());
  }

  const int proposed_width =
      *web_panel_width_on_resize_start_ +
      (IsWebPanelLeading() ? resize_amount : -resize_amount);
  SetWebPanelWidth(ClampWebPanelWidth(proposed_width, width()));

  if (done_resizing) {
    web_panel_width_on_resize_start_.reset();
  }
}

void BraveMultiContentsView::OnShowActiveContentsDomainChanged() {
  UpdateContentsBorderAndOverlay();
}

void BraveMultiContentsView::OnWebPanelVisibilityChanged() {
  BraveBrowserView::From(browser_view_)->OnPanelVisibilityChanged();
}

void BraveMultiContentsView::UpdateContentsCornerRadii(
    const gfx::RoundedCornersF& corner_radii,
    const gfx::RoundedCornersF& web_panel_corner_radii) {
  if (contents_container_view_for_web_panel_) {
    contents_container_view_for_web_panel_->SetContentsCornerRadii(
        web_panel_corner_radii);
  }

  // |corner_radii| is for the contents area as a whole, so in a split the
  // divider's corners come off it and each pane keeps the outer corners on its
  // own side - including the one facing the web panel, which the layout has
  // already reduced for us.
  const size_t view_count = contents_container_views_.size();
  for (size_t i = 0; i < view_count; ++i) {
    gfx::RoundedCornersF radii = corner_radii;
    if (IsInSplitView()) {
      radii = GetSplitContentsCornerRadii(radii, GetSplitLayout(),
                                          /*is_first=*/i == 0,
                                          /*is_last=*/i == view_count - 1);
    }

    BraveContentsContainerView::From(contents_container_views_[i])
        ->SetContentsCornerRadii(radii);
  }

  UpdateContentsBorderAndOverlay();
}

void BraveMultiContentsView::SetCanvasView(
    std::unique_ptr<views::View> canvas,
    std::unique_ptr<views::View> preview_frame) {
  CHECK(!canvas_view_);
  canvas->SetVisible(false);
  preview_frame->SetVisible(false);
  // Below the contents views, so that the preview's page is above both.
  canvas_view_ = AddChildViewAt(std::move(canvas), 0);
  preview_frame_ = AddChildViewAt(std::move(preview_frame), 1);
}

void BraveMultiContentsView::SetCanvasVisible(
    bool visible,
    CanvasPreviewFrame::CardView card_view,
    const gfx::Size& caption) {
  if (!canvas_view_) {
    return;
  }

  const bool preview = card_view != CanvasPreviewFrame::CardView::kNone;
  if (contents_container_view_for_web_panel_) {
    contents_container_view_for_web_panel_->SetWebPanelHeaderEnabled(visible);
  }
  canvas_view_->SetVisible(visible);
  preview_frame_->SetVisible(visible && preview);
  static_cast<CanvasPreviewFrame*>(preview_frame_.get())
      ->SetCardView(card_view, caption);
  static_cast<CanvasWebView*>(canvas_view_.get())->SetInteractive(!preview);
  // Hide only the web views: the upstream layout reads the containers' own
  // visibility, so hiding those would not be undone.
  for (ContentsContainerView* container : contents_container_views_) {
    container->contents_view()->SetVisible(!visible || preview);
  }
  InvalidateLayout();

  if (IsWebPanelVisible() && is_web_panel_active_) {
    return;
  }
  if (visible && !preview) {
    canvas_view_->RequestFocus();
  } else {
    GetActiveContentsView()->RequestFocus();
  }
}

int BraveMultiContentsView::GetWebPanelTopInset() const {
  if (!canvas_view_ || !canvas_view_->GetVisible()) {
    return 0;
  }
  // At least the strip at the top that moves the window.
  constexpr int kMinInset = 16;
  // Between the window buttons and the panel's header.
  constexpr int kGap = 8;
  // Read at each layout: the buttons have no size while the window is built.
  const int caption_height = BraveBrowserView::From(browser_view_)
                                 ->GetCaptionButtonsSize()
                                 .height();
  return std::max(kMinInset, caption_height) + kGap;
}

views::ProposedLayout BraveMultiContentsView::CalculateProposedLayout(
    const views::SizeBounds& size_bounds) const {
  views::ProposedLayout layouts =
      CalculateContentsAndWebPanelLayout(size_bounds);
  if (!canvas_view_ || !size_bounds.is_fully_bounded()) {
    return layouts;
  }

  const gfx::Size size(size_bounds.width().value(),
                       size_bounds.height().value());
  if (canvas_view_->GetVisible()) {
    // The containers make way for the canvas, except for the previewed page.
    // Moved out of sight rather than hidden or emptied: see
    // SetCanvasVisible(), and session restore needs a contents size.
    const views::View* previewed =
        preview_frame_->GetVisible()
            ? MultiContentsView::GetActiveContentsContainerView()
            : nullptr;
    for (auto& child : layouts.child_layouts) {
      if (child.child_view == contents_container_view_for_web_panel_) {
        continue;
      }
      if (child.child_view == previewed) {
        const auto* frame =
            static_cast<const CanvasPreviewFrame*>(preview_frame_.get());
        child.bounds = CanvasPreviewFrame::PageBounds(size, frame->card_view(),
                                                      frame->caption());
      } else {
        child.bounds.set_x(size.width());
      }
    }
  }
  layouts.child_layouts.emplace_back(
      canvas_view_.get(), canvas_view_->GetVisible(), gfx::Rect(size));
  layouts.child_layouts.emplace_back(
      preview_frame_.get(), preview_frame_->GetVisible(), gfx::Rect(size));
  return layouts;
}

views::ProposedLayout
BraveMultiContentsView::CalculateContentsAndWebPanelLayout(
    const views::SizeBounds& size_bounds) const {
  if (!size_bounds.is_fully_bounded() ||
      !contents_container_view_for_web_panel_) {
    return MultiContentsView::CalculateProposedLayout(size_bounds);
  }

  const int host_width = size_bounds.width().value();
  const int host_height = size_bounds.height().value();

  // Overlay: the main contents keep the full host. The panel and its resize
  // area sit on top of that host on the sidebar-adjacent edge.
  views::ProposedLayout layouts =
      MultiContentsView::CalculateProposedLayout(size_bounds);

  // Clamp the target before scaling: ClampWebPanelWidth() has a hard floor of
  // kMinWebContentsSize, so handing it an animating width would snap the panel
  // to that floor for most of the motion.
  const int target_overlay_width =
      ClampWebPanelWidth(GetWebPanelWidth(), host_width);

  // Scale the panel strip. Contents stay full width on every animation frame.
  // The resize handle overlays the panel's inner edge instead of reserving a
  // gap beside the page.
  const int overlay_width =
      base::ClampRound(target_overlay_width * GetWebPanelAnimationValue());

  const bool leading = IsWebPanelLeading();
  // The container covers the panel page. The handle stays inside the
  // overlay's stacking context so it can receive pointer events.
  const int overlay_x = leading ? 0 : host_width - overlay_width;
  const int top_inset = GetWebPanelTopInset();
  gfx::Rect overlay_rect(overlay_x, top_inset, overlay_width,
                         std::max(0, host_height - top_inset));
  layouts.child_layouts.emplace_back(
      contents_container_view_for_web_panel_.get(),
      contents_container_view_for_web_panel_->GetVisible(), overlay_rect);

  layouts.host_size = gfx::Size(host_width, host_height);
  return layouts;
}

void BraveMultiContentsView::ResetResizeArea() {
  // Give same width on both contents view.
  // Pass true to make delegate save ratio in session service like resizing
  // complete.
  delegate_->ResizeWebContents(0.5, /*done_resizing=*/true);
}

void BraveMultiContentsView::UpdateContentsBorderAndOverlay() {
  if (!contents_container_view_for_web_panel_ ||
      !contents_container_view_for_web_panel_->GetVisible()) {
    MultiContentsView::UpdateContentsBorderAndOverlay();
    return;
  }

  if (!contents_container_view_for_web_panel_->IsActive()) {
    // Web panel is visible but inactive. Hide border of web panel.
    contents_container_view_for_web_panel_->UpdateBorderAndOverlay(
        /*is_in_split*/ false, /*is_active*/ false,
        /*is_highlighted*/ false);
    MultiContentsView::UpdateContentsBorderAndOverlay();
    return;
  }

  // When web panel is active, only it should have active border.
  contents_container_view_for_web_panel_->UpdateBorderAndOverlay(
      /*is_in_split*/ false, /*is_active*/ true,
      /*is_highlighted*/ false);

  for (ContentsContainerView* contents_container_view :
       contents_container_views_) {
    contents_container_view->UpdateBorderAndOverlay(IsInSplitView(),
                                                    /*is_active*/ false,
                                                    /*is_highlighted*/ false);
  }
}

void BraveMultiContentsView::OnWebContentsFocused(views::WebView* web_view) {
  if (suppress_focus_activation_) {
    return;
  }

  // Early return if web panel is not used.
  if (!contents_container_view_for_web_panel_ ||
      !contents_container_view_for_web_panel_->GetVisible()) {
    MultiContentsView::OnWebContentsFocused(web_view);
    return;
  }

  // When a tab is detached, focus manager could make another web contents
  // focused. We don't need to make web contents' tab activated here. Next
  // active tab could be selected by tab strip model and its web contents will
  // get focused.
  if (!GetActiveContentsView()->web_contents()) {
    return;
  }

  // When tab is activated from Tab UI, we don't need to ask activate
  // |web_view|'s contents to TabStripModel again. It's not activated here when
  // activating tab by clicking contents.
  if (auto* tab =
          tabs::TabInterface::MaybeGetFromContents(web_view->web_contents());
      tab && tab->IsActivated()) {
    return;
  }

  // Base class only gives focus for inactive split tab because that inactive
  // split tab could get focused in upstream.
  // With web panel feature, other tabs also could get focused.
  // When web panel has focus, previously active split tab could get focus.
  // Also, web panel's tab also needs focus.
  // So, notify always.
  delegate_->WebContentsFocused(web_view->web_contents());
}

void BraveMultiContentsView::ExecuteOnEachVisibleContentsView(
    base::RepeatingCallback<void(ContentsWebView*)> callback) {
  if (contents_container_view_for_web_panel_ &&
      contents_container_view_for_web_panel_->GetVisible()) {
    callback.Run(contents_container_view_for_web_panel_->contents_view());
  }

  MultiContentsView::ExecuteOnEachVisibleContentsView(callback);
}

int BraveMultiContentsView::GetWebPanelWidth() const {
  if (!contents_container_view_for_web_panel_ ||
      !contents_container_view_for_web_panel_->GetVisible()) {
    return 0;
  }

  return web_panel_width_;
}

bool BraveMultiContentsView::IsWebPanelLeading() const {
  return web_panel_on_left_ != base::i18n::IsRTL();
}

int BraveMultiContentsView::ClampWebPanelWidth(int requested_width,
                                               int host_width) const {
  if (!IsWebPanelVisible()) {
    return 0;
  }

  // Layout clamps too, not just dragging: the window can shrink after a drag
  // settled on a width that no longer fits.
  const int max_width =
      std::max(kMinWebContentsSize, host_width - kMinWebContentsSize);
  return std::clamp(requested_width, kMinWebContentsSize, max_width);
}

ContentsContainerView* BraveMultiContentsView::GetActiveContentsContainerView()
    const {
  if (is_web_panel_active_ && !ignore_web_panel_active_) {
    return contents_container_view_for_web_panel_;
  }

  return MultiContentsView::GetActiveContentsContainerView();
}

ContentsWebView* BraveMultiContentsView::GetActiveContentsView() const {
  if (is_web_panel_active_ && !ignore_web_panel_active_) {
    return contents_container_view_for_web_panel_->contents_view();
  }

  return MultiContentsView::GetActiveContentsView();
}

ContentsContainerView* BraveMultiContentsView::GetContentsContainerViewFor(
    content::WebContents* web_contents) const {
  if (is_web_panel_active_ && !ignore_web_panel_active_ &&
      contents_container_view_for_web_panel_->contents_view()->web_contents() ==
          web_contents) {
    return contents_container_view_for_web_panel_;
  }

  return MultiContentsView::GetContentsContainerViewFor(web_contents);
}

base::AutoReset<bool> BraveMultiContentsView::IgnoreWebPanelActiveForScope() {
  return base::AutoReset<bool>(&ignore_web_panel_active_, true);
}

bool BraveMultiContentsView::ReplaceDisplayedContents(
    content::WebContents* old_contents,
    content::WebContents* new_contents) {
  for (size_t i = 0; i < contents_container_views_.size(); ++i) {
    ContentsContainerView* container = contents_container_views_[i];
    if (!container->GetVisible() ||
        container->contents_view()->web_contents() != old_contents) {
      continue;
    }

    // Attaching the new contents can move focus, which
    // BraveMultiContentsViewDelegateImpl turns into ActivateTabAt(). Callers
    // run inside the TabStripModel mutation that replaced the contents, where
    // that would trip its re-entrancy guard.
    base::AutoReset<bool> suppress(&suppress_focus_activation_, true);
    SetWebContentsAtIndex(new_contents, static_cast<int>(i));
    return true;
  }

  return false;
}

ContentsWebView* BraveMultiContentsView::GetMainContentsView() {
  auto ignore_web_panel = IgnoreWebPanelActiveForScope();
  return GetActiveContentsView();
}

void BraveMultiContentsView::SwapMainContentsSlot() {
  auto ignore_web_panel = IgnoreWebPanelActiveForScope();
  SetActiveIndex(GetInactiveIndex());
}

BEGIN_METADATA(BraveMultiContentsView)
END_METADATA
