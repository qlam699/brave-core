/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/views/new_tab_preview/new_tab_preview_controller.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "brave/browser/ui/layout/window_layout_controller.h"
#include "brave/components/vector_icons/vector_icons.h"
#include "brave/grit/brave_generated_resources.h"
#include "brave/ui/color/nala/nala_color_id.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "components/favicon/content/content_favicon_driver.h"
#include "components/split_tabs/split_tab_id.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/host_zoom_map.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "third_party/blink/public/common/page/page_zoom.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/window_open_disposition.h"
#include "ui/color/color_id.h"
#include "ui/events/event.h"
#include "ui/gfx/animation/linear_animation.h"
#include "ui/gfx/geometry/rounded_corners_f.h"
#include "ui/strings/grit/ui_strings.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/animation/animation_delegate_views.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/native/native_view_host.h"
#include "ui/views/controls/webview/webview.h"
#include "ui/views/style/typography.h"

namespace {

constexpr base::TimeDelta kDebounce = base::Milliseconds(500);
constexpr base::TimeDelta kLifetime = base::Seconds(5);
// From the end of loading to the page being drawn.
constexpr base::TimeDelta kPaintDelay = base::Milliseconds(300);

constexpr int kWidth = 360;
constexpr int kHeaderHeight = 32;
constexpr int kBarHeight = 3;
constexpr int kPageHeight = 225;
constexpr int kBorder = 1;
constexpr int kCornerRadius = 12;
constexpr int kMargin = 16;
constexpr int kPadding = 10;
constexpr int kIconSize = 16;
// The page is laid out this wide and shown scaled down.
constexpr double kPageLayoutWidth = 1200;

constexpr gfx::Size kSize(kWidth + 2 * kBorder,
                          kHeaderHeight + kBarHeight + kPageHeight +
                              2 * kBorder);

// Reports clicks and whether the pointer is over it.
class PointerView : public views::View {
  METADATA_HEADER(PointerView, views::View)

 public:
  PointerView(base::RepeatingClosure clicked,
              base::RepeatingCallback<void(bool)> hovered)
      : clicked_(std::move(clicked)), hovered_(std::move(hovered)) {
    SetNotifyEnterExitOnChild(true);
  }

  // views::View:
  bool OnMousePressed(const ui::MouseEvent& event) override { return true; }
  void OnMouseReleased(const ui::MouseEvent& event) override {
    if (event.IsOnlyLeftMouseButton() && HitTestPoint(event.location())) {
      clicked_.Run();
    }
  }
  void OnMouseEntered(const ui::MouseEvent& event) override {
    hovered_.Run(true);
  }
  void OnMouseExited(const ui::MouseEvent& event) override {
    hovered_.Run(false);
  }

 private:
  base::RepeatingClosure clicked_;
  base::RepeatingCallback<void(bool)> hovered_;
};

BEGIN_METADATA(PointerView)
END_METADATA

std::unique_ptr<views::Widget> CreateWidget(gfx::NativeView parent) {
  views::Widget::InitParams params(
      views::Widget::InitParams::CLIENT_OWNS_WIDGET,
      views::Widget::InitParams::TYPE_WINDOW_FRAMELESS);
  params.parent = parent;
  params.opacity = views::Widget::InitParams::WindowOpacity::kTranslucent;
  // The page being read keeps the focus.
  params.activatable = views::Widget::InitParams::Activatable::kNo;
  params.name = "NewTabPreviewWidget";
  auto widget = std::make_unique<views::Widget>();
  widget->Init(std::move(params));
  return widget;
}

}  // namespace

// The widgets showing one tab. The tab keeps owning its page.
class NewTabPreviewController::Preview : public content::WebContentsObserver,
                                         public views::AnimationDelegateViews {
 public:
  Preview(NewTabPreviewController& controller,
          tabs::TabInterface& source_tab,
          tabs::TabInterface& tab,
          views::Widget& browser_widget,
          const gfx::Rect& bounds)
      : content::WebContentsObserver(tab.GetContents()),
        views::AnimationDelegateViews(browser_widget.GetRootView()),
        controller_(controller),
        tab_(tab.GetWeakPtr()) {
    widget_ = CreateWidget(browser_widget.GetNativeView());
    auto* root = widget_->SetContentsView(std::make_unique<PointerView>(
        base::BindRepeating(&Preview::PostSwitch, base::Unretained(this)),
        base::BindRepeating(&Preview::SetHovered, base::Unretained(this))));
    root->SetBackground(views::CreateRoundedRectBackground(
        nala::kColorContainerBackground, kCornerRadius));
    root->SetBorder(views::CreateRoundedRectBorder(kBorder, kCornerRadius,
                                                   nala::kColorDividerStrong));

    const int text_x = kBorder + kPadding + kIconSize + kPadding;
    favicon_ = root->AddChildView(std::make_unique<views::ImageView>());
    favicon_->SetImageSize(gfx::Size(kIconSize, kIconSize));
    favicon_->SetBounds(kBorder + kPadding,
                        kBorder + (kHeaderHeight - kIconSize) / 2, kIconSize,
                        kIconSize);
    title_ = root->AddChildView(std::make_unique<views::Label>(
        std::u16string(), views::style::CONTEXT_LABEL,
        views::style::STYLE_BODY_3_MEDIUM));
    title_->SetHorizontalAlignment(gfx::ALIGN_LEFT);
    title_->SetElideBehavior(gfx::ELIDE_TAIL);
    title_->SetBounds(text_x, kBorder, kSize.width() - text_x - kHeaderHeight,
                      kHeaderHeight);

    auto* close = root->AddChildView(views::CreateVectorImageButtonWithNativeTheme(
        base::BindRepeating(&Preview::PostClose, base::Unretained(this)),
        kLeoCloseIcon, kIconSize));
    close->SetImageHorizontalAlignment(views::ImageButton::ALIGN_CENTER);
    close->SetImageVerticalAlignment(views::ImageButton::ALIGN_MIDDLE);
    const std::u16string close_text = l10n_util::GetStringUTF16(IDS_APP_CLOSE);
    close->SetTooltipText(close_text);
    close->GetViewAccessibility().SetName(close_text);
    close->SetBounds(kSize.width() - kBorder - kHeaderHeight, kBorder,
                     kHeaderHeight, kHeaderHeight);

    // The time left.
    bar_ = root->AddChildView(std::make_unique<views::View>());
    bar_->SetBackground(
        views::CreateSolidBackground(nala::kColorIconInteractive));
    SetRemaining(1);

    web_view_ = root->AddChildView(
        std::make_unique<views::WebView>(tab.GetContents()->GetBrowserContext()));
    web_view_->SetBounds(kBorder, kBorder + kHeaderHeight + kBarHeight, kWidth,
                         kPageHeight);
    ApplyZoom();
    web_view_->SetWebContents(web_contents());
    web_view_->holder()->SetNativeViewCornerRadii(
        gfx::RoundedCornersF(0, 0, kCornerRadius, kCornerRadius));

    // The page would take the clicks, so a clear widget lies over it.
    click_widget_ = CreateWidget(widget_->GetNativeView());
    auto* click_area =
        click_widget_->SetContentsView(std::make_unique<PointerView>(
            base::BindRepeating(&Preview::PostSwitch, base::Unretained(this)),
            base::BindRepeating(&Preview::SetHovered, base::Unretained(this))));
    click_area->GetViewAccessibility().SetRole(ax::mojom::Role::kButton);
    click_area->GetViewAccessibility().SetName(
        l10n_util::GetStringUTF16(IDS_BRAVE_NEW_TAB_PREVIEW_SWITCH));

    // The page must leave this view before the window shows it elsewhere.
    subscriptions_.push_back(source_tab.RegisterWillDeactivate(
        base::BindRepeating(&Preview::OnTabLeaving, base::Unretained(this))));
    subscriptions_.push_back(source_tab.RegisterWillDetach(base::BindRepeating(
        &Preview::OnTabDetaching, base::Unretained(this))));
    subscriptions_.push_back(tab.RegisterWillDetach(base::BindRepeating(
        &Preview::OnTabDetaching, base::Unretained(this))));
    subscriptions_.push_back(tab.RegisterWillDiscardContents(
        base::BindRepeating(&Preview::OnTabDiscarding,
                            base::Unretained(this))));
    subscriptions_.push_back(tab.RegisterSplitChanged(base::BindRepeating(
        &Preview::OnSplitChanged, base::Unretained(this))));

    UpdateHeader();
    SetBounds(bounds);
    widget_->ShowInactive();
    click_widget_->ShowInactive();
    animation_.Start();
    if (!web_contents()->IsLoading()) {
      ScheduleSnapshot();
    }
  }

  ~Preview() override {
    animation_.Stop();
    capture_timer_.Stop();
    // The latest look of the page, also of one still loading.
    TakeSnapshot();
    subscriptions_.clear();
    click_widget_.reset();
    if (web_contents()) {
      content::HostZoomMap::GetForWebContents(web_contents())
          ->ClearTemporaryZoomLevel(
              web_contents()->GetPrimaryMainFrame()->GetGlobalId());
    }
    web_view_->SetWebContents(nullptr);
    web_view_ = nullptr;
    favicon_ = nullptr;
    title_ = nullptr;
    bar_ = nullptr;
    widget_.reset();
  }

  tabs::TabInterface* tab() { return tab_.get(); }

  void SetBounds(const gfx::Rect& bounds) {
    widget_->SetBounds(bounds);
    gfx::Rect page = web_view_->bounds();
    page.Offset(bounds.OffsetFromOrigin());
    click_widget_->SetBounds(page);
  }

  // content::WebContentsObserver:
  void RenderFrameHostChanged(content::RenderFrameHost* old_host,
                              content::RenderFrameHost* new_host) override {
    ApplyZoom();
  }
  void DidFinishNavigation(content::NavigationHandle* handle) override {
    ApplyZoom();
  }
  void TitleWasSet(content::NavigationEntry* entry) override { UpdateHeader(); }
  void DidStopLoading() override {
    UpdateHeader();
    ScheduleSnapshot();
  }

  // views::AnimationDelegateViews:
  void AnimationProgressed(const gfx::Animation* animation) override {
    SetRemaining(1 - animation->GetCurrentValue());
  }
  void AnimationEnded(const gfx::Animation* animation) override { PostClose(); }

 private:
  void ScheduleSnapshot() {
    capture_timer_.Start(FROM_HERE, kPaintDelay, this, &Preview::TakeSnapshot);
  }

  // The tab's card on the canvas shows what the preview shows.
  void TakeSnapshot() {
    auto* layout = ninja_layout::WindowLayoutController::From(
        &controller_->browser_.get());
    if (layout && web_contents() &&
        web_contents()->CompletedFirstVisuallyNonEmptyPaint()) {
      layout->CaptureSnapshot(web_contents());
    }
  }

  // Zoom for this view of the page only; the saved zoom of the site stays.
  void ApplyZoom() {
    content::HostZoomMap::GetForWebContents(web_contents())
        ->SetTemporaryZoomLevel(
            web_contents()->GetPrimaryMainFrame()->GetGlobalId(),
            blink::ZoomFactorToZoomLevel(kWidth / kPageLayoutWidth));
  }

  void UpdateHeader() {
    title_->SetText(web_contents()->GetTitle());
    auto* driver =
        favicon::ContentFaviconDriver::FromWebContents(web_contents());
    if (driver && !driver->GetFavicon().IsEmpty()) {
      favicon_->SetImage(ui::ImageModel::FromImage(driver->GetFavicon()));
    }
  }

  void SetRemaining(double fraction) {
    bar_->SetBounds(kBorder, kBorder + kHeaderHeight,
                    static_cast<int>(kWidth * fraction), kBarHeight);
  }

  // The countdown starts over once the pointer is gone.
  void SetHovered(bool hovered) {
    animation_.Stop();
    SetRemaining(1);
    if (!hovered) {
      animation_.Start();
    }
  }

  // Posted: both destroy this.
  void PostSwitch() {
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE,
        base::BindOnce(&NewTabPreviewController::SwitchToPreviewedTab,
                       controller_->weak_factory_.GetWeakPtr()));
  }
  void PostClose() {
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&NewTabPreviewController::Close,
                                  controller_->weak_factory_.GetWeakPtr()));
  }

  void OnTabLeaving(tabs::TabInterface* tab) { controller_->Close(); }
  void OnTabDetaching(tabs::TabInterface* tab,
                      tabs::TabInterface::DetachReason reason) {
    controller_->Close();
  }
  void OnTabDiscarding(tabs::TabInterface* tab,
                       content::WebContents* old_contents,
                       content::WebContents* new_contents) {
    controller_->Close();
  }
  void OnSplitChanged(tabs::TabInterface* tab,
                      std::optional<split_tabs::SplitTabId> split) {
    controller_->Close();
  }

  const raw_ref<NewTabPreviewController> controller_;
  base::WeakPtr<tabs::TabInterface> tab_;
  std::unique_ptr<views::Widget> widget_;
  std::unique_ptr<views::Widget> click_widget_;
  raw_ptr<views::ImageView> favicon_ = nullptr;
  raw_ptr<views::Label> title_ = nullptr;
  raw_ptr<views::View> bar_ = nullptr;
  raw_ptr<views::WebView> web_view_ = nullptr;
  gfx::LinearAnimation animation_{
      kLifetime, gfx::LinearAnimation::kDefaultFrameRate, this};
  std::vector<base::CallbackListSubscription> subscriptions_;
  base::OneShotTimer capture_timer_;
};

NewTabPreviewController::NewTabPreviewController(
    BrowserWindowInterface& browser,
    views::View& contents_area)
    : browser_(browser) {
  active_tab_subscription_ = browser.RegisterActiveTabDidChange(
      base::BindRepeating(&NewTabPreviewController::OnActiveTabChanged,
                          base::Unretained(this)));
  if (auto* layout =
          ninja_layout::WindowLayoutController::From(&browser)) {
    layout_subscription_ = layout->AddModeChangedCallback(base::BindRepeating(
        &NewTabPreviewController::OnLayoutChanged, base::Unretained(this)));
  }
  contents_area_observation_.Observe(&contents_area);
  widget_observation_.Observe(contents_area.GetWidget());
  OnActiveTabChanged(&browser);
}

NewTabPreviewController::~NewTabPreviewController() {
  Close();
}

void NewTabPreviewController::DidOpenRequestedURL(
    content::WebContents* new_contents,
    content::RenderFrameHost* source_render_frame_host,
    const GURL& url,
    const content::Referrer& referrer,
    WindowOpenDisposition disposition,
    ui::PageTransition transition,
    bool started_from_context_menu,
    bool renderer_initiated) {
  if (disposition != WindowOpenDisposition::kNewBackgroundTab ||
      started_from_context_menu || !renderer_initiated) {
    return;
  }
  // The tab may not be in the strip yet, and more links may follow.
  pending_contents_ = new_contents->GetWeakPtr();
  debounce_timer_.Start(FROM_HERE, kDebounce, this,
                        &NewTabPreviewController::ShowPending);
}

void NewTabPreviewController::OnViewBoundsChanged(views::View* observed_view) {
  if (!preview_) {
    return;
  }
  gfx::Rect bounds = observed_view->GetBoundsInScreen();
  bounds.Inset(kMargin);
  preview_->SetBounds(gfx::Rect(bounds.right() - kSize.width(),
                                bounds.bottom() - kSize.height(),
                                kSize.width(), kSize.height()));
}

void NewTabPreviewController::OnViewIsDeleting(views::View* observed_view) {
  Close();
  contents_area_observation_.Reset();
}

void NewTabPreviewController::OnWidgetBoundsChanged(
    views::Widget* widget,
    const gfx::Rect& new_bounds) {
  if (contents_area_observation_.IsObserving()) {
    OnViewBoundsChanged(contents_area_observation_.GetSource());
  }
}

void NewTabPreviewController::OnWidgetDestroying(views::Widget* widget) {
  Close();
  widget_observation_.Reset();
}

void NewTabPreviewController::OnActiveTabChanged(
    BrowserWindowInterface* browser) {
  debounce_timer_.Stop();
  Observe(browser->GetTabStripModel()->GetActiveWebContents());
}

void NewTabPreviewController::OnLayoutChanged() {
  if (!IsCanvasCardOpen()) {
    debounce_timer_.Stop();
    Close();
  }
}

bool NewTabPreviewController::IsCanvasCardOpen() const {
  auto* layout = ninja_layout::WindowLayoutController::From(&browser_.get());
  return layout && layout->mode() == ninja_layout::LayoutMode::kCanvas &&
         layout->card_view() !=
             ninja_layout::WindowLayoutController::CardView::kNone;
}

void NewTabPreviewController::ShowPending() {
  if (!IsCanvasCardOpen() || !pending_contents_ || !contents_area_observation_.IsObserving() ||
      !widget_observation_.IsObserving() || !web_contents()) {
    return;
  }
  TabStripModel* model = browser_->GetTabStripModel();
  if (model->GetIndexOfWebContents(pending_contents_.get()) ==
      TabStripModel::kNoTab) {
    return;
  }
  auto* tab = tabs::TabInterface::GetFromContents(pending_contents_.get());
  auto* source_tab = tabs::TabInterface::GetFromContents(web_contents());
  // Nothing to preview if the tab is already on screen.
  if (tab == source_tab || tab->IsVisible() || !source_tab->IsActivated()) {
    return;
  }
  Close();
  preview_ = std::make_unique<Preview>(*this, *source_tab, *tab,
                                       *widget_observation_.GetSource(),
                                       gfx::Rect(kSize));
  OnViewBoundsChanged(contents_area_observation_.GetSource());
}

void NewTabPreviewController::SwitchToPreviewedTab() {
  if (!preview_ || !preview_->tab()) {
    return;
  }
  tabs::TabInterface* tab = preview_->tab();
  Close();
  TabStripModel* model = browser_->GetTabStripModel();
  const int index = model->GetIndexOfTab(tab);
  if (index != TabStripModel::kNoTab) {
    model->ActivateTabAt(index);
  }
}

void NewTabPreviewController::Close() {
  preview_.reset();
}
