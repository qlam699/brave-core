/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_LAYOUT_CANVAS_TAB_DATA_H_
#define BRAVE_BROWSER_UI_LAYOUT_CANVAS_TAB_DATA_H_

#include "base/memory/weak_ptr.h"
#include "brave/browser/ui/layout/canvas_model.h"
#include "content/public/browser/web_contents_user_data.h"
#include "ui/gfx/image/image_skia.h"

namespace ninja_layout {

// The card of one tab.
class CanvasTabData : public content::WebContentsUserData<CanvasTabData> {
 public:
  ~CanvasTabData() override;

  CardState& state() { return state_; }
  void set_state(CardState state);
  const gfx::ImageSkia& snapshot() const { return snapshot_; }
  void set_snapshot(const gfx::ImageSkia& snapshot) {
    snapshot_ = snapshot;
    ++image_version_;
  }
  // Changes with the image; 0 while there is none.
  uint32_t image_version() const {
    return snapshot_.isNull() ? 0 : image_version_;
  }

  // True once, the first time the stored image should be read.
  bool TakeLoadRequest();

  base::WeakPtr<CanvasTabData> GetWeakPtr();

 private:
  friend WebContentsUserData;
  explicit CanvasTabData(content::WebContents* contents);

  CardState state_;
  gfx::ImageSkia snapshot_;
  uint32_t image_version_ = 0;
  bool load_requested_ = false;
  base::WeakPtrFactory<CanvasTabData> weak_factory_{this};

  WEB_CONTENTS_USER_DATA_KEY_DECL();
};

}  // namespace ninja_layout

#endif  // BRAVE_BROWSER_UI_LAYOUT_CANVAS_TAB_DATA_H_
