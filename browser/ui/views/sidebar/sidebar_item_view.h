/* Copyright (c) 2021 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at http://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_VIEWS_SIDEBAR_SIDEBAR_ITEM_VIEW_H_
#define BRAVE_BROWSER_UI_VIEWS_SIDEBAR_SIDEBAR_ITEM_VIEW_H_

#include <string>

#include "base/memory/raw_ptr.h"
#include "brave/browser/ui/views/sidebar/sidebar_button_view.h"
#include "ui/base/models/image_model.h"

namespace views {
class ImageView;
}  // namespace views

class SidebarItemView : public SidebarButtonView {
  METADATA_HEADER(SidebarItemView, SidebarButtonView)
 public:
  enum class AudioIndicator {
    kNone,
    kPlaying,
    kMuted,
  };

  explicit SidebarItemView(const std::u16string& accessible_name);
  ~SidebarItemView() override;

  SidebarItemView(const SidebarItemView&) = delete;
  SidebarItemView operator=(const SidebarItemView&) = delete;

  void SetActiveState(bool active);
  void SetHasLivePanel(bool has_live_panel);
  void SetPanelFrozen(bool frozen);
  void SetAudioIndicator(AudioIndicator indicator);
  // Empty `icon` hides the badge. Used for web-panel items so the sidebar
  // shows the container captured when that item was added.
  void SetContainerIcon(const ui::ImageModel& icon);

  void DrawHorizontalBorder(bool top);
  void ClearHorizontalBorder();

  bool IsShowingAudioIndicatorForTesting() const;
  bool IsAudioIndicatorMutedForTesting() const;
  bool IsShowingContainerIconForTesting() const;
  bool IsPanelFrozenForTesting() const;

  // SidebarButtonView overrides:
  void OnPaintBorder(gfx::Canvas* canvas) override;
  bool IsTriggerableEvent(const ui::Event& e) override;
  void StateChanged(ButtonState old_state) override;
  void OnThemeChanged() override;
  void Layout(PassKey) override;

 private:
  void UpdateAudioIndicatorView();
  void UpdateFrozenVisualState();
  void LayoutAudioIndicator();
  void LayoutContainerIcon();

  bool active_ = false;
  bool has_live_panel_ = false;
  bool is_panel_frozen_ = false;
  bool draw_horizontal_border_ = false;
  bool draw_horizontal_border_top_ = false;
  AudioIndicator audio_indicator_ = AudioIndicator::kNone;
  raw_ptr<views::ImageView> audio_indicator_view_ = nullptr;
  ui::ImageModel container_icon_;
  raw_ptr<views::ImageView> container_icon_view_ = nullptr;
};

#endif  // BRAVE_BROWSER_UI_VIEWS_SIDEBAR_SIDEBAR_ITEM_VIEW_H_
