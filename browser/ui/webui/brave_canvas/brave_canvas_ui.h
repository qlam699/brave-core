/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_WEBUI_BRAVE_CANVAS_BRAVE_CANVAS_UI_H_
#define BRAVE_BROWSER_UI_WEBUI_BRAVE_CANVAS_BRAVE_CANVAS_UI_H_

#include <memory>

#include "brave/components/brave_canvas/common/brave_canvas.mojom.h"
#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "ui/webui/mojo_web_ui_controller.h"

class BraveCanvasPageHandler;

// The page the canvas layout is drawn by. It works only where the window puts
// it, not in a tab.
class BraveCanvasUI : public ui::MojoWebUIController,
                      public brave_canvas::mojom::PageHandlerFactory {
 public:
  explicit BraveCanvasUI(content::WebUI* web_ui);
  BraveCanvasUI(const BraveCanvasUI&) = delete;
  BraveCanvasUI& operator=(const BraveCanvasUI&) = delete;
  ~BraveCanvasUI() override;

  void BindInterface(
      mojo::PendingReceiver<brave_canvas::mojom::PageHandlerFactory> receiver);

 private:
  // brave_canvas::mojom::PageHandlerFactory:
  void CreatePageHandler(
      mojo::PendingRemote<brave_canvas::mojom::Page> page,
      mojo::PendingReceiver<brave_canvas::mojom::PageHandler> handler) override;

  std::unique_ptr<BraveCanvasPageHandler> handler_;
  mojo::Receiver<brave_canvas::mojom::PageHandlerFactory> factory_{this};

  WEB_UI_CONTROLLER_TYPE_DECL();
};

class BraveCanvasUIConfig
    : public content::DefaultWebUIConfig<BraveCanvasUI> {
 public:
  BraveCanvasUIConfig();
};

#endif  // BRAVE_BROWSER_UI_WEBUI_BRAVE_CANVAS_BRAVE_CANVAS_UI_H_
