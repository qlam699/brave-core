/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_VIEWS_LAYOUT_CANVAS_VIEW_H_
#define BRAVE_BROWSER_UI_VIEWS_LAYOUT_CANVAS_VIEW_H_

#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "base/callback_list.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "brave/browser/ui/layout/canvas_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "components/tab_groups/tab_group_id.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/view.h"

class BrowserWindowInterface;
class TabStripModel;

namespace views {
class MdTextButton;
}  // namespace views

namespace ninja_layout {
class WindowLayoutController;
}  // namespace ninja_layout

// The canvas layout: one card per tab on an unlimited plane, with a tab group
// shown as one "stack" card until it is expanded. It draws and hit-tests the
// cards itself. TabStripModel stays the only tab state: moving a card never
// moves a tab.
class CanvasView : public views::View, public TabStripModelObserver {
  METADATA_HEADER(CanvasView, views::View)

 public:
  CanvasView(BrowserWindowInterface* browser,
             ninja_layout::WindowLayoutController* controller);
  CanvasView(const CanvasView&) = delete;
  CanvasView& operator=(const CanvasView&) = delete;
  ~CanvasView() override;

  // views::View:
  void Layout(PassKey) override;
  void OnPaint(gfx::Canvas* canvas) override;
  void VisibilityChanged(views::View* starting_from, bool is_visible) override;
  bool OnMousePressed(const ui::MouseEvent& event) override;
  bool OnMouseDragged(const ui::MouseEvent& event) override;
  void OnMouseReleased(const ui::MouseEvent& event) override;
  void OnMouseCaptureLost() override;
  void OnMouseMoved(const ui::MouseEvent& event) override;
  void OnMouseExited(const ui::MouseEvent& event) override;
  bool OnMouseWheel(const ui::MouseWheelEvent& event) override;
  void OnScrollEvent(ui::ScrollEvent* event) override;
  void OnGestureEvent(ui::GestureEvent* event) override;
  bool OnKeyPressed(const ui::KeyEvent& event) override;
  bool OnKeyReleased(const ui::KeyEvent& event) override;
  void OnBlur() override;

  // TabStripModelObserver:
  void OnTabStripModelChanged(
      TabStripModel* tab_strip_model,
      const TabStripModelChange& change,
      const TabStripSelectionChange& selection) override;
  void OnTabChangedAt(tabs::TabInterface* tab,
                      TabChangeType change_type) override;
  void OnTabGroupChanged(const TabGroupChange& change) override;
  void TabGroupedStateChanged(TabStripModel* tab_strip_model,
                              std::optional<tab_groups::TabGroupId> old_group,
                              std::optional<tab_groups::TabGroupId> new_group,
                              tabs::TabHandle tab) override;

 private:
  // A tab, by its handle, or a tab group.
  using Key = std::variant<int32_t, tab_groups::TabGroupId>;

  struct Item {
    enum class Type { kTab, kStack, kStackHeader };
    Type type;
    Key key;
    // The group of a stack, its header, or a member of an expanded stack.
    std::optional<tab_groups::TabGroupId> group;
    // Index in the tab strip; the first member's for a stack.
    int index;
    gfx::RectF bounds;  // World coordinates.
  };

  enum class Gesture { kNone, kPan, kMove, kBand, kClose };

  // Builds the items from the tab strip and repaints. Posted, so that many
  // model changes cost one rebuild and none happens inside a notification.
  void ScheduleRebuild();
  void Rebuild();

  void PaintItem(gfx::Canvas* canvas, const Item& item);
  void PaintCard(gfx::Canvas* canvas, const Item& item);

  // The top-most item at a view point.
  const Item* ItemAt(const gfx::Point& point) const;
  bool IsOnCloseButton(const Item& item, const gfx::Point& point) const;
  // Members of an expanded stack move with their stack.
  Key MoveKey(const Item& item) const;
  void StartMove();
  void MoveSelectionBy(const gfx::Vector2dF& world_delta);
  void SaveSelectionPositions();
  void Click(const Item& item);
  void CloseTab(int index);
  void Pan(const gfx::Vector2dF& delta);
  void Zoom(const gfx::PointF& view_point, float factor);
  void SaveViewport();
  void ResetZoom();
  void ShowAll();
  void EndGesture();

  const raw_ptr<BrowserWindowInterface> browser_;
  const raw_ptr<ninja_layout::WindowLayoutController> controller_;
  raw_ptr<views::MdTextButton> show_all_button_ = nullptr;
  raw_ptr<views::MdTextButton> reset_zoom_button_ = nullptr;

  ninja_layout::CanvasViewport viewport_;
  // In painting order.
  std::vector<Item> items_;
  std::set<Key> selection_;
  std::set<tab_groups::TabGroupId> expanded_;
  std::optional<Key> hovered_;

  Gesture gesture_ = Gesture::kNone;
  gfx::Point press_point_;
  gfx::Point last_point_;
  std::optional<Key> pressed_;
  bool dragged_ = false;
  bool space_down_ = false;
  // Where the dragged items were when the move started.
  std::vector<std::pair<Key, gfx::PointF>> move_origins_;
  gfx::Rect band_;
  std::set<Key> selection_before_band_;

  bool rebuild_pending_ = false;
  base::CallbackListSubscription restored_subscription_;
  base::WeakPtrFactory<CanvasView> weak_factory_{this};
};

#endif  // BRAVE_BROWSER_UI_VIEWS_LAYOUT_CANVAS_VIEW_H_
