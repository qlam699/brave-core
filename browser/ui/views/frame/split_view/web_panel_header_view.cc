/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/views/frame/split_view/web_panel_header_view.h"

#include <memory>
#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "brave/components/vector_icons/vector_icons.h"
#include "chrome/browser/autocomplete/autocomplete_classifier_factory.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ssl/chrome_security_state_util.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/grit/generated_resources.h"
#include "components/omnibox/browser/autocomplete_classifier.h"
#include "components/omnibox/browser/autocomplete_match.h"
#include "components/security_state/core/security_state.h"
#include "components/strings/grit/components_strings.h"
#include "components/url_formatter/url_formatter.h"
#include "components/vector_icons/vector_icons.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/web_contents.h"
#include "third_party/metrics_proto/omnibox_event.pb.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/page_transition_types.h"
#include "ui/compositor/layer.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/geometry/rounded_corners_f.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/layout/box_layout.h"
#include "url/url_constants.h"

namespace {

constexpr int kHeight = 36;
constexpr int kButtonSize = 28;
constexpr int kIconSize = 16;
// Clear of the panel's resize handle, which lies over its inner edge.
constexpr int kSidePadding = 8;
constexpr int kSpacing = 4;

}  // namespace

// A click that gives the field focus selects the whole address.
class WebPanelHeaderView::AddressField : public views::Textfield {
  METADATA_HEADER(AddressField, views::Textfield)
 public:
  explicit AddressField(base::RepeatingClosure blurred)
      : blurred_(std::move(blurred)) {}

  // views::Textfield:
  bool OnMousePressed(const ui::MouseEvent& event) override {
    select_all_on_release_ = !HasFocus();
    return views::Textfield::OnMousePressed(event);
  }
  void OnMouseReleased(const ui::MouseEvent& event) override {
    views::Textfield::OnMouseReleased(event);
    if (std::exchange(select_all_on_release_, false) && !HasSelection()) {
      SelectAll(/*reversed=*/true);
    }
  }
  void OnBlur() override {
    views::Textfield::OnBlur();
    blurred_.Run();
  }

 private:
  base::RepeatingClosure blurred_;
  bool select_all_on_release_ = false;
};

BEGIN_METADATA(WebPanelHeaderView, AddressField)
END_METADATA

WebPanelHeaderView::WebPanelHeaderView(
    base::RepeatingClosure fullscreen_changed)
    : fullscreen_changed_(std::move(fullscreen_changed)) {
  // Without a layer it is painted under the canvas, which is a web page.
  SetPaintToLayer();
  // For the rounded corners.
  layer()->SetFillsBoundsOpaquely(false);
  auto* layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal,
      gfx::Insets::VH(0, kSidePadding), kSpacing));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);

  auto* reload = AddChildView(views::CreateVectorImageButtonWithNativeTheme(
      base::BindRepeating(&WebPanelHeaderView::Reload, base::Unretained(this)),
      kLeoReloadIcon, kIconSize, kColorToolbarButtonIcon));
  reload->SetPreferredSize(gfx::Size(kButtonSize, kButtonSize));
  reload->SetImageHorizontalAlignment(views::ImageButton::ALIGN_CENTER);
  reload->SetImageVerticalAlignment(views::ImageButton::ALIGN_MIDDLE);
  const std::u16string reload_text =
      l10n_util::GetStringUTF16(IDS_ACCNAME_RELOAD);
  reload->SetTooltipText(reload_text);
  reload->GetViewAccessibility().SetName(reload_text);

  security_icon_ = AddChildView(std::make_unique<views::ImageView>());

  address_ = AddChildView(std::make_unique<AddressField>(base::BindRepeating(
      &WebPanelHeaderView::ShowPageUrl, base::Unretained(this))));
  address_->SetController(this);
  address_->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_ACCNAME_LOCATION));
  layout->SetFlexForView(address_, 1);
}

WebPanelHeaderView::~WebPanelHeaderView() = default;

void WebPanelHeaderView::SetWebContents(content::WebContents* contents) {
  if (contents == web_contents()) {
    return;
  }
  Observe(contents);
  is_page_fullscreen_ = false;
  ShowPageUrl();
  UpdateSecurityIcon();
}

void WebPanelHeaderView::SetTopCornerRadius(float radius) {
  SetBackground(views::CreateRoundedRectBackground(
      kColorToolbar, gfx::RoundedCornersF(radius, radius, 0, 0)));
}

gfx::Size WebPanelHeaderView::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  return gfx::Size(0, kHeight);
}

void WebPanelHeaderView::ContentsChanged(views::Textfield* sender,
                                         const std::u16string& new_contents) {
  is_edited_ = true;
}

bool WebPanelHeaderView::HandleKeyEvent(views::Textfield* sender,
                                        const ui::KeyEvent& event) {
  if (event.type() != ui::EventType::kKeyPressed) {
    return false;
  }
  if (event.key_code() == ui::VKEY_RETURN) {
    Navigate();
    return true;
  }
  if (event.key_code() == ui::VKEY_ESCAPE) {
    ShowPageUrl();
    address_->SelectAll(/*reversed=*/true);
    return true;
  }
  return false;
}

void WebPanelHeaderView::DidFinishNavigation(
    content::NavigationHandle* handle) {
  // Leaves alone what the user is typing.
  if (handle->IsInPrimaryMainFrame() && handle->HasCommitted() &&
      !(address_->HasFocus() && is_edited_)) {
    ShowPageUrl();
  }
}

void WebPanelHeaderView::DidChangeVisibleSecurityState() {
  UpdateSecurityIcon();
}

void WebPanelHeaderView::DidToggleFullscreenModeForTab(bool entered_fullscreen,
                                                       bool will_resize) {
  is_page_fullscreen_ = entered_fullscreen;
  fullscreen_changed_.Run();
}

void WebPanelHeaderView::Reload() {
  if (web_contents()) {
    web_contents()->GetController().Reload(content::ReloadType::NORMAL,
                                           /*check_for_repost=*/true);
  }
}

void WebPanelHeaderView::Navigate() {
  if (!web_contents()) {
    return;
  }
  AutocompleteMatch match;
  AutocompleteClassifierFactory::GetForProfile(
      Profile::FromBrowserContext(web_contents()->GetBrowserContext()))
      ->Classify(AutocompleteMatch::SanitizeString(
                     std::u16string(address_->GetText())),
                 false, false, metrics::OmniboxEventProto::INVALID_SPEC, &match,
                 nullptr);
  // A pasted script must not run in the page.
  if (!match.destination_url.is_valid() ||
      match.destination_url.SchemeIs(url::kJavaScriptScheme)) {
    return;
  }
  content::NavigationController::LoadURLParams params(match.destination_url);
  params.transition_type = ui::PageTransitionFromInt(
      match.transition | ui::PAGE_TRANSITION_FROM_ADDRESS_BAR);
  web_contents()->GetController().LoadURLWithParams(params);
  web_contents()->Focus();
}

void WebPanelHeaderView::ShowPageUrl() {
  std::u16string url;
  if (web_contents()) {
    // The scheme stays, as this is all the panel shows of the origin.
    url = url_formatter::FormatUrl(
        web_contents()->GetVisibleURL(), url_formatter::kFormatUrlOmitNothing,
        base::UnescapeRule::NORMAL, nullptr, nullptr, nullptr);
  }
  address_->SetText(url);
  is_edited_ = false;
  // A long address shows its start, where the site is.
  address_->SetSelectedRange(gfx::Range(0));
}

void WebPanelHeaderView::UpdateSecurityIcon() {
  const bool secure = web_contents() &&
                      chrome_security_state::GetSecurityLevel(web_contents()) ==
                          security_state::SECURE;
  security_icon_->SetImage(ui::ImageModel::FromVectorIcon(
      secure ? vector_icons::kLockIcon : kLeoWarningTriangleOutlineIcon,
      kColorToolbarButtonIcon, kIconSize));
}

BEGIN_METADATA(WebPanelHeaderView)
END_METADATA
