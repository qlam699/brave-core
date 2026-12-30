/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/views/layout/canvas_view.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "base/functional/bind.h"
#include "base/i18n/number_formatting.h"
#include "base/strings/strcat.h"
#include "base/task/sequenced_task_runner.h"
#include "brave/browser/ui/layout/canvas_tab_data.h"
#include "brave/browser/ui/layout/window_layout_controller.h"
#include "brave/browser/ui/tabs/public/web_panel_marker.h"
#include "brave/grit/brave_generated_resources.h"
#include "cc/paint/paint_flags.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "components/favicon/content/content_favicon_driver.h"
#include "components/tabs/public/tab_group.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/events/event.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/rect_conversions.h"
#include "ui/gfx/geometry/transform.h"
#include "ui/gfx/image/image.h"
#include "ui/gfx/scoped_canvas.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/controls/button/md_text_button.h"

namespace {

using ninja_layout::CanvasTabData;
using ninja_layout::kCardGap;
using ninja_layout::kCardSize;

constexpr float kCornerRadius = 10;
constexpr float kTitleHeight = 32;
constexpr float kCloseSize = 22;
constexpr float kStackOffset = 8;
constexpr gfx::SizeF kHeaderSize(kCardSize.width(), 28);
constexpr int kStackColumns = 3;
constexpr int kDragThreshold = 4;
constexpr float kWheelZoomStep = 1.1f;

std::u16string StackTitle(const TabGroup& group) {
  std::u16string title = group.visual_data()->title();
  if (title.empty()) {
    title = l10n_util::GetStringUTF16(IDS_BRAVE_CANVAS_UNTITLED_STACK);
  }
  return base::StrCat(
      {title, u" (", base::FormatNumber(group.tab_count()), u")"});
}

void PaintBox(gfx::Canvas* canvas,
              const gfx::RectF& rect,
              SkColor fill,
              SkColor stroke,
              float stroke_width) {
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setColor(fill);
  canvas->DrawRoundRect(rect, kCornerRadius, flags);
  flags.setStyle(cc::PaintFlags::kStroke_Style);
  flags.setStrokeWidth(stroke_width);
  flags.setColor(stroke);
  canvas->DrawRoundRect(rect, kCornerRadius, flags);
}

}  // namespace

CanvasView::CanvasView(BrowserWindowInterface* browser,
                       ninja_layout::WindowLayoutController* controller)
    : browser_(browser), controller_(controller) {
  SetFocusBehavior(FocusBehavior::ALWAYS);
  SetPaintToLayer();
  SetBackground(views::CreateSolidBackground(ui::kColorSysSurface1));
  GetViewAccessibility().SetRole(ax::mojom::Role::kPane);
  GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_BRAVE_CANVAS_ACCESSIBLE_NAME));

  show_all_button_ = AddChildView(std::make_unique<views::MdTextButton>(
      base::BindRepeating(&CanvasView::ShowAll, base::Unretained(this)),
      l10n_util::GetStringUTF16(IDS_BRAVE_CANVAS_SHOW_ALL)));
  reset_zoom_button_ = AddChildView(std::make_unique<views::MdTextButton>(
      base::BindRepeating(&CanvasView::ResetZoom, base::Unretained(this)),
      l10n_util::GetStringUTF16(IDS_BRAVE_CANVAS_ACTUAL_SIZE)));

  browser_->GetTabStripModel()->AddObserver(this);
  restored_subscription_ = controller_->AddCardsRestoredCallback(
      base::BindRepeating(&CanvasView::ScheduleRebuild,
                          base::Unretained(this)));
}

CanvasView::~CanvasView() = default;

void CanvasView::Layout(PassKey) {
  LayoutSuperclass<views::View>(this);
  int right = width() - 16;
  for (views::MdTextButton* button :
       {reset_zoom_button_.get(), show_all_button_.get()}) {
    const gfx::Size size = button->GetPreferredSize();
    button->SetBounds(right - size.width(), height() - size.height() - 16,
                      size.width(), size.height());
    right -= size.width() + 8;
  }
}

void CanvasView::VisibilityChanged(views::View* starting_from,
                                   bool is_visible) {
  if (is_visible) {
    viewport_ = controller_->viewport();
    ScheduleRebuild();
  } else {
    EndGesture();
  }
}

void CanvasView::ScheduleRebuild() {
  if (rebuild_pending_) {
    return;
  }
  rebuild_pending_ = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE,
      base::BindOnce(&CanvasView::Rebuild, weak_factory_.GetWeakPtr()));
}

void CanvasView::Rebuild() {
  rebuild_pending_ = false;
  items_.clear();
  auto* tab_strip = browser_->GetTabStripModel();
  if (!GetVisible() || tab_strip->closing_all()) {
    return;
  }
  // A restored viewport arrives after the view was created.
  if (gesture_ == Gesture::kNone) {
    viewport_ = controller_->viewport();
  }

  struct Tab {
    int index;
    int32_t handle;
    std::optional<tab_groups::TabGroupId> group;
    raw_ptr<content::WebContents> contents;
    raw_ptr<CanvasTabData> data;
  };
  std::vector<Tab> tabs;
  for (int i = 0; i < tab_strip->count(); ++i) {
    auto* contents = tab_strip->GetWebContentsAt(i);
    if (WebPanelMarker::FromWebContents(contents)) {
      continue;
    }
    CanvasTabData::CreateForWebContents(contents);
    tabs.push_back({i, tab_strip->GetTabAtIndex(i)->GetHandle().raw_value(),
                    tab_strip->GetTabGroupForTab(i), contents,
                    CanvasTabData::FromWebContents(contents)});
  }

  // Cards that already have a place keep it; the others take free slots.
  std::vector<gfx::RectF> occupied;
  std::set<tab_groups::TabGroupId> placed_groups;
  for (const Tab& tab : tabs) {
    const auto& state = tab.data->state();
    const auto& position = tab.group ? state.stack_position : state.position;
    if (position && (!tab.group || placed_groups.insert(*tab.group).second)) {
      occupied.emplace_back(*position, kCardSize);
    }
  }

  std::set<tab_groups::TabGroupId> groups;
  std::vector<Item> expanded_items;
  for (const Tab& tab : tabs) {
    if (!tab.group) {
      auto& position = tab.data->state().position;
      if (!position) {
        position = ninja_layout::FindFreeSlot(occupied);
        occupied.emplace_back(*position, kCardSize);
        controller_->SaveCard(tab.contents);
      }
      items_.push_back({Item::Type::kTab, tab.handle, std::nullopt, tab.index,
                        gfx::RectF(*position, kCardSize)});
      continue;
    }
    if (!groups.insert(*tab.group).second) {
      continue;
    }

    // The stack's place is the one any member remembers.
    std::vector<const Tab*> members;
    std::optional<gfx::PointF> position;
    for (const Tab& other : tabs) {
      if (other.group == tab.group) {
        members.push_back(&other);
        if (!position) {
          position = other.data->state().stack_position;
        }
      }
    }
    if (!position) {
      position = ninja_layout::FindFreeSlot(occupied);
      occupied.emplace_back(*position, kCardSize);
    }
    for (const Tab* member : members) {
      auto& stored = member->data->state().stack_position;
      if (stored != position) {
        stored = position;
        controller_->SaveCard(member->contents);
      }
    }

    if (!expanded_.contains(*tab.group)) {
      items_.push_back({Item::Type::kStack, *tab.group, tab.group, tab.index,
                        gfx::RectF(*position, kCardSize)});
      continue;
    }
    expanded_items.push_back({Item::Type::kStackHeader, *tab.group, tab.group,
                              tab.index, gfx::RectF(*position, kHeaderSize)});
    for (size_t i = 0; i < members.size(); ++i) {
      const gfx::PointF origin(
          position->x() + (i % kStackColumns) * (kCardSize.width() + kCardGap),
          position->y() + kHeaderSize.height() + kCardGap / 2 +
              (i / kStackColumns) * (kCardSize.height() + kCardGap));
      expanded_items.push_back({Item::Type::kTab, members[i]->handle,
                                tab.group, members[i]->index,
                                gfx::RectF(origin, kCardSize)});
    }
  }
  // Expanded stacks lie over the other cards.
  items_.insert(items_.end(), expanded_items.begin(), expanded_items.end());

  std::erase_if(expanded_,
                [&](const auto& group) { return !groups.contains(group); });
  std::erase_if(selection_, [&](const Key& key) {
    return std::ranges::none_of(
        items_, [&](const Item& item) { return item.key == key; });
  });

  for (const Item& item : items_) {
    if (item.type == Item::Type::kStackHeader) {
      continue;
    }
    controller_->LoadSnapshot(
        tab_strip->GetWebContentsAt(item.index),
        base::BindOnce(&CanvasView::ScheduleRebuild,
                       weak_factory_.GetWeakPtr()));
  }
  SchedulePaint();
}

void CanvasView::OnPaint(gfx::Canvas* canvas) {
  views::View::OnPaint(canvas);
  {
    gfx::ScopedCanvas scoped(canvas);
    canvas->Translate(gfx::Vector2d(std::lround(viewport_.pan.x()),
                                    std::lround(viewport_.pan.y())));
    canvas->sk_canvas()->scale(viewport_.zoom, viewport_.zoom);
    for (const Item& item : items_) {
      PaintItem(canvas, item);
    }
  }
  if (gesture_ == Gesture::kBand && !band_.IsEmpty()) {
    const SkColor color =
        GetColorProvider()->GetColor(ui::kColorFocusableBorderFocused);
    canvas->FillRect(band_, SkColorSetA(color, 0x30));
    canvas->DrawRect(gfx::RectF(band_), color);
  }
}

void CanvasView::PaintItem(gfx::Canvas* canvas, const Item& item) {
  // The model may have moved on before the posted rebuild.
  auto* tab_strip = browser_->GetTabStripModel();
  if (!tab_strip->ContainsIndex(item.index)) {
    return;
  }
  const auto* colors = GetColorProvider();
  const bool selected = selection_.contains(item.key);
  const SkColor accent = colors->GetColor(ui::kColorFocusableBorderFocused);
  const SkColor outline = colors->GetColor(ui::kColorSeparator);
  const SkColor fill = colors->GetColor(ui::kColorDialogBackground);

  if (item.type == Item::Type::kTab) {
    PaintCard(canvas, item);
    return;
  }

  auto* group_model = tab_strip->group_model();
  if (!group_model || !group_model->ContainsTabGroup(*item.group)) {
    return;
  }
  const std::u16string title =
      StackTitle(*group_model->GetTabGroup(*item.group));
  if (item.type == Item::Type::kStackHeader) {
    PaintBox(canvas, item.bounds, fill, selected ? accent : outline,
             selected ? 3 : 1);
    canvas->DrawStringRectWithFlags(
        base::StrCat({u"\u25be ", title}), gfx::FontList(),
        colors->GetColor(ui::kColorLabelForeground),
        gfx::ToEnclosedRect(item.bounds),
        gfx::Canvas::TEXT_ALIGN_CENTER);
    return;
  }

  // A stack: two sheets peeking out behind the first member's card.
  for (int i = 2; i > 0; --i) {
    gfx::RectF sheet = item.bounds;
    sheet.Offset(i * kStackOffset, -i * kStackOffset);
    PaintBox(canvas, sheet, fill, outline, 1);
  }
  PaintCard(canvas, item);
}

void CanvasView::PaintCard(gfx::Canvas* canvas, const Item& item) {
  auto* tab_strip = browser_->GetTabStripModel();
  auto* contents = tab_strip->GetWebContentsAt(item.index);
  auto* data = CanvasTabData::FromWebContents(contents);
  const auto* colors = GetColorProvider();
  const bool selected = selection_.contains(item.key);
  const bool active = item.index == tab_strip->active_index();
  const SkColor accent = colors->GetColor(ui::kColorFocusableBorderFocused);

  const gfx::Rect card = gfx::ToEnclosedRect(item.bounds);
  PaintBox(canvas, gfx::RectF(card),
           colors->GetColor(ui::kColorDialogBackground),
           colors->GetColor(ui::kColorSeparator), 1);

  gfx::Rect image_area = card;
  image_area.Inset(gfx::Insets::TLBR(6, 6, kTitleHeight, 6));
  auto* driver = favicon::ContentFaviconDriver::FromWebContents(contents);
  const gfx::ImageSkia favicon =
      driver ? driver->GetFavicon().AsImageSkia() : gfx::ImageSkia();
  const gfx::ImageSkia snapshot = data ? data->snapshot() : gfx::ImageSkia();
  if (!snapshot.isNull()) {
    canvas->DrawImageInt(snapshot, 0, 0, snapshot.width(), snapshot.height(),
                         image_area.x(), image_area.y(), image_area.width(),
                         image_area.height(), /*filter=*/true);
  } else {
    canvas->FillRect(image_area, colors->GetColor(ui::kColorSysSurface2));
    if (!favicon.isNull()) {
      const gfx::Point center = image_area.CenterPoint();
      canvas->DrawImageInt(favicon, 0, 0, favicon.width(), favicon.height(),
                           center.x() - 24, center.y() - 24, 48, 48,
                           /*filter=*/true);
    }
  }

  const int title_y = card.bottom() - static_cast<int>(kTitleHeight);
  int title_x = card.x() + 10;
  if (!favicon.isNull()) {
    canvas->DrawImageInt(favicon, 0, 0, favicon.width(), favicon.height(),
                         title_x, title_y + 8, 16, 16, /*filter=*/true);
    title_x += 24;
  }
  std::u16string title = contents->GetTitle();
  if (item.type == Item::Type::kStack) {
    if (auto* group_model = tab_strip->group_model();
        group_model && group_model->ContainsTabGroup(*item.group)) {
      title = StackTitle(*group_model->GetTabGroup(*item.group));
    }
  }
  canvas->DrawStringRect(
      title, gfx::FontList(), colors->GetColor(ui::kColorLabelForeground),
      gfx::Rect(title_x, title_y, card.right() - 10 - title_x, kTitleHeight));

  if (selected || active) {
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    flags.setStyle(cc::PaintFlags::kStroke_Style);
    flags.setStrokeWidth(selected ? 3 : 1.5f);
    flags.setColor(accent);
    canvas->DrawRoundRect(gfx::RectF(card), kCornerRadius, flags);
  }

  // A stack has no close button, so that one click cannot close many tabs.
  if (item.type == Item::Type::kTab && hovered_ == item.key) {
    const gfx::RectF close(card.right() - kCloseSize - 8, card.y() + 8,
                           kCloseSize, kCloseSize);
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    flags.setColor(colors->GetColor(ui::kColorDialogBackground));
    canvas->DrawCircle(close.CenterPoint(), kCloseSize / 2, flags);
    flags.setColor(colors->GetColor(ui::kColorLabelForeground));
    flags.setStrokeWidth(2);
    gfx::RectF cross = close;
    cross.Inset(7);
    canvas->DrawLine(cross.origin(), cross.bottom_right(), flags);
    canvas->DrawLine(cross.top_right(), cross.bottom_left(), flags);
  }
}

const CanvasView::Item* CanvasView::ItemAt(const gfx::Point& point) const {
  const gfx::PointF world = viewport_.ViewToWorld(gfx::PointF(point));
  for (auto it = items_.rbegin(); it != items_.rend(); ++it) {
    if (it->bounds.Contains(world)) {
      return &*it;
    }
  }
  return nullptr;
}

bool CanvasView::IsOnCloseButton(const Item& item,
                                 const gfx::Point& point) const {
  if (item.type != Item::Type::kTab) {
    return false;
  }
  const gfx::PointF world = viewport_.ViewToWorld(gfx::PointF(point));
  return gfx::RectF(item.bounds.right() - kCloseSize - 8, item.bounds.y() + 8,
                    kCloseSize, kCloseSize)
      .Contains(world);
}

CanvasView::Key CanvasView::MoveKey(const Item& item) const {
  return item.group ? Key(*item.group) : item.key;
}

bool CanvasView::OnMousePressed(const ui::MouseEvent& event) {
  RequestFocus();
  EndGesture();
  press_point_ = last_point_ = event.location();
  const Item* item = ItemAt(event.location());
  pressed_ = item ? std::optional<Key>(item->key) : std::nullopt;

  if (event.IsOnlyMiddleMouseButton()) {
    gesture_ = item ? Gesture::kClose : Gesture::kPan;
    return true;
  }
  if (!event.IsOnlyLeftMouseButton()) {
    return false;
  }
  if (space_down_) {
    gesture_ = Gesture::kPan;
    return true;
  }
  if (!item) {
    gesture_ = Gesture::kBand;
    if (event.IsControlDown()) {
      selection_before_band_ = selection_;
    } else {
      selection_before_band_.clear();
      selection_.clear();
    }
    band_ = gfx::Rect();
    SchedulePaint();
    return true;
  }
  if (IsOnCloseButton(*item, event.location())) {
    gesture_ = Gesture::kClose;
    return true;
  }
  if ((event.flags() & ui::EF_IS_DOUBLE_CLICK) &&
      item->type == Item::Type::kTab) {
    controller_->OpenCard(item->index);
    return true;
  }
  if (event.IsControlDown()) {
    if (!selection_.erase(item->key)) {
      selection_.insert(item->key);
    }
    SchedulePaint();
    return true;
  }
  if (!selection_.contains(item->key)) {
    selection_ = {item->key};
  }
  gesture_ = Gesture::kMove;
  StartMove();
  SchedulePaint();
  return true;
}

void CanvasView::StartMove() {
  move_origins_.clear();
  std::set<Key> keys;
  for (const Item& item : items_) {
    if (selection_.contains(item.key)) {
      keys.insert(MoveKey(item));
    }
  }
  for (const Item& item : items_) {
    // The first item of a moved stack is its card or header.
    if (keys.erase(MoveKey(item))) {
      move_origins_.emplace_back(MoveKey(item), item.bounds.origin());
    }
  }
}

void CanvasView::MoveSelectionBy(const gfx::Vector2dF& world_delta) {
  auto* tab_strip = browser_->GetTabStripModel();
  for (const auto& [key, origin] : move_origins_) {
    const gfx::PointF position = origin + world_delta;
    gfx::Vector2dF step;
    bool found = false;
    for (Item& item : items_) {
      if (MoveKey(item) != key || !tab_strip->ContainsIndex(item.index)) {
        continue;
      }
      if (!found) {
        found = true;
        step = position - item.bounds.origin();
      }
      item.bounds.Offset(step);
      auto* data = CanvasTabData::FromWebContents(
          tab_strip->GetWebContentsAt(item.index));
      if (!data) {
        continue;
      }
      if (!item.group) {
        data->state().position = position;
      }
    }
    if (const auto* group = std::get_if<tab_groups::TabGroupId>(&key)) {
      for (int i = 0; i < tab_strip->count(); ++i) {
        if (tab_strip->GetTabGroupForTab(i) != *group) {
          continue;
        }
        if (auto* data = CanvasTabData::FromWebContents(
                tab_strip->GetWebContentsAt(i))) {
          data->state().stack_position = position;
        }
      }
    }
  }
  SchedulePaint();
}

void CanvasView::SaveSelectionPositions() {
  auto* tab_strip = browser_->GetTabStripModel();
  for (int i = 0; i < tab_strip->count(); ++i) {
    controller_->SaveCard(tab_strip->GetWebContentsAt(i));
  }
}

bool CanvasView::OnMouseDragged(const ui::MouseEvent& event) {
  const gfx::Vector2d total = event.location() - press_point_;
  if (!dragged_ && std::abs(total.x()) < kDragThreshold &&
      std::abs(total.y()) < kDragThreshold) {
    return true;
  }
  dragged_ = true;
  // A middle press on a card that turns into a drag pans instead.
  if (gesture_ == Gesture::kClose && event.IsMiddleMouseButton()) {
    gesture_ = Gesture::kPan;
  }
  switch (gesture_) {
    case Gesture::kPan:
      Pan(gfx::Vector2dF(event.location() - last_point_));
      break;
    case Gesture::kMove:
      MoveSelectionBy(gfx::ScaleVector2d(gfx::Vector2dF(total),
                                         1 / viewport_.zoom));
      break;
    case Gesture::kBand: {
      band_ = gfx::BoundingRect(press_point_, event.location());
      selection_ = selection_before_band_;
      for (const Item& item : items_) {
        if (gfx::ToEnclosingRect(viewport_.WorldToView(item.bounds))
                .Intersects(band_)) {
          selection_.insert(item.key);
        }
      }
      SchedulePaint();
      break;
    }
    case Gesture::kNone:
    case Gesture::kClose:
      break;
  }
  last_point_ = event.location();
  return true;
}

void CanvasView::OnMouseReleased(const ui::MouseEvent& event) {
  const Gesture gesture = gesture_;
  const bool dragged = dragged_;
  const std::optional<Key> pressed = pressed_;
  EndGesture();
  const Item* item = ItemAt(event.location());
  if (dragged || !item || pressed != item->key) {
    return;
  }
  if (gesture == Gesture::kClose) {
    if (item->type == Item::Type::kTab &&
        (event.IsMiddleMouseButton() ||
         IsOnCloseButton(*item, event.location()))) {
      CloseTab(item->index);
    }
  } else if (gesture == Gesture::kMove) {
    Click(*item);
  }
}

void CanvasView::OnMouseCaptureLost() {
  EndGesture();
}

void CanvasView::EndGesture() {
  const Gesture gesture = gesture_;
  const bool dragged = dragged_;
  gesture_ = Gesture::kNone;
  dragged_ = false;
  pressed_.reset();
  if (dragged && gesture == Gesture::kMove) {
    SaveSelectionPositions();
  } else if (dragged && gesture == Gesture::kPan) {
    SaveViewport();
  }
  if (gesture == Gesture::kBand) {
    band_ = gfx::Rect();
    SchedulePaint();
  }
}

void CanvasView::Click(const Item& item) {
  if (item.type == Item::Type::kStack) {
    expanded_.insert(*item.group);
    selection_.clear();
    ScheduleRebuild();
  } else if (item.type == Item::Type::kStackHeader) {
    expanded_.erase(*item.group);
    selection_.clear();
    ScheduleRebuild();
  }
}

void CanvasView::CloseTab(int index) {
  browser_->GetTabStripModel()->CloseWebContentsAt(
      index, TabCloseTypes::CLOSE_USER_GESTURE |
                 TabCloseTypes::CLOSE_CREATE_HISTORICAL_TAB);
}

void CanvasView::OnMouseMoved(const ui::MouseEvent& event) {
  const Item* item = ItemAt(event.location());
  const std::optional<Key> hovered =
      item ? std::optional<Key>(item->key) : std::nullopt;
  if (hovered != hovered_) {
    hovered_ = hovered;
    SchedulePaint();
  }
}

void CanvasView::OnMouseExited(const ui::MouseEvent& event) {
  if (hovered_) {
    hovered_.reset();
    SchedulePaint();
  }
}

void CanvasView::Pan(const gfx::Vector2dF& delta) {
  viewport_.pan += delta;
  SchedulePaint();
}

void CanvasView::Zoom(const gfx::PointF& view_point, float factor) {
  viewport_.ZoomAt(view_point, factor);
  SchedulePaint();
}

void CanvasView::SaveViewport() {
  controller_->SetViewport(viewport_);
}

bool CanvasView::OnMouseWheel(const ui::MouseWheelEvent& event) {
  if (event.IsControlDown()) {
    Zoom(gfx::PointF(event.location()),
         std::pow(kWheelZoomStep,
                  static_cast<float>(event.y_offset()) /
                      ui::MouseWheelEvent::kWheelDelta));
  } else if (event.IsShiftDown()) {
    Pan(gfx::Vector2dF(event.y_offset() + event.x_offset(), 0));
  } else {
    Pan(gfx::Vector2dF(event.x_offset(), event.y_offset()));
  }
  SaveViewport();
  return true;
}

void CanvasView::OnScrollEvent(ui::ScrollEvent* event) {
  if (event->type() != ui::EventType::kScroll) {
    return;
  }
  Pan(gfx::Vector2dF(event->x_offset(), event->y_offset()));
  SaveViewport();
  event->SetHandled();
}

void CanvasView::OnGestureEvent(ui::GestureEvent* event) {
  if (event->type() != ui::EventType::kGesturePinchUpdate) {
    return;
  }
  Zoom(gfx::PointF(event->location()), event->details().scale());
  SaveViewport();
  event->SetHandled();
}

void CanvasView::ResetZoom() {
  Zoom(gfx::PointF(width() / 2.0f, height() / 2.0f), 1 / viewport_.zoom);
  SaveViewport();
}

void CanvasView::ShowAll() {
  std::vector<gfx::RectF> rects;
  for (const Item& item : items_) {
    rects.push_back(item.bounds);
  }
  viewport_.ShowAll(rects, gfx::SizeF(size()));
  SchedulePaint();
  SaveViewport();
}

bool CanvasView::OnKeyPressed(const ui::KeyEvent& event) {
  switch (event.key_code()) {
    case ui::VKEY_SPACE:
      space_down_ = true;
      return true;
    case ui::VKEY_ESCAPE:
      if (selection_.empty()) {
        return false;
      }
      selection_.clear();
      SchedulePaint();
      return true;
    case ui::VKEY_RETURN: {
      // The only selected card, or else the active tab's.
      const int active = browser_->GetTabStripModel()->active_index();
      for (const Item& item : items_) {
        const bool chosen = selection_.size() == 1
                                ? selection_.contains(item.key)
                                : item.type == Item::Type::kTab &&
                                      item.index == active;
        if (!chosen) {
          continue;
        }
        if (item.type == Item::Type::kTab) {
          controller_->OpenCard(item.index);
        } else {
          Click(item);
        }
        return true;
      }
      return false;
    }
    default:
      return false;
  }
}

bool CanvasView::OnKeyReleased(const ui::KeyEvent& event) {
  if (event.key_code() != ui::VKEY_SPACE) {
    return false;
  }
  space_down_ = false;
  return true;
}

void CanvasView::OnBlur() {
  space_down_ = false;
}

void CanvasView::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  // Indices are stale until the rebuild; a drag must not apply to them.
  if (change.type() != TabStripModelChange::kSelectionOnly) {
    EndGesture();
    items_.clear();
  }
  ScheduleRebuild();
}

void CanvasView::OnTabChangedAt(tabs::TabInterface* tab,
                                TabChangeType change_type) {
  SchedulePaint();
}

void CanvasView::OnTabGroupChanged(const TabGroupChange& change) {
  ScheduleRebuild();
}

void CanvasView::TabGroupedStateChanged(
    TabStripModel* tab_strip_model,
    std::optional<tab_groups::TabGroupId> old_group,
    std::optional<tab_groups::TabGroupId> new_group,
    tabs::TabHandle tab) {
  ScheduleRebuild();
}

BEGIN_METADATA(CanvasView)
END_METADATA
