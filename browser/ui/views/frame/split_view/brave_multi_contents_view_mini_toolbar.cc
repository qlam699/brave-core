/* Copyright (c) 2025 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/views/frame/split_view/brave_multi_contents_view_mini_toolbar.h"

#include <memory>
#include <string>

#include "base/check.h"
#include "base/feature_list.h"
#include "base/functional/bind.h"
#include "brave/app/vector_icons/vector_icons.h"
#include "brave/browser/ui/brave_scheme_utils.h"
#include "brave/browser/ui/sidebar/sidebar_controller.h"
#include "brave/browser/ui/sidebar/sidebar_web_panel_controller.h"
#include "brave/browser/ui/views/frame/split_view/brave_contents_container_outline.h"
#include "brave/components/containers/buildflags/buildflags.h"
#include "brave/components/vector_icons/vector_icons.h"
#include "brave/grit/brave_generated_resources.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/navigator/browser_navigator.h"
#include "chrome/browser/ui/navigator/browser_navigator_params.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/contents_container_outline.h"
#include "chrome/browser/ui/views/frame/contents_web_view.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/window_open_disposition.mojom.h"
#include "ui/base/page_transition_types.h"
#include "ui/base/ui_base_features.h"
#include "ui/color/color_id.h"
#include "ui/events/event.h"
#include "ui/gfx/vector_icon_types.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/flex_layout.h"
#include "url/gurl.h"

#if BUILDFLAG(ENABLE_CONTAINERS)
#include "brave/browser/containers/container_specifier_utils.h"
#include "brave/components/containers/content/browser/storage_partition_utils.h"
#include "brave/components/containers/core/browser/container_specifier.h"
#include "brave/components/containers/core/common/features.h"
#endif

namespace {
// Upstream keeps its own copy of this file-local, so we cannot share it. The
// notch radius we do share: it belongs to the outline, which draws it.
constexpr int kMiniToolbarContentPadding = 4;

int GetMiniToolbarIconSize() {
  return features::IsRoundedIconsEnabled() ? 14 : 16;
}

void SetButtonTooltipAndAccessibleName(views::ImageButton* button,
                                       int string_id) {
  const std::u16string label = l10n_util::GetStringUTF16(string_id);
  button->SetAccessibleName(label);
  button->SetTooltipText(label);
}

void ConfigureWebPanelActionButton(views::ImageButton* button,
                                   int tooltip_string_id) {
  SetButtonTooltipAndAccessibleName(button, tooltip_string_id);
  button->SetProperty(
      views::kFlexBehaviorKey,
      views::FlexSpecification(views::MinimumFlexSizeRule::kPreferred,
                               views::MaximumFlexSizeRule::kPreferred)
          .WithOrder(1));
  views::InstallCircleHighlightPathGenerator(button);
  button->SetInstallFocusRingOnFocus(false);
  views::FocusRing::Remove(button);
  button->SetFocusBehavior(views::View::FocusBehavior::ACCESSIBLE_ONLY);
  button->SetVisible(false);
}
}  // namespace

// Declared by chromium_src/chrome/browser/ui/views/frame/
// contents_container_view.cc so that upstream's constructor builds our toolbar
// from the start, instead of us replacing the one it would have created.
std::unique_ptr<MultiContentsViewMiniToolbar> CreateBraveMiniToolbar(
    BrowserView* browser_view,
    ContentsWebView* contents_view) {
  return std::make_unique<BraveMultiContentsViewMiniToolbar>(browser_view,
                                                             contents_view);
}

// static
const gfx::VectorIcon& MultiContentsViewMiniToolbar::GetMoreVerticalIcon() {
  return kLeoMoreVerticalIcon;
}

// static
BraveMultiContentsViewMiniToolbar* BraveMultiContentsViewMiniToolbar::From(
    MultiContentsViewMiniToolbar* toolbar) {
  return static_cast<BraveMultiContentsViewMiniToolbar*>(toolbar);
}

BraveMultiContentsViewMiniToolbar::BraveMultiContentsViewMiniToolbar(
    BrowserView* browser_view,
    ContentsWebView* web_view)
    : MultiContentsViewMiniToolbar(browser_view, web_view) {
  const int icon_size = GetMiniToolbarIconSize();

  back_button_ = AddChildViewAt(
      views::CreateVectorImageButtonWithNativeTheme(
          base::BindRepeating(&BraveMultiContentsViewMiniToolbar::GoBack,
                              base::Unretained(this)),
          features::IsRoundedIconsEnabled()
              ? vector_icons::kArrowBackIcon
              : vector_icons::kBackArrowChromeRefreshOldIcon,
          icon_size, kColorMultiContentsViewMiniToolbarForeground),
      0);
  ConfigureWebPanelActionButton(back_button_, IDS_TOOLTIP_BACK);
  back_button_->SetFlipCanvasOnPaintForRTLUI(true);

  forward_button_ = AddChildViewAt(
      views::CreateVectorImageButtonWithNativeTheme(
          base::BindRepeating(&BraveMultiContentsViewMiniToolbar::GoForward,
                              base::Unretained(this)),
          features::IsRoundedIconsEnabled()
              ? vector_icons::kArrowForwardIcon
              : vector_icons::kForwardArrowChromeRefreshOldIcon,
          icon_size, kColorMultiContentsViewMiniToolbarForeground),
      1);
  ConfigureWebPanelActionButton(forward_button_, IDS_TOOLTIP_FORWARD);
  forward_button_->SetFlipCanvasOnPaintForRTLUI(true);

  reload_button_ = AddChildViewAt(
      views::CreateVectorImageButton(
          base::BindRepeating(&BraveMultiContentsViewMiniToolbar::ReloadOrStop,
                              base::Unretained(this))),
      2);
  ConfigureWebPanelActionButton(reload_button_, IDS_TOOLTIP_RELOAD);
  UpdateReloadButton(/*is_loading=*/false);

  const size_t close_index = GetIndexOf(close_button_).value();
  open_in_tab_button_ = AddChildViewAt(
      views::CreateVectorImageButtonWithNativeTheme(
          base::BindRepeating(&BraveMultiContentsViewMiniToolbar::OpenInTab,
                              base::Unretained(this)),
          kLeoOpenInTabIcon, icon_size,
          kColorMultiContentsViewMiniToolbarForeground),
      close_index);
  ConfigureWebPanelActionButton(open_in_tab_button_,
                                IDS_SIDEBAR_ITEM_CONTEXT_MENU_OPEN_IN_TAB);

  brave_web_contents_attached_subscription_ =
      web_view->AddWebContentsAttachedCallback(base::BindRepeating(
          &BraveMultiContentsViewMiniToolbar::OnWebContentsAttached,
          base::Unretained(this)));
  brave_web_contents_detached_subscription_ =
      web_view->AddWebContentsDetachedCallback(base::BindRepeating(
          &BraveMultiContentsViewMiniToolbar::OnWebContentsDetached,
          base::Unretained(this)));

  Observe(web_view->web_contents());
  UpdateNavigationControls();
}

BraveMultiContentsViewMiniToolbar::~BraveMultiContentsViewMiniToolbar() =
    default;

void BraveMultiContentsViewMiniToolbar::SetAlwaysShowDomain(
    bool always_show_domain) {
  always_show_domain_ = always_show_domain;
}

void BraveMultiContentsViewMiniToolbar::SetStyle(Style style) {
  if (style_ == style) {
    return;
  }

  style_ = style;

  // A web panel is not a tab the user manages from the strip, so closing it has
  // to go through the panel controller: that animates the panel out and leaves
  // no "recently closed" entry for its pinned tab.
  if (style_ == Style::kWebPanel) {
    close_button_->SetCallback(
        base::BindRepeating(&BraveMultiContentsViewMiniToolbar::CloseWebPanel,
                            base::Unretained(this)));
    // Do not draw a circular focus-ring border around the web-panel close
    // button; the 2px outline already frames the mini toolbar cleanly.
    close_button_->SetInstallFocusRingOnFocus(false);
    views::FocusRing::Remove(close_button_);
    close_button_->SetFocusBehavior(views::View::FocusBehavior::ACCESSIBLE_ONLY);
  } else {
    close_button_->SetCallback(
        base::BindRepeating(&MultiContentsViewMiniToolbar::CloseCurrentView,
                            base::Unretained(this)));
  }
}

void BraveMultiContentsViewMiniToolbar::UpdateContents() {
  MultiContentsViewMiniToolbar::UpdateContents();

  // Display as brave scheme.
  std::u16string domain{domain_label_->GetText()};
  if (brave_utils::ReplaceChromeToBraveScheme(domain)) {
    domain_label_->SetText(domain);
  }

  UpdateNavigationControls();
}

void BraveMultiContentsViewMiniToolbar::UpdateState(bool is_active,
                                                    bool is_highlighted) {
  const bool domain_visible = !is_active || always_show_domain_;
  MultiContentsViewMiniToolbar::UpdateState(!domain_visible, is_highlighted);

  if (!GetVisible()) {
    return;
  }

  is_active_ = is_active;

  const bool is_web_panel = style_ == Style::kWebPanel;
  back_button_->SetVisible(is_web_panel);
  forward_button_->SetVisible(is_web_panel);
  reload_button_->SetVisible(is_web_panel);
  open_in_tab_button_->SetVisible(is_web_panel);
  if (is_web_panel) {
    UpdateNavigationControls();
  }

  // A standalone contents area is not closable from here; it is the whole tab.
  close_button_->SetVisible(style_ != Style::kStandalone);

  // The leading margin must clear the curved inner side when the favicon or
  // web-panel navigation controls are displayed.
  const int leading_margin = (domain_visible || is_web_panel)
                                 ? ContentsContainerOutline::kCornerRadius * 2
                                 : ContentsContainerOutline::kCornerRadius +
                                       kMiniToolbarContentPadding;

  // Without a split border, the trailing child needs its own padding.
  int trailing_margin = ContentsContainerOutline::kCornerRadius;
  int bottom_margin = kMiniToolbarContentPadding;
  if (UsesSplitBorder()) {
    // Otherwise clear the ring that BraveContentsContainerOutline strokes down
    // this side.
    using OutlineStyle = BraveContentsContainerOutline::Style;
    const OutlineStyle outline_style =
        style_ == Style::kWebPanel
            ? OutlineStyle::kWebPanel
            : (is_active_ ? OutlineStyle::kSplitActive
                          : OutlineStyle::kSplitInactive);
    const int stroke =
        BraveContentsContainerOutline::GetStrokeThickness(outline_style);
    if (style_ == Style::kWebPanel) {
      trailing_margin = kMiniToolbarContentPadding + stroke;
      bottom_margin = kMiniToolbarContentPadding + stroke;
    } else {
      trailing_margin = domain_visible ? stroke : stroke * 2;
    }
  }

  static_cast<views::FlexLayout*>(GetLayoutManager())
      ->SetInteriorMargin(gfx::Insets::TLBR(
          ContentsContainerOutline::kCornerRadius + kMiniToolbarContentPadding,
          leading_margin, bottom_margin, trailing_margin));
}

void BraveMultiContentsViewMiniToolbar::DidStartLoading() {
  UpdateNavigationControls();
}

void BraveMultiContentsViewMiniToolbar::DidStopLoading() {
  UpdateNavigationControls();
}

void BraveMultiContentsViewMiniToolbar::NavigationEntryCommitted(
    const content::LoadCommittedDetails& load_details) {
  UpdateNavigationControls();
}

void BraveMultiContentsViewMiniToolbar::NavigationListPruned(
    const content::PrunedDetails& pruned_details) {
  UpdateNavigationControls();
}

void BraveMultiContentsViewMiniToolbar::NavigationEntriesDeleted() {
  UpdateNavigationControls();
}

void BraveMultiContentsViewMiniToolbar::WebContentsDestroyed() {
  Observe(nullptr);
  UpdateNavigationControls();
}

bool BraveMultiContentsViewMiniToolbar::UsesSplitBorder() const {
  return style_ != Style::kStandalone;
}

void BraveMultiContentsViewMiniToolbar::OnWebContentsAttached(
    views::WebView* web_view) {
  Observe(web_view->web_contents());
  UpdateNavigationControls();
}

void BraveMultiContentsViewMiniToolbar::OnWebContentsDetached(
    views::WebView* web_view) {
  Observe(nullptr);
  UpdateNavigationControls();
}

void BraveMultiContentsViewMiniToolbar::UpdateNavigationControls() {
  if (!back_button_ || !forward_button_ || !reload_button_ ||
      !open_in_tab_button_) {
    return;
  }

  content::WebContents* const contents =
      MultiContentsViewMiniToolbar::web_contents_;
  if (web_contents() != contents) {
    Observe(contents);
  }

  if (!contents) {
    back_button_->SetEnabled(false);
    forward_button_->SetEnabled(false);
    reload_button_->SetEnabled(false);
    open_in_tab_button_->SetEnabled(false);
    if (reload_button_shows_stop_) {
      UpdateReloadButton(/*is_loading=*/false);
    }
    return;
  }

  content::NavigationController& controller = contents->GetController();
  back_button_->SetEnabled(controller.CanGoBack());
  forward_button_->SetEnabled(controller.CanGoForward());
  reload_button_->SetEnabled(true);

  const bool is_loading = contents->IsLoading();
  if (is_loading != reload_button_shows_stop_) {
    UpdateReloadButton(is_loading);
  }

  const bool has_valid_url = contents->GetVisibleURL().is_valid() ||
                             contents->GetLastCommittedURL().is_valid();
  open_in_tab_button_->SetEnabled(has_valid_url);
}

void BraveMultiContentsViewMiniToolbar::UpdateReloadButton(bool is_loading) {
  reload_button_shows_stop_ = is_loading;
  const gfx::VectorIcon& icon =
      is_loading ? (features::IsRoundedIconsEnabled()
                        ? kCloseIcon
                        : kNavigateStopChromeRefreshOldIcon)
                 : (features::IsRoundedIconsEnabled()
                        ? vector_icons::kRefreshIcon
                        : vector_icons::kReloadChromeRefreshOldIcon);
  views::SetImageFromVectorIconWithColor(
      reload_button_, icon, GetMiniToolbarIconSize(),
      {kColorMultiContentsViewMiniToolbarForeground, ui::kColorIconDisabled});
  SetButtonTooltipAndAccessibleName(
      reload_button_, is_loading ? IDS_TOOLTIP_STOP : IDS_TOOLTIP_RELOAD);
}

void BraveMultiContentsViewMiniToolbar::GoBack() {
  content::WebContents* const contents =
      MultiContentsViewMiniToolbar::web_contents_;
  if (contents && contents->GetController().CanGoBack()) {
    contents->GetController().GoBack();
  }
}

void BraveMultiContentsViewMiniToolbar::GoForward() {
  content::WebContents* const contents =
      MultiContentsViewMiniToolbar::web_contents_;
  if (contents && contents->GetController().CanGoForward()) {
    contents->GetController().GoForward();
  }
}

void BraveMultiContentsViewMiniToolbar::ReloadOrStop(const ui::Event& event) {
  content::WebContents* const contents =
      MultiContentsViewMiniToolbar::web_contents_;
  if (!contents) {
    return;
  }

  if (contents->IsLoading()) {
    contents->Stop();
    return;
  }

  const content::ReloadType reload_type =
      event.IsShiftDown() || event.IsControlDown()
          ? content::ReloadType::BYPASSING_CACHE
          : content::ReloadType::NORMAL;
  contents->GetController().Reload(reload_type, /*check_for_repost=*/true);
}

void BraveMultiContentsViewMiniToolbar::OpenInTab() {
  content::WebContents* const contents =
      MultiContentsViewMiniToolbar::web_contents_;
  if (!contents) {
    return;
  }

  GURL url = contents->GetVisibleURL();
  if (!url.is_valid()) {
    url = contents->GetLastCommittedURL();
  }
  if (!url.is_valid()) {
    return;
  }

  Profile* const profile = browser_view_->GetProfile();
  NavigateParams params(profile, url, ui::PAGE_TRANSITION_LINK);
  params.disposition = ui::mojom::WindowOpenDisposition::kNewForegroundTab;
  params.browser = browser_view_->browser();
#if BUILDFLAG(ENABLE_CONTAINERS)
  if (base::FeatureList::IsEnabled(containers::features::kContainers)) {
    const std::string container_id =
        containers::GetContainerIdForWebContents(contents);
    if (!container_id.empty()) {
      params.storage_partition_config =
          containers::GetStoragePartitionConfigForContainerSpecifier(
              profile, containers::ContainerId(container_id));
    }
  }
#endif
  Navigate(&params);
  CloseWebPanel();
}

void BraveMultiContentsViewMiniToolbar::CloseWebPanel() {
  auto* sidebar_controller =
      sidebar::SidebarController::From(browser_view_->browser());
  CHECK(sidebar_controller);
  auto* web_panel_controller = sidebar_controller->GetWebPanelController();
  CHECK(web_panel_controller);
  web_panel_controller->CloseWebPanel();
}

BEGIN_METADATA(BraveMultiContentsViewMiniToolbar)
END_METADATA
