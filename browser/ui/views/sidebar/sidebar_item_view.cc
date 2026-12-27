/* Copyright (c) 2021 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/views/sidebar/sidebar_item_view.h"

#include <algorithm>

#include "base/check.h"
#include "brave/app/vector_icons/vector_icons.h"
#include "brave/browser/ui/color/brave_color_id.h"
#include "cc/paint/paint_flags.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/views/event_utils.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/color/color_provider.h"
#include "ui/compositor/layer.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/geometry/size.h"
#include "ui/gfx/image/canvas_image_source.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/gfx/paint_vector_icon.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/view_class_properties.h"

namespace {

constexpr int kAudioIndicatorSize = 12;
constexpr int kAudioIndicatorIconSize = 10;
constexpr int kAudioIndicatorOverlap = 3;
constexpr int kContainerIconSize = 12;
constexpr int kContainerIconOverlap = 3;

class AudioIndicatorImageSource : public gfx::CanvasImageSource {
 public:
  AudioIndicatorImageSource(bool muted, SkColor background, SkColor icon_color)
      : gfx::CanvasImageSource(
            gfx::Size(kAudioIndicatorSize, kAudioIndicatorSize)),
        muted_(muted),
        background_(background),
        icon_color_(icon_color) {}

  AudioIndicatorImageSource(const AudioIndicatorImageSource&) = delete;
  AudioIndicatorImageSource& operator=(const AudioIndicatorImageSource&) =
      delete;
  ~AudioIndicatorImageSource() override = default;

  void Draw(gfx::Canvas* canvas) override {
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    flags.setColor(background_);
    flags.setStyle(cc::PaintFlags::kFill_Style);
    canvas->DrawCircle(
        gfx::PointF(kAudioIndicatorSize / 2.f, kAudioIndicatorSize / 2.f),
        kAudioIndicatorSize / 2.f, flags);

    const gfx::ImageSkia icon =
        gfx::CreateVectorIcon(muted_ ? kLeoVolumeOffIcon : kLeoVolumeOnIcon,
                              kAudioIndicatorIconSize, icon_color_);
    const int offset = (kAudioIndicatorSize - kAudioIndicatorIconSize) / 2;
    canvas->DrawImageInt(icon, offset, offset);
  }

 private:
  const bool muted_;
  const SkColor background_;
  const SkColor icon_color_;
};

}  // namespace

SidebarItemView::SidebarItemView(const std::u16string& accessible_name)
    : SidebarButtonView(accessible_name) {
  audio_indicator_view_ = AddChildView(std::make_unique<views::ImageView>());
  audio_indicator_view_->SetCanProcessEventsWithinSubtree(false);
  audio_indicator_view_->SetVisible(false);
  // LabelButton lays out its own image and label. Keep the badge out of that
  // pass so it can sit on top of the favicon instead of below it.
  audio_indicator_view_->SetProperty(views::kViewIgnoredByLayoutKey, true);
  // On Windows the favicon paints to a layer, so the badge needs its own layer
  // to composite above that favicon.
  audio_indicator_view_->SetPaintToLayer();
  audio_indicator_view_->layer()->SetFillsBoundsOpaquely(false);

  container_icon_view_ = AddChildView(std::make_unique<views::ImageView>());
  container_icon_view_->SetCanProcessEventsWithinSubtree(false);
  container_icon_view_->SetVisible(false);
  container_icon_view_->SetProperty(views::kViewIgnoredByLayoutKey, true);
  container_icon_view_->SetPaintToLayer();
  container_icon_view_->layer()->SetFillsBoundsOpaquely(false);
}

SidebarItemView::~SidebarItemView() = default;

void SidebarItemView::SetActiveState(bool active) {
  if (active_ == active) {
    if (active_) {
      // Re-apply the ink drop in case it was reset when the view was hidden
      // (e.g., after the sidebar was hidden and re-shown). SetHighlighted's
      // own guard makes this a no-op when the ink drop is already ACTIVATED.
      SetHighlighted(true);
    }

    // non-active same-state: skip to avoid HIDDEN→DEACTIVATED flash
    return;
  }
  active_ = active;
  SetHighlighted(active_);
  UpdateFrozenVisualState();
  if (has_live_panel_) {
    SchedulePaint();
  }
}

void SidebarItemView::SetHasLivePanel(bool has_live_panel) {
  if (has_live_panel_ == has_live_panel) {
    return;
  }
  has_live_panel_ = has_live_panel;
  if (!has_live_panel_) {
    is_panel_frozen_ = false;
  }
  UpdateFrozenVisualState();
  SchedulePaint();
}

void SidebarItemView::SetPanelFrozen(bool frozen) {
  const bool effective_frozen = frozen && has_live_panel_;
  if (is_panel_frozen_ == effective_frozen) {
    return;
  }
  is_panel_frozen_ = effective_frozen;
  UpdateFrozenVisualState();
  SchedulePaint();
}

void SidebarItemView::SetAudioIndicator(AudioIndicator indicator) {
  if (audio_indicator_ == indicator) {
    return;
  }

  audio_indicator_ = indicator;
  UpdateAudioIndicatorView();
}

void SidebarItemView::SetContainerIcon(const ui::ImageModel& icon) {
  container_icon_ = icon;
  if (!container_icon_view_) {
    return;
  }

  if (container_icon_.IsEmpty()) {
    container_icon_view_->SetVisible(false);
    return;
  }

  container_icon_view_->SetImage(container_icon_);
  container_icon_view_->SetImageSize(
      gfx::Size(kContainerIconSize, kContainerIconSize));
  container_icon_view_->SetVisible(true);
  LayoutContainerIcon();
}

void SidebarItemView::DrawHorizontalBorder(bool top) {
  DCHECK(!draw_horizontal_border_);

  draw_horizontal_border_ = true;
  draw_horizontal_border_top_ = top;
  SchedulePaint();
}

void SidebarItemView::ClearHorizontalBorder() {
  if (!draw_horizontal_border_) {
    return;
  }

  draw_horizontal_border_ = false;
  SchedulePaint();
}

bool SidebarItemView::IsShowingAudioIndicatorForTesting() const {
  return audio_indicator_ != AudioIndicator::kNone;
}

bool SidebarItemView::IsAudioIndicatorMutedForTesting() const {
  return audio_indicator_ == AudioIndicator::kMuted;
}

bool SidebarItemView::IsShowingContainerIconForTesting() const {
  return container_icon_view_ && container_icon_view_->GetVisible();
}

bool SidebarItemView::IsPanelFrozenForTesting() const {
  return is_panel_frozen_;
}

void SidebarItemView::OnPaintBorder(gfx::Canvas* canvas) {
  SidebarButtonView::OnPaintBorder(canvas);

  if (has_live_panel_) {
    // Draw a subtle indicator pill on the trailing edge of sidebar items that
    // currently keep a live web panel tab open (taller blue pill while
    // displayed, short blue pill when awake in background, muted slate pill
    // while frozen/sleeping).
    const float pill_width = active_ ? 3.f : 2.f;
    const float pill_height = active_ ? 14.f : 6.f;
    const float x = width() - pill_width - 1.f;
    const float y = (height() - pill_height) / 2.f;
    cc::PaintFlags pill_flags;
    pill_flags.setAntiAlias(true);
    pill_flags.setStyle(cc::PaintFlags::kFill_Style);
    const bool show_frozen_style = is_panel_frozen_ && !active_;
    pill_flags.setColor(show_frozen_style
                            ? SkColorSetARGB(0x99, 0x64, 0x74, 0x8B)
                            : SkColorSetRGB(0x0B, 0x57, 0xD0));
    canvas->DrawRoundRect(gfx::RectF(x, y, pill_width, pill_height),
                          pill_width / 2.f, pill_flags);
  }

  const ui::ColorProvider* color_provider = GetColorProvider();
  if (draw_horizontal_border_ && color_provider) {
    constexpr float kHorizontalBorderWidth = 2;
    gfx::Rect border_rect(GetLocalBounds());

    if (!draw_horizontal_border_top_) {
      border_rect.set_y(border_rect.bottom() - kHorizontalBorderWidth);
    }

    border_rect.set_height(kHorizontalBorderWidth);

    canvas->FillRect(border_rect,
                     color_provider->GetColor(kColorSidebarItemDragIndicator));
  }
}

bool SidebarItemView::IsTriggerableEvent(const ui::Event& e) {
  return e.type() == ui::EventType::kGestureTap ||
         e.type() == ui::EventType::kGestureTapDown ||
         event_utils::IsPossibleDispositionEvent(e);
}

void SidebarItemView::StateChanged(ButtonState old_state) {
  SidebarButtonView::StateChanged(old_state);

  // Set highlight state again. It seems DnD clears highlight state.
  if (GetState() == views::Button::STATE_NORMAL) {
    SetHighlighted(active_);
  }
}

void SidebarItemView::OnThemeChanged() {
  SidebarButtonView::OnThemeChanged();

  // TODO(simonhong): Need to check more why this only
  // gives hover color instead of activated color after
  // resetting ink drop config.
  SetHighlighted(active_);
  UpdateAudioIndicatorView();
}

void SidebarItemView::Layout(PassKey) {
  LayoutSuperclass<SidebarButtonView>(this);
  LayoutAudioIndicator();
  LayoutContainerIcon();
}

void SidebarItemView::UpdateFrozenVisualState() {
  views::View* icon_view = image_container_view();
  if (!icon_view) {
    return;
  }

  const bool show_dimmed = has_live_panel_ && is_panel_frozen_ && !active_;
  if (show_dimmed) {
    if (!icon_view->layer()) {
      icon_view->SetPaintToLayer();
      icon_view->layer()->SetFillsBoundsOpaquely(false);
    }
    icon_view->layer()->SetOpacity(0.55f);
  } else if (icon_view->layer()) {
    icon_view->layer()->SetOpacity(1.0f);
  }
}

void SidebarItemView::UpdateAudioIndicatorView() {
  if (!audio_indicator_view_) {
    return;
  }

  if (audio_indicator_ == AudioIndicator::kNone) {
    audio_indicator_view_->SetVisible(false);
    return;
  }

  const ui::ColorProvider* color_provider = GetColorProvider();
  if (!color_provider) {
    audio_indicator_view_->SetVisible(false);
    return;
  }

  audio_indicator_view_->SetImage(ui::ImageModel::FromImageSkia(
      gfx::CanvasImageSource::MakeImageSkia<AudioIndicatorImageSource>(
          audio_indicator_ == AudioIndicator::kMuted,
          color_provider->GetColor(kColorToolbar),
          color_provider->GetColor(kColorSidebarButtonBase))));
  audio_indicator_view_->SetVisible(true);
  LayoutAudioIndicator();
}

void SidebarItemView::LayoutAudioIndicator() {
  if (!audio_indicator_view_ || !audio_indicator_view_->GetVisible()) {
    return;
  }

  gfx::Rect icon_bounds = image_container_view()->bounds();
  if (icon_bounds.IsEmpty()) {
    icon_bounds =
        gfx::Rect((width() - SidebarButtonView::kExternalIconSize) / 2,
                  (height() - SidebarButtonView::kExternalIconSize) / 2,
                  SidebarButtonView::kExternalIconSize,
                  SidebarButtonView::kExternalIconSize);
  }

  const int x = std::clamp(
      icon_bounds.right() - kAudioIndicatorSize + kAudioIndicatorOverlap, 0,
      std::max(0, width() - kAudioIndicatorSize));
  const int y = std::clamp(icon_bounds.y() - kAudioIndicatorOverlap, 0,
                           std::max(0, height() - kAudioIndicatorSize));
  audio_indicator_view_->SetBounds(x, y, kAudioIndicatorSize,
                                   kAudioIndicatorSize);
}

void SidebarItemView::LayoutContainerIcon() {
  if (!container_icon_view_ || !container_icon_view_->GetVisible()) {
    return;
  }

  gfx::Rect icon_bounds = image_container_view()->bounds();
  if (icon_bounds.IsEmpty()) {
    icon_bounds =
        gfx::Rect((width() - SidebarButtonView::kExternalIconSize) / 2,
                  (height() - SidebarButtonView::kExternalIconSize) / 2,
                  SidebarButtonView::kExternalIconSize,
                  SidebarButtonView::kExternalIconSize);
  }

  const int x = std::clamp(icon_bounds.x() - kContainerIconOverlap, 0,
                           std::max(0, width() - kContainerIconSize));
  const int y = std::clamp(
      icon_bounds.bottom() - kContainerIconSize + kContainerIconOverlap, 0,
      std::max(0, height() - kContainerIconSize));
  container_icon_view_->SetBounds(x, y, kContainerIconSize, kContainerIconSize);
}

BEGIN_METADATA(SidebarItemView)
END_METADATA
