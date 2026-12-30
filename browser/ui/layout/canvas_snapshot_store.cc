/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/layout/canvas_snapshot_store.h"

#include <algorithm>
#include <optional>
#include <vector>

#include "base/files/file_enumerator.h"
#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/task/lazy_thread_pool_task_runner.h"
#include "base/task/sequenced_task_runner.h"
#include "base/uuid.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/gfx/codec/jpeg_codec.h"

namespace ninja_layout::snapshot_store {

namespace {

constexpr int64_t kMaxTotalBytes = 100 * 1024 * 1024;
constexpr int kJpegQuality = 80;

base::LazyThreadPoolSequencedTaskRunner g_task_runner =
    LAZY_THREAD_POOL_SEQUENCED_TASK_RUNNER_INITIALIZER(
        base::TaskTraits(base::MayBlock(),
                         base::TaskPriority::USER_VISIBLE,
                         base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN));

base::FilePath Directory(const base::FilePath& profile_path) {
  return profile_path.AppendASCII("Canvas Snapshots");
}

// Ids come from session files, so only a UUID may become a file name.
std::optional<base::FilePath> PathFor(const base::FilePath& profile_path,
                                      const std::string& id) {
  if (!base::Uuid::ParseLowercase(id).is_valid()) {
    return std::nullopt;
  }
  return Directory(profile_path).AppendASCII(id + ".jpg");
}

// Removes the oldest images while the directory is over the cap.
void Prune(const base::FilePath& directory) {
  struct Entry {
    base::Time time;
    base::FilePath path;
    int64_t size;
  };
  std::vector<Entry> entries;
  int64_t total = 0;
  base::FileEnumerator files(directory, /*recursive=*/false,
                             base::FileEnumerator::FILES);
  for (base::FilePath path = files.Next(); !path.empty(); path = files.Next()) {
    const auto info = files.GetInfo();
    entries.push_back({info.GetLastModifiedTime(), path, info.GetSize()});
    total += info.GetSize();
  }
  std::ranges::sort(entries, {}, &Entry::time);
  for (const auto& entry : entries) {
    if (total <= kMaxTotalBytes) {
      return;
    }
    if (base::DeleteFile(entry.path)) {
      total -= entry.size;
    }
  }
}

}  // namespace

void Save(const base::FilePath& profile_path,
          const std::string& id,
          const SkBitmap& bitmap) {
  const auto path = PathFor(profile_path, id);
  if (!path || bitmap.drawsNothing()) {
    return;
  }
  g_task_runner.Get()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](const base::FilePath& path, const SkBitmap& bitmap) {
                       const auto data =
                           gfx::JPEGCodec::Encode(bitmap, kJpegQuality);
                       if (!data || !base::CreateDirectory(path.DirName())) {
                         return;
                       }
                       base::WriteFile(path, *data);
                       Prune(path.DirName());
                     },
                     *path, bitmap));
}

void Load(const base::FilePath& profile_path,
          const std::string& id,
          base::OnceCallback<void(const SkBitmap&)> callback) {
  const auto path = PathFor(profile_path, id);
  if (!path) {
    return;
  }
  g_task_runner.Get()->PostTaskAndReplyWithResult(
      FROM_HERE,
      base::BindOnce(
          [](const base::FilePath& path) {
            const auto data = base::ReadFileToBytes(path);
            return data ? gfx::JPEGCodec::Decode(*data) : SkBitmap();
          },
          *path),
      std::move(callback));
}

void Delete(const base::FilePath& profile_path, const std::string& id) {
  if (const auto path = PathFor(profile_path, id)) {
    g_task_runner.Get()->PostTask(
        FROM_HERE,
        base::BindOnce(base::IgnoreResult(&base::DeleteFile), *path));
  }
}

void DeleteAll(const base::FilePath& profile_path) {
  g_task_runner.Get()->PostTask(
      FROM_HERE, base::BindOnce(base::IgnoreResult(&base::DeletePathRecursively),
                                Directory(profile_path)));
}

}  // namespace ninja_layout::snapshot_store
