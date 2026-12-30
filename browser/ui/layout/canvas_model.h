/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_LAYOUT_CANVAS_MODEL_H_
#define BRAVE_BROWSER_UI_LAYOUT_CANVAS_MODEL_H_

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ui/gfx/geometry/point_f.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/gfx/geometry/size_f.h"
#include "ui/gfx/geometry/vector2d_f.h"

// The parts of the canvas layout that need no UI. "World" coordinates are the
// canvas plane; "view" coordinates are pixels of the canvas view.
namespace ninja_layout {

inline constexpr gfx::SizeF kCardSize(320, 212);
inline constexpr float kCardGap = 32;
inline constexpr float kMinZoom = 0.1f;
inline constexpr float kMaxZoom = 2.0f;

struct CanvasViewport {
  // View position of the world origin.
  gfx::Vector2dF pan{kCardGap, kCardGap};
  float zoom = 1.0f;

  gfx::PointF ViewToWorld(const gfx::PointF& point) const;
  gfx::RectF WorldToView(const gfx::RectF& rect) const;
  // Multiplies the zoom, keeping what is under `view_point` in place.
  void ZoomAt(const gfx::PointF& view_point, float factor);
  // Centres all of `rects`, zooming out as far as needed but never past 100%.
  void ShowAll(const std::vector<gfx::RectF>& rects,
               const gfx::SizeF& view_size);
};

// The first free grid slot, reading left to right and top to bottom.
gfx::PointF FindFreeSlot(const std::vector<gfx::RectF>& occupied);

// What is saved for the card of one tab.
struct CardState {
  // Names the snapshot file.
  std::string id;
  std::optional<gfx::PointF> position;
  // Position of the tab's stack. Kept on the member tabs because group ids
  // change when a session is restored.
  std::optional<gfx::PointF> stack_position;
};

// The formats are persisted in session files; do not change them.
std::string SerializeCardState(const CardState& state);
std::optional<CardState> ParseCardState(std::string_view value);
std::string SerializeViewport(const CanvasViewport& viewport);
std::optional<CanvasViewport> ParseViewport(std::string_view value);

}  // namespace ninja_layout

#endif  // BRAVE_BROWSER_UI_LAYOUT_CANVAS_MODEL_H_
