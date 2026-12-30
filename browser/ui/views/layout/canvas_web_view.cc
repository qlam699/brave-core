/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/views/layout/canvas_web_view.h"

#include "brave/components/constants/webui_url_constants.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/webui/webui_embedding_context.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "url/gurl.h"

#if defined(USE_AURA)
#include "ui/aura/window.h"
#endif

CanvasWebView::CanvasWebView(BrowserWindowInterface* browser)
    : views::WebView(browser->GetProfile()) {
  // Browser shortcuts keep working while the canvas has focus.
  set_allow_accelerators_deprecated(true);
  webui::SetBrowserWindowInterface(GetWebContents(), browser);
  LoadInitialURL(GURL(kBraveCanvasURL));
}

CanvasWebView::~CanvasWebView() = default;

void CanvasWebView::SetInteractive(bool interactive) {
#if defined(USE_AURA)
  GetWebContents()->GetNativeView()->SetEventTargetingPolicy(
      interactive ? aura::EventTargetingPolicy::kTargetAndDescendants
                  : aura::EventTargetingPolicy::kNone);
#endif
}

BEGIN_METADATA(CanvasWebView)
END_METADATA
