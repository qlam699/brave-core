// Copyright (c) 2026 The Brave Authors. All rights reserved.
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this file,
// You can obtain one at https://mozilla.org/MPL/2.0/.

#include "chrome/browser/ui/browser_tabrestore.h"

#include "brave/browser/ui/tabs/tree_tab_session_manager.h"
#include "brave/components/containers/buildflags/buildflags.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"

#if BUILDFLAG(ENABLE_CONTAINERS)
#include "brave/components/containers/content/browser/tab_restore_utils.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/tab_contents/tab_util.h"
#include "chrome/browser/ui/webui/chrome_web_ui_controller_factory.h"
#include "components/sessions/core/serialized_navigation_entry.h"
#include "content/public/browser/site_instance.h"
#include "content/public/browser/web_contents.h"
#include "url/gurl.h"
#endif  // BUILDFLAG(ENABLE_CONTAINERS)

namespace pinned_tab_reset {

void MaybeRestoreFromExtraData(
    BrowserWindowInterface* browser,
    content::WebContents* restored_contents,
    const std::map<std::string, std::string>& extra_data);

}  // namespace pinned_tab_reset

namespace ninja_layout {

void RestoreTabExtraData(BrowserWindowInterface* browser,
                         content::WebContents* contents,
                         const std::map<std::string, std::string>& extra_data);

}  // namespace ninja_layout

namespace {

#if BUILDFLAG(ENABLE_CONTAINERS)
void MaybeSetContainerSiteInstance(
    BrowserWindowInterface* browser,
    base::span<const sessions::SerializedNavigationEntry> navigations,
    int selected_navigation,
    content::WebContents::CreateParams* create_params) {
  auto storage_partition_config =
      containers::GetStoragePartitionConfigToRestore(
          browser->GetProfile(), navigations, selected_navigation);
  if (!storage_partition_config) {
    return;
  }

  // Chromium defers WebUI SiteInstance creation on restore so the view is not
  // created before layout (https://crrev.com/c/8287626). Pin the container
  // partition with a blank SiteInstance instead; skipping this loads
  // chrome:// pages in the default partition and session save CHECKs.
  const GURL& url = navigations[selected_navigation].virtual_url();
  if (ChromeWebUIControllerFactory::GetInstance()->UseWebUIForURL(
          browser->GetProfile(), url)) {
    create_params->site_instance =
        content::SiteInstance::CreateForFixedStoragePartition(
            browser->GetProfile(), GURL(), *storage_partition_config);
    return;
  }
  create_params->site_instance = tab_util::GetSiteInstanceForNewTab(
      browser->GetProfile(), url, std::move(storage_partition_config));
}
#endif  // BUILDFLAG(ENABLE_CONTAINERS)

content::WebContents* MaybeRestoreBraveExtraData(
    BrowserWindowInterface* browser,
    content::WebContents* restored_web_contents,
    const std::map<std::string, std::string>& extra_data) {
  // Also restores the URL of a pinned tab.
  pinned_tab_reset::MaybeRestoreFromExtraData(browser, restored_web_contents,
                                              extra_data);
  ninja_layout::RestoreTabExtraData(browser, restored_web_contents, extra_data);
  if (auto* tree_tab_session_manager = TreeTabSessionManager::From(browser)) {
    // tree tab session manager is only available when the browser is normal
    // browser.
    tree_tab_session_manager->MaybeRestoreTabTreeHierarchy(
        restored_web_contents, extra_data);
  }
  return restored_web_contents;
}

}  // namespace

#include <chrome/browser/ui/browser_tabrestore.cc>
