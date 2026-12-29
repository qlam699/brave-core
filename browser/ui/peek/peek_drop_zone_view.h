/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_PEEK_PEEK_DROP_ZONE_VIEW_H_
#define BRAVE_BROWSER_UI_PEEK_PEEK_DROP_ZONE_VIEW_H_

#include <set>

#include "base/functional/callback.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/view.h"

// The target shown in the middle of the page while a link is dragged. Dropping
// the link on it opens it in Peek.
class PeekDropZoneView : public views::View {
  METADATA_HEADER(PeekDropZoneView, views::View)

 public:
  explicit PeekDropZoneView(base::RepeatingClosure on_drop);
  PeekDropZoneView(const PeekDropZoneView&) = delete;
  PeekDropZoneView& operator=(const PeekDropZoneView&) = delete;
  ~PeekDropZoneView() override;

  // Highlights the zone while the link is over it.
  void SetHighlighted(bool highlighted);

  // views::View:
  bool GetDropFormats(int* formats,
                      std::set<ui::ClipboardFormatType>* format_types) override;
  bool CanDrop(const ui::OSExchangeData& data) override;
  void OnDragEntered(const ui::DropTargetEvent& event) override;
  int OnDragUpdated(const ui::DropTargetEvent& event) override;
  void OnDragExited() override;
  DropCallback GetDropCallback(const ui::DropTargetEvent& event) override;

 private:
  void PerformDrop(const ui::DropTargetEvent& event,
                   ui::mojom::DragOperation& output_drag_op,
                   std::unique_ptr<ui::LayerTreeOwner> drag_image_layer_owner);

  const base::RepeatingClosure on_drop_;
};

#endif  // BRAVE_BROWSER_UI_PEEK_PEEK_DROP_ZONE_VIEW_H_
