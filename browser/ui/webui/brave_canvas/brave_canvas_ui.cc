/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/webui/brave_canvas/brave_canvas_ui.h"

#include <utility>

#include "brave/browser/ui/layout/window_layout_controller.h"
#include "brave/browser/ui/webui/brave_canvas/brave_canvas_page_handler.h"
#include "brave/browser/ui/webui/brave_webui_source.h"
#include "brave/components/brave_canvas/resources/grit/brave_canvas_generated_map.h"
#include "brave/components/constants/webui_url_constants.h"
#include "brave/grit/brave_generated_resources.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/webui/webui_embedding_context.h"
#include "components/grit/brave_components_resources.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/common/url_constants.h"
#include "services/network/public/mojom/content_security_policy.mojom.h"

BraveCanvasUI::BraveCanvasUI(content::WebUI* web_ui)
    : ui::MojoWebUIController(web_ui) {
  content::WebUIDataSource* source = CreateAndAddWebUIDataSource(
      web_ui, kBraveCanvasHost, kBraveCanvasGenerated, IDR_BRAVE_CANVAS_HTML);
  source->AddLocalizedString("showAll", IDS_BRAVE_CANVAS_SHOW_ALL);
  source->AddLocalizedString("actualSize", IDS_BRAVE_CANVAS_ACTUAL_SIZE);
  source->AddLocalizedString("untitledStack", IDS_BRAVE_CANVAS_UNTITLED_STACK);
  source->AddLocalizedString("groupName", IDS_BRAVE_CANVAS_GROUP_NAME);
  source->AddLocalizedString("canvas", IDS_BRAVE_CANVAS_ACCESSIBLE_NAME);
  // Favicons and card images arrive as data URLs.
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::ImgSrc,
      "img-src 'self' chrome://resources data:;");
}

BraveCanvasUI::~BraveCanvasUI() = default;

void BraveCanvasUI::BindInterface(
    mojo::PendingReceiver<brave_canvas::mojom::PageHandlerFactory> receiver) {
  factory_.reset();
  factory_.Bind(std::move(receiver));
}

void BraveCanvasUI::CreatePageHandler(
    mojo::PendingRemote<brave_canvas::mojom::Page> page,
    mojo::PendingReceiver<brave_canvas::mojom::PageHandler> handler) {
  content::WebContents* contents = web_ui()->GetWebContents();
  if (tabs::TabInterface::MaybeGetFromContents(contents)) {
    return;
  }
  auto* browser = webui::GetBrowserWindowInterface(contents);
  auto* controller = ninja_layout::WindowLayoutController::From(browser);
  if (!controller) {
    return;
  }
  handler_ = std::make_unique<BraveCanvasPageHandler>(
      std::move(page), std::move(handler), *browser, *controller, *contents);
}

WEB_UI_CONTROLLER_TYPE_IMPL(BraveCanvasUI)

BraveCanvasUIConfig::BraveCanvasUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme, kBraveCanvasHost) {}
