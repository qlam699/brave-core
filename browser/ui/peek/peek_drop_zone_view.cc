/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/peek/peek_drop_zone_view.h"

#include <memory>
#include <utility>

#include "base/functional/bind.h"
#include "brave/components/vector_icons/vector_icons.h"
#include "brave/grit/brave_generated_resources.h"
#include "brave/ui/color/nala/nala_color_id.h"
#include "ui/base/dragdrop/drag_drop_types.h"
#include "ui/base/dragdrop/drop_target_event.h"
#include "ui/base/dragdrop/mojom/drag_drop_types.mojom.h"
#include "ui/base/dragdrop/os_exchange_data.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/compositor/layer_tree_owner.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/controls/image_view.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/style/typography.h"

namespace {

constexpr int kCornerRadius = 16;
constexpr int kBorderThickness = 2;
constexpr int kSpacing = 12;
constexpr int kIconSize = 32;

}  // namespace

PeekDropZoneView::PeekDropZoneView(base::RepeatingClosure on_drop)
    : on_drop_(std::move(on_drop)) {
  auto* layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical, gfx::Insets(), kSpacing));
  layout->set_main_axis_alignment(views::BoxLayout::MainAxisAlignment::kCenter);
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);

  AddChildView(
      std::make_unique<views::ImageView>(ui::ImageModel::FromVectorIcon(
          kLeoLaunchIcon, nala::kColorIconInteractive, kIconSize)));
  auto* label = AddChildView(std::make_unique<views::Label>(
      l10n_util::GetStringUTF16(IDS_PEEK_DROP_ZONE),
      views::style::CONTEXT_LABEL, views::style::STYLE_BODY_3_MEDIUM));
  label->SetEnabledColor(nala::kColorTextPrimary);
  label->SetAutoColorReadabilityEnabled(false);
  label->SetSubpixelRenderingEnabled(false);
  // Drag events go to this view, not to its children.
  SetCanProcessEventsWithinSubtree(true);
  SetHighlighted(false);
}

PeekDropZoneView::~PeekDropZoneView() = default;

void PeekDropZoneView::SetHighlighted(bool highlighted) {
  SetBackground(views::CreateRoundedRectBackground(
      highlighted ? nala::kColorContainerHighlight
                  : nala::kColorContainerBackground,
      kCornerRadius));
  SetBorder(views::CreateRoundedRectBorder(
      kBorderThickness, kCornerRadius,
      highlighted ? nala::kColorIconInteractive : nala::kColorDividerSubtle));
  SchedulePaint();
}

bool PeekDropZoneView::GetDropFormats(
    int* formats,
    std::set<ui::ClipboardFormatType>* format_types) {
  *formats = ui::OSExchangeData::URL;
  return true;
}

bool PeekDropZoneView::CanDrop(const ui::OSExchangeData& data) {
  return true;
}

void PeekDropZoneView::OnDragEntered(const ui::DropTargetEvent& event) {
  SetHighlighted(true);
}

int PeekDropZoneView::OnDragUpdated(const ui::DropTargetEvent& event) {
  const int operations = event.source_operations();
  if (operations & ui::DragDropTypes::DRAG_LINK) {
    return ui::DragDropTypes::DRAG_LINK;
  }
  return operations & ui::DragDropTypes::DRAG_COPY;
}

void PeekDropZoneView::OnDragExited() {
  SetHighlighted(false);
}

views::View::DropCallback PeekDropZoneView::GetDropCallback(
    const ui::DropTargetEvent& event) {
  return base::BindOnce(&PeekDropZoneView::PerformDrop, base::Unretained(this));
}

void PeekDropZoneView::PerformDrop(
    const ui::DropTargetEvent& event,
    ui::mojom::DragOperation& output_drag_op,
    std::unique_ptr<ui::LayerTreeOwner> drag_image_layer_owner) {
  output_drag_op = ui::mojom::DragOperation::kLink;
  on_drop_.Run();
}

BEGIN_METADATA(PeekDropZoneView)
END_METADATA
