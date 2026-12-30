/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

// Saves and restores a window's layout. The Chromium overrides that call these
// declare them locally, so they need no dependency on this target.

#include <map>
#include <string>

#include "brave/browser/sessions/brave_session_keys.h"
#include "brave/browser/ui/layout/canvas_tab_data.h"
#include "brave/browser/ui/layout/window_layout_controller.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "components/sessions/content/session_tab_helper.h"
#include "components/sessions/core/command_storage_manager.h"
#include "components/sessions/core/session_service_commands.h"

namespace ninja_layout {

// Writes the layout again when the session file is rebuilt.
void AppendSessionCommands(
    BrowserWindowInterface* browser,
    sessions::CommandStorageManager* command_storage_manager) {
  if (auto* controller = WindowLayoutController::From(browser)) {
    command_storage_manager->AppendRebuildCommand(
        sessions::CreateAddWindowExtraDataCommand(
            browser->GetSessionID(), kBraveWindowLayoutKey,
            std::string(LayoutModeToString(controller->mode()))));
    command_storage_manager->AppendRebuildCommand(
        sessions::CreateAddWindowExtraDataCommand(
            browser->GetSessionID(), kBraveCanvasViewportKey,
            SerializeViewport(controller->viewport())));
    for (const auto* tab : *browser->GetTabStripModel()) {
      auto* contents = tab->GetContents();
      if (auto* data = CanvasTabData::FromWebContents(contents)) {
        command_storage_manager->AppendRebuildCommand(
            sessions::CreateAddTabExtraDataCommand(
                sessions::SessionTabHelper::IdForTab(contents),
                kBraveCanvasCardKey, SerializeCardState(data->state())));
      }
    }
  }
}

// For the "reopen closed window" list.
void PopulateWindowExtraData(BrowserWindowInterface& browser,
                             std::map<std::string, std::string>& extra_data) {
  if (auto* controller = WindowLayoutController::From(&browser)) {
    extra_data[kBraveWindowLayoutKey] = LayoutModeToString(controller->mode());
    extra_data[kBraveCanvasViewportKey] =
        SerializeViewport(controller->viewport());
  }
}

// For the "reopen closed tab" list.
void PopulateTabExtraData(BrowserWindowInterface& browser,
                          int index,
                          std::map<std::string, std::string>& extra_data) {
  auto* contents = browser.GetTabStripModel()->GetWebContentsAt(index);
  if (auto* data =
          contents ? CanvasTabData::FromWebContents(contents) : nullptr) {
    extra_data[kBraveCanvasCardKey] = SerializeCardState(data->state());
  }
}

void RestoreTabExtraData(BrowserWindowInterface* browser,
                         content::WebContents* contents,
                         const std::map<std::string, std::string>& extra_data) {
  const auto it = extra_data.find(kBraveCanvasCardKey);
  if (it == extra_data.end()) {
    return;
  }
  auto state = ParseCardState(it->second);
  if (!state) {
    return;
  }
  CanvasTabData::CreateForWebContents(contents);
  CanvasTabData::FromWebContents(contents)->set_state(std::move(*state));
  if (auto* controller = WindowLayoutController::From(browser)) {
    controller->SaveCard(contents);
    controller->NotifyCardsRestored();
  }
}

void RestoreFromWindowExtraData(
    BrowserWindowInterface* browser,
    const std::map<std::string, std::string>& extra_data) {
  auto* controller = WindowLayoutController::From(browser);
  if (!controller) {
    return;
  }
  if (const auto viewport_it = extra_data.find(kBraveCanvasViewportKey);
      viewport_it != extra_data.end()) {
    if (const auto viewport = ParseViewport(viewport_it->second)) {
      controller->RestoreViewport(*viewport);
    }
  }
  const auto it = extra_data.find(kBraveWindowLayoutKey);
  if (it == extra_data.end()) {
    return;
  }
  if (const auto mode = LayoutModeFromString(it->second)) {
    controller->RestoreMode(*mode);
  }
}

}  // namespace ninja_layout
