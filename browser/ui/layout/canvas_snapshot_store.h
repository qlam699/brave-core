/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_LAYOUT_CANVAS_SNAPSHOT_STORE_H_
#define BRAVE_BROWSER_UI_LAYOUT_CANVAS_SNAPSHOT_STORE_H_

#include <string>

#include "base/functional/callback_forward.h"

namespace base {
class FilePath;
}  // namespace base

class SkBitmap;

// The card images kept in a profile, so that they survive a restart. All disk
// work happens in order on one background sequence. Never call this for an off
// the record profile.
namespace ninja_layout::snapshot_store {

void Save(const base::FilePath& profile_path,
          const std::string& id,
          const SkBitmap& bitmap);
// Runs `callback` with an empty bitmap if there is no image.
void Load(const base::FilePath& profile_path,
          const std::string& id,
          base::OnceCallback<void(const SkBitmap&)> callback);
void Delete(const base::FilePath& profile_path, const std::string& id);
void DeleteAll(const base::FilePath& profile_path);

}  // namespace ninja_layout::snapshot_store

#endif  // BRAVE_BROWSER_UI_LAYOUT_CANVAS_SNAPSHOT_STORE_H_
