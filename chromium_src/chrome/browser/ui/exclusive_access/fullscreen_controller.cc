/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "chrome/browser/ui/exclusive_access/fullscreen_controller.h"

#include "build/build_config.h"
#include "content/public/browser/web_contents.h"

#if !BUILDFLAG(IS_ANDROID)
#include "brave/browser/ui/tabs/public/web_panel_marker.h"
#endif

namespace {

bool ShouldUseFullscreenWithinTabForWebPanel(
    content::WebContents* web_contents) {
#if !BUILDFLAG(IS_ANDROID)
  return web_contents &&
         WebPanelMarker::FromWebContents(web_contents) != nullptr;
#else
  return false;
#endif
}

}  // namespace

#include <chrome/browser/ui/exclusive_access/fullscreen_controller.cc>
