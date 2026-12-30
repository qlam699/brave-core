/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/layout/canvas_tab_data.h"

#include <utility>

#include "base/uuid.h"

namespace ninja_layout {

CanvasTabData::CanvasTabData(content::WebContents* contents)
    : content::WebContentsUserData<CanvasTabData>(*contents) {
  state_.id = base::Uuid::GenerateRandomV4().AsLowercaseString();
}

CanvasTabData::~CanvasTabData() = default;

void CanvasTabData::set_state(CardState state) {
  // A different id names a different stored image.
  if (state.id != state_.id) {
    load_requested_ = false;
  }
  state_ = std::move(state);
}

bool CanvasTabData::TakeLoadRequest() {
  return !std::exchange(load_requested_, true);
}

base::WeakPtr<CanvasTabData> CanvasTabData::GetWeakPtr() {
  return weak_factory_.GetWeakPtr();
}

WEB_CONTENTS_USER_DATA_KEY_IMPL(CanvasTabData);

}  // namespace ninja_layout
