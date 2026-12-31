/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/webui/brave_canvas/brave_canvas_page_handler.h"

#include <set>
#include <utility>
#include <vector>

#include "base/base64.h"
#include "base/functional/bind.h"
#include "base/strings/strcat.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "brave/browser/ui/layout/canvas_tab_data.h"
#include "brave/browser/ui/layout/window_layout_controller.h"
#include "brave/browser/ui/tabs/public/web_panel_marker.h"
#include "brave/browser/ui/webui/brave_canvas/brave_canvas_context_menu.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "components/favicon/content/content_favicon_driver.h"
#include "components/tab_groups/tab_group_visual_data.h"
#include "components/tabs/public/tab_group.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/web_contents.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/base/webui/web_ui_util.h"
#include "ui/gfx/codec/jpeg_codec.h"
#include "ui/gfx/geometry/point.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/gfx/image/image.h"

using ninja_layout::CanvasTabData;

namespace {
constexpr int kImageQuality = 85;
}  // namespace

BraveCanvasPageHandler::BraveCanvasPageHandler(
    mojo::PendingRemote<brave_canvas::mojom::Page> page,
    mojo::PendingReceiver<brave_canvas::mojom::PageHandler> receiver,
    BrowserWindowInterface& browser,
    ninja_layout::WindowLayoutController& controller,
    content::WebContents& web_contents)
    : receiver_(this, std::move(receiver)),
      page_(std::move(page)),
      browser_(browser),
      controller_(controller),
      web_contents_(web_contents) {
  browser.GetTabStripModel()->AddObserver(this);
  const auto push = base::BindRepeating(&BraveCanvasPageHandler::SchedulePush,
                                        base::Unretained(this));
  cards_subscription_ = controller.AddCardsRestoredCallback(push);
  mode_subscription_ = controller.AddModeChangedCallback(push);
}

BraveCanvasPageHandler::~BraveCanvasPageHandler() = default;

void BraveCanvasPageHandler::GetState(GetStateCallback callback) {
  std::move(callback).Run(BuildState());
}

void BraveCanvasPageHandler::GetImage(int32_t id, GetImageCallback callback) {
  std::string url;
  if (const auto index = IndexOf(id)) {
    auto* data = CanvasTabData::FromWebContents(
        browser_->GetTabStripModel()->GetWebContentsAt(*index));
    if (data && !data->snapshot().isNull()) {
      if (auto jpeg = gfx::JPEGCodec::Encode(*data->snapshot().bitmap(),
                                             kImageQuality)) {
        url = base::StrCat(
            {"data:image/jpeg;base64,", base::Base64Encode(*jpeg)});
      }
    }
  }
  std::move(callback).Run(url);
}

void BraveCanvasPageHandler::SetViewport(
    brave_canvas::mojom::ViewportPtr viewport) {
  ninja_layout::CanvasViewport result;
  result.pan = gfx::Vector2dF(viewport->pan_x, viewport->pan_y);
  result.zoom = std::clamp(static_cast<float>(viewport->zoom),
                           ninja_layout::kMinZoom, ninja_layout::kMaxZoom);
  controller_->SetViewport(result);
}

void BraveCanvasPageHandler::MoveCards(
    std::vector<brave_canvas::mojom::CardPositionPtr> cards,
    std::vector<brave_canvas::mojom::StackPositionPtr> stacks) {
  auto* tab_strip = browser_->GetTabStripModel();
  for (const auto& card : cards) {
    const auto index = IndexOf(card->id);
    if (!index) {
      continue;
    }
    auto* contents = tab_strip->GetWebContentsAt(*index);
    CanvasTabData::CreateForWebContents(contents);
    CanvasTabData::FromWebContents(contents)->state().position =
        gfx::PointF(card->x, card->y);
    controller_->SaveCard(contents);
  }
  // A stack's place is kept on each of its tabs.
  for (const auto& stack : stacks) {
    for (int i = 0; i < tab_strip->count(); ++i) {
      const auto group = tab_strip->GetTabGroupForTab(i);
      if (!group || group->ToString() != stack->id) {
        continue;
      }
      auto* contents = tab_strip->GetWebContentsAt(i);
      CanvasTabData::CreateForWebContents(contents);
      CanvasTabData::FromWebContents(contents)->state().stack_position =
          gfx::PointF(stack->x, stack->y);
      controller_->SaveCard(contents);
    }
  }
}

void BraveCanvasPageHandler::OpenCard(int32_t id) {
  if (const auto index = IndexOf(id)) {
    controller_->OpenCard(*index);
  }
}

void BraveCanvasPageHandler::CloseTab(int32_t id) {
  if (const auto index = IndexOf(id)) {
    browser_->GetTabStripModel()->CloseWebContentsAt(
        *index, TabCloseTypes::CLOSE_USER_GESTURE |
                    TabCloseTypes::CLOSE_CREATE_HISTORICAL_TAB);
  }
}

void BraveCanvasPageHandler::ShowContextMenu(const std::vector<int32_t>& ids,
                                             const std::string& stack_id,
                                             bool stack_expanded,
                                             double x,
                                             double y) {
  const auto group = GroupOf(stack_id);
  if (!stack_id.empty() && !group) {
    return;
  }
  std::vector<tabs::TabHandle> tabs;
  for (int32_t id : ids) {
    if (const auto index = IndexOf(id)) {
      tabs.push_back(
          browser_->GetTabStripModel()->GetTabAtIndex(*index)->GetHandle());
    }
  }
  if (!ids.empty() && tabs.empty()) {
    return;
  }
  context_menu_ = std::make_unique<BraveCanvasContextMenu>(
      *browser_, *page_.get(), std::move(tabs), group, stack_expanded);
  gfx::Point point = web_contents_->GetContainerBounds().origin();
  point.Offset(x, y);
  context_menu_->Show(point);
}

void BraveCanvasPageHandler::RenameStack(const std::string& id,
                                         const std::string& title) {
  const auto group = GroupOf(id);
  if (!group) {
    return;
  }
  auto* tab_strip = browser_->GetTabStripModel();
  const auto* data =
      tab_strip->group_model()->GetTabGroup(*group)->visual_data();
  tab_strip->ChangeTabGroupVisuals(
      *group,
      tab_groups::TabGroupVisualData(base::UTF8ToUTF16(title), data->color(),
                                     data->is_collapsed()),
      /*is_customized=*/true);
}

std::optional<tab_groups::TabGroupId> BraveCanvasPageHandler::GroupOf(
    const std::string& id) const {
  auto* group_model = browser_->GetTabStripModel()->group_model();
  if (group_model) {
    for (const auto& group : group_model->ListTabGroups()) {
      if (group.ToString() == id) {
        return group;
      }
    }
  }
  return std::nullopt;
}

void BraveCanvasPageHandler::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  SchedulePush();
}

void BraveCanvasPageHandler::OnTabChangedAt(tabs::TabInterface* tab,
                                            TabChangeType change_type) {
  SchedulePush();
}

void BraveCanvasPageHandler::OnTabGroupChanged(const TabGroupChange& change) {
  SchedulePush();
}

void BraveCanvasPageHandler::TabGroupedStateChanged(
    TabStripModel* tab_strip_model,
    std::optional<tab_groups::TabGroupId> old_group,
    std::optional<tab_groups::TabGroupId> new_group,
    tabs::TabHandle tab) {
  SchedulePush();
}

void BraveCanvasPageHandler::SchedulePush() {
  if (push_pending_) {
    return;
  }
  push_pending_ = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&BraveCanvasPageHandler::Push,
                                weak_factory_.GetWeakPtr()));
}

void BraveCanvasPageHandler::Push() {
  push_pending_ = false;
  if (!browser_->GetTabStripModel()->closing_all()) {
    page_->OnStateChanged(BuildState());
  }
}

brave_canvas::mojom::StatePtr BraveCanvasPageHandler::BuildState() {
  auto state = brave_canvas::mojom::State::New();
  const auto& viewport = controller_->viewport();
  state->viewport = brave_canvas::mojom::Viewport::New(
      viewport.pan.x(), viewport.pan.y(), viewport.zoom);
  state->preview_shown = controller_->card_view() !=
                         ninja_layout::WindowLayoutController::CardView::kNone;
  // Nothing is placed or read from disk until the canvas is in use.
  if (controller_->mode() != ninja_layout::LayoutMode::kCanvas) {
    return state;
  }

  auto* tab_strip = browser_->GetTabStripModel();
  struct Tab {
    int index;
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
    tabs.push_back({i, tab_strip->GetTabGroupForTab(i), contents,
                    CanvasTabData::FromWebContents(contents)});
  }

  // Cards that already have a place keep it; the others take free slots.
  std::vector<gfx::RectF> occupied;
  std::set<tab_groups::TabGroupId> placed_groups;
  for (const Tab& tab : tabs) {
    const auto& card = tab.data->state();
    const auto& position = tab.group ? card.stack_position : card.position;
    if (position && (!tab.group || placed_groups.insert(*tab.group).second)) {
      occupied.emplace_back(*position, ninja_layout::kCardSize);
    }
  }
  const auto take_slot = [&occupied] {
    const gfx::PointF slot = ninja_layout::FindFreeSlot(occupied);
    occupied.emplace_back(slot, ninja_layout::kCardSize);
    return slot;
  };

  std::set<tab_groups::TabGroupId> groups;
  for (const Tab& tab : tabs) {
    if (tab.group && groups.insert(*tab.group).second) {
      // The stack's place is the one any member remembers.
      std::optional<gfx::PointF> position;
      for (const Tab& other : tabs) {
        if (other.group == tab.group && !position) {
          position = other.data->state().stack_position;
        }
      }
      if (!position) {
        position = take_slot();
      }
      for (const Tab& other : tabs) {
        auto& stored = other.data->state().stack_position;
        if (other.group == tab.group && stored != position) {
          stored = position;
          controller_->SaveCard(other.contents);
        }
      }
      auto* group_model = tab_strip->group_model();
      std::u16string title;
      int color = 0;
      if (group_model && group_model->ContainsTabGroup(*tab.group)) {
        const auto* visual_data =
            group_model->GetTabGroup(*tab.group)->visual_data();
        title = visual_data->title();
        color = static_cast<int>(visual_data->color());
      }
      state->stacks.push_back(brave_canvas::mojom::Stack::New(
          tab.group->ToString(), base::UTF16ToUTF8(title), position->x(),
          position->y(), color));
    }

    auto& position = tab.data->state().position;
    if (!tab.group && !position) {
      position = take_slot();
      controller_->SaveCard(tab.contents);
    }

    controller_->LoadSnapshot(
        tab.contents, base::BindOnce(&BraveCanvasPageHandler::SchedulePush,
                                     weak_factory_.GetWeakPtr()));
    auto* driver = favicon::ContentFaviconDriver::FromWebContents(tab.contents);
    const gfx::Image favicon = driver ? driver->GetFavicon() : gfx::Image();
    const gfx::PointF at = position.value_or(gfx::PointF());
    state->cards.push_back(brave_canvas::mojom::Card::New(
        tab_strip->GetTabAtIndex(tab.index)->GetHandle().raw_value(),
        base::UTF16ToUTF8(tab.contents->GetTitle()),
        favicon.IsEmpty() ? std::string()
                          : webui::GetBitmapDataUrl(favicon.AsBitmap()),
        tab.data->image_version(), tab.group ? tab.group->ToString() : "",
        at.x(), at.y(), tab.index == tab_strip->active_index()));
  }
  return state;
}

std::optional<int> BraveCanvasPageHandler::IndexOf(int32_t id) const {
  auto* tab_strip = browser_->GetTabStripModel();
  for (int i = 0; i < tab_strip->count(); ++i) {
    if (tab_strip->GetTabAtIndex(i)->GetHandle().raw_value() == id) {
      return i;
    }
  }
  return std::nullopt;
}
