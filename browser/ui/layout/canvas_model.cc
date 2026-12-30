/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/layout/canvas_model.h"

#include <algorithm>
#include <cmath>

#include "base/strings/strcat.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_split.h"

namespace ninja_layout {

namespace {

constexpr int kColumns = 4;

std::string FormatNumber(float value) {
  return base::NumberToString(static_cast<double>(value));
}

std::optional<float> ParseNumber(std::string_view text) {
  double value = 0;
  if (!base::StringToDouble(text, &value) || !std::isfinite(value)) {
    return std::nullopt;
  }
  return static_cast<float>(value);
}

std::string FormatPoint(const std::optional<gfx::PointF>& point) {
  return point ? base::StrCat(
                     {FormatNumber(point->x()), ",", FormatNumber(point->y())})
               : std::string();
}

std::optional<gfx::PointF> ParsePoint(std::string_view text) {
  const auto parts = base::SplitStringPiece(text, ",", base::KEEP_WHITESPACE,
                                            base::SPLIT_WANT_ALL);
  if (parts.size() != 2) {
    return std::nullopt;
  }
  const auto x = ParseNumber(parts[0]);
  const auto y = ParseNumber(parts[1]);
  if (!x || !y) {
    return std::nullopt;
  }
  return gfx::PointF(*x, *y);
}

}  // namespace

gfx::PointF CanvasViewport::ViewToWorld(const gfx::PointF& point) const {
  return gfx::PointF((point.x() - pan.x()) / zoom,
                     (point.y() - pan.y()) / zoom);
}

gfx::RectF CanvasViewport::WorldToView(const gfx::RectF& rect) const {
  return gfx::RectF(rect.x() * zoom + pan.x(), rect.y() * zoom + pan.y(),
                    rect.width() * zoom, rect.height() * zoom);
}

void CanvasViewport::ZoomAt(const gfx::PointF& view_point, float factor) {
  const gfx::PointF anchor = ViewToWorld(view_point);
  zoom = std::clamp(zoom * factor, kMinZoom, kMaxZoom);
  pan = gfx::Vector2dF(view_point.x() - anchor.x() * zoom,
                       view_point.y() - anchor.y() * zoom);
}

void CanvasViewport::ShowAll(const std::vector<gfx::RectF>& rects,
                             const gfx::SizeF& view_size) {
  gfx::RectF bounds;
  for (const auto& rect : rects) {
    bounds.Union(rect);
  }
  if (bounds.IsEmpty() || view_size.IsEmpty()) {
    *this = CanvasViewport();
    return;
  }
  bounds.Outset(kCardGap);
  zoom = std::clamp(std::min(view_size.width() / bounds.width(),
                             view_size.height() / bounds.height()),
                    kMinZoom, 1.0f);
  pan = gfx::Vector2dF(
      (view_size.width() - bounds.width() * zoom) / 2 - bounds.x() * zoom,
      (view_size.height() - bounds.height() * zoom) / 2 - bounds.y() * zoom);
}

gfx::PointF FindFreeSlot(const std::vector<gfx::RectF>& occupied) {
  // Ends: only finitely many slots can be covered.
  for (size_t slot = 0;; ++slot) {
    const gfx::RectF candidate(
        (slot % kColumns) * (kCardSize.width() + kCardGap),
        (slot / kColumns) * (kCardSize.height() + kCardGap), kCardSize.width(),
        kCardSize.height());
    if (std::ranges::none_of(occupied, [&](const gfx::RectF& rect) {
          return rect.Intersects(candidate);
        })) {
      return candidate.origin();
    }
  }
}

std::string SerializeCardState(const CardState& state) {
  return base::StrCat({state.id, ";", FormatPoint(state.position), ";",
                       FormatPoint(state.stack_position)});
}

std::optional<CardState> ParseCardState(std::string_view value) {
  const auto parts = base::SplitStringPiece(value, ";", base::KEEP_WHITESPACE,
                                            base::SPLIT_WANT_ALL);
  if (parts.size() != 3 || parts[0].empty()) {
    return std::nullopt;
  }
  CardState state;
  state.id = std::string(parts[0]);
  state.position = ParsePoint(parts[1]);
  state.stack_position = ParsePoint(parts[2]);
  return state;
}

std::string SerializeViewport(const CanvasViewport& viewport) {
  return base::StrCat({FormatNumber(viewport.pan.x()), ",",
                       FormatNumber(viewport.pan.y()), ",",
                       FormatNumber(viewport.zoom)});
}

std::optional<CanvasViewport> ParseViewport(std::string_view value) {
  const auto parts = base::SplitStringPiece(value, ",", base::KEEP_WHITESPACE,
                                            base::SPLIT_WANT_ALL);
  if (parts.size() != 3) {
    return std::nullopt;
  }
  const auto x = ParseNumber(parts[0]);
  const auto y = ParseNumber(parts[1]);
  const auto zoom = ParseNumber(parts[2]);
  if (!x || !y || !zoom) {
    return std::nullopt;
  }
  return CanvasViewport{.pan = gfx::Vector2dF(*x, *y),
                        .zoom = std::clamp(*zoom, kMinZoom, kMaxZoom)};
}

}  // namespace ninja_layout
