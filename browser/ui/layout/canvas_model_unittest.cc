/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/layout/canvas_model.h"

#include <vector>

#include "testing/gtest/include/gtest/gtest.h"

namespace ninja_layout {

TEST(CanvasModelTest, ZoomKeepsThePointUnderThePointer) {
  CanvasViewport viewport;
  const gfx::PointF pointer(200, 100);
  const gfx::PointF before = viewport.ViewToWorld(pointer);
  viewport.ZoomAt(pointer, 1.5f);
  const gfx::PointF after = viewport.ViewToWorld(pointer);
  EXPECT_NEAR(before.x(), after.x(), 0.01f);
  EXPECT_NEAR(before.y(), after.y(), 0.01f);
}

TEST(CanvasModelTest, ZoomIsLimited) {
  CanvasViewport viewport;
  viewport.ZoomAt({}, 100);
  EXPECT_EQ(kMaxZoom, viewport.zoom);
  viewport.ZoomAt({}, 0.0001f);
  EXPECT_EQ(kMinZoom, viewport.zoom);
}

TEST(CanvasModelTest, ShowAllFitsEveryCard) {
  const std::vector<gfx::RectF> rects = {{{-900, -500}, kCardSize},
                                         {{2000, 1500}, kCardSize}};
  CanvasViewport viewport;
  viewport.ShowAll(rects, gfx::SizeF(800, 600));
  for (const auto& rect : rects) {
    EXPECT_TRUE(gfx::RectF(0, 0, 800, 600)
                    .Contains(viewport.WorldToView(rect)));
  }
}

TEST(CanvasModelTest, NewCardsDoNotCoverExistingOnes) {
  std::vector<gfx::RectF> occupied;
  for (int i = 0; i < 9; ++i) {
    const gfx::RectF card(FindFreeSlot(occupied), kCardSize);
    for (const auto& other : occupied) {
      EXPECT_FALSE(card.Intersects(other));
    }
    occupied.push_back(card);
  }
  // A freed slot is used again.
  const gfx::PointF first = occupied.front().origin();
  occupied.erase(occupied.begin());
  EXPECT_EQ(first, FindFreeSlot(occupied));
}

TEST(CanvasModelTest, CardStateRoundTrip) {
  const CardState state{.id = "abc", .position = gfx::PointF(-12.5f, 40)};
  const auto parsed = ParseCardState(SerializeCardState(state));
  ASSERT_TRUE(parsed);
  EXPECT_EQ("abc", parsed->id);
  EXPECT_EQ(state.position, parsed->position);
  EXPECT_FALSE(parsed->stack_position);

  EXPECT_FALSE(ParseCardState(""));
  EXPECT_FALSE(ParseCardState(";1,2;"));
  EXPECT_FALSE(ParseCardState("abc;1,2"));
  EXPECT_FALSE(ParseCardState("abc;nan,1;")->position);
}

TEST(CanvasModelTest, ViewportRoundTrip) {
  CanvasViewport viewport{.pan = {-30, 12}, .zoom = 0.5f};
  const auto parsed = ParseViewport(SerializeViewport(viewport));
  ASSERT_TRUE(parsed);
  EXPECT_EQ(viewport.pan, parsed->pan);
  EXPECT_EQ(viewport.zoom, parsed->zoom);
  EXPECT_FALSE(ParseViewport("1,2"));
  EXPECT_EQ(kMaxZoom, ParseViewport("0,0,99")->zoom);
}

}  // namespace ninja_layout
