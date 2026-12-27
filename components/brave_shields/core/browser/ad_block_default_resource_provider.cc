// Copyright (c) 2022 The Brave Authors. All rights reserved.
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "brave/components/brave_shields/core/browser/ad_block_default_resource_provider.h"

#include <string>
#include <utility>

#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/task/thread_pool.h"
#include "brave/components/brave_component_updater/browser/dat_file_util.h"
#include "brave/components/brave_shields/core/browser/ad_block_component_installer.h"

namespace {

constexpr char kAdBlockResourcesFilename[] = "resources.json";

base::FilePath ResolveResourcesPath(const base::FilePath& component_path,
                                    const base::FilePath& fallback_path) {
  if (!component_path.empty()) {
    return component_path.AppendASCII(kAdBlockResourcesFilename);
  }
  if (!fallback_path.empty() && base::PathExists(fallback_path)) {
    return fallback_path;
  }
  return base::FilePath();
}

}  // namespace

namespace brave_shields {

AdBlockDefaultResourceProvider::AdBlockDefaultResourceProvider(
    component_updater::ComponentUpdateService* cus,
    base::FilePath fallback_resources_path)
    : fallback_resources_path_(std::move(fallback_resources_path)) {
  // Can be nullptr in unit tests
  if (!cus) {
    return;
  }

  RegisterAdBlockDefaultResourceComponent(
      cus,
      base::BindRepeating(&AdBlockDefaultResourceProvider::OnComponentReady,
                          weak_factory_.GetWeakPtr()));
}

AdBlockDefaultResourceProvider::~AdBlockDefaultResourceProvider() = default;

base::FilePath AdBlockDefaultResourceProvider::GetResourcesPath() {
  if (component_path_.empty()) {
    // Since we know it's empty return it as is.
    return component_path_;
  }

  return component_path_.AppendASCII(kAdBlockResourcesFilename);
}

void AdBlockDefaultResourceProvider::OnComponentReady(
    const base::FilePath& path) {
  component_path_ = path;
  base::FilePath resources_path = GetResourcesPath();

  if (resources_path.empty()) {
    // This should not happen, but if it does, we should not proceed.
    return;
  }

  LoadResourcesFromPath(
      resources_path,
      base::BindOnce(
          [](base::WeakPtr<AdBlockDefaultResourceProvider> provider,
             AdblockResourceStorageBox storage) {
            if (!provider) {
              return;
            }
            provider->NotifyResourcesLoaded(std::move(storage));
          },
          weak_factory_.GetWeakPtr()));
}

void AdBlockDefaultResourceProvider::OnFallbackResourcesReady() {
  if (!component_path_.empty() || fallback_resources_path_.empty()) {
    return;
  }

  LoadResourcesFromPath(
      fallback_resources_path_,
      base::BindOnce(
          [](base::WeakPtr<AdBlockDefaultResourceProvider> provider,
             AdblockResourceStorageBox storage) {
            if (!provider) {
              return;
            }
            provider->NotifyResourcesLoaded(std::move(storage));
          },
          weak_factory_.GetWeakPtr()));
}

void AdBlockDefaultResourceProvider::LoadResources(
    base::OnceCallback<void(AdblockResourceStorageBox)> cb) {
  base::FilePath component_path = component_path_;
  base::FilePath fallback_path = fallback_resources_path_;
  if (component_path.empty() && fallback_path.empty()) {
    // If the path is not ready yet, run the callback with empty resources to
    // avoid blocking filter data loads.
    auto empty_storage = adblock::new_empty_resource_storage();
    std::move(cb).Run(std::move(empty_storage));
    return;
  }

  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock()},
      base::BindOnce(&ResolveResourcesPath, component_path, fallback_path),
      base::BindOnce(
          [](base::WeakPtr<AdBlockDefaultResourceProvider> provider,
             base::OnceCallback<void(AdblockResourceStorageBox)> cb,
             const base::FilePath& resources_path) {
            if (!provider) {
              return;
            }
            if (resources_path.empty()) {
              std::move(cb).Run(adblock::new_empty_resource_storage());
              return;
            }
            provider->LoadResourcesFromPath(resources_path, std::move(cb));
          },
          weak_factory_.GetWeakPtr(), std::move(cb)));
}

void AdBlockDefaultResourceProvider::LoadResourcesFromPath(
    const base::FilePath& resources_path,
    base::OnceCallback<void(AdblockResourceStorageBox)> cb) {
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock()},
      base::BindOnce(&brave_component_updater::GetDATFileAsString,
                     resources_path),
      base::BindOnce(
          [](base::OnceCallback<void(AdblockResourceStorageBox)> cb,
             const std::string& resources_json) {
            auto storage = adblock::new_resource_storage(resources_json);
            std::move(cb).Run(std::move(storage));
          },
          std::move(cb)));
}

}  // namespace brave_shields
