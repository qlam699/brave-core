/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_VIEWS_LAYOUT_CANVAS_WEB_VIEW_H_
#define BRAVE_BROWSER_UI_VIEWS_LAYOUT_CANVAS_WEB_VIEW_H_

#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/controls/webview/webview.h"

class BrowserWindowInterface;

// Hosts the canvas page of one window.
class CanvasWebView : public views::WebView {
  METADATA_HEADER(CanvasWebView, views::WebView)

 public:
  explicit CanvasWebView(BrowserWindowInterface* browser);
  CanvasWebView(const CanvasWebView&) = delete;
  CanvasWebView& operator=(const CanvasWebView&) = delete;
  ~CanvasWebView() override;

  // The page is a native window: it has to be told to let clicks through to
  // the views drawn over it.
  void SetInteractive(bool interactive);
};

#endif  // BRAVE_BROWSER_UI_VIEWS_LAYOUT_CANVAS_WEB_VIEW_H_
