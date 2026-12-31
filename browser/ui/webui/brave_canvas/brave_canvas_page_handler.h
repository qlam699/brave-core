/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_WEBUI_BRAVE_CANVAS_BRAVE_CANVAS_PAGE_HANDLER_H_
#define BRAVE_BROWSER_UI_WEBUI_BRAVE_CANVAS_BRAVE_CANVAS_PAGE_HANDLER_H_

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/callback_list.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "brave/components/brave_canvas/common/brave_canvas.mojom.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "mojo/public/cpp/bindings/remote.h"

class BraveCanvasContextMenu;
class BrowserWindowInterface;

namespace content {
class WebContents;
}  // namespace content

namespace ninja_layout {
class WindowLayoutController;
}  // namespace ninja_layout

// Gives the canvas page the cards of one window. Web panel tabs have none.
class BraveCanvasPageHandler : public brave_canvas::mojom::PageHandler,
                               public TabStripModelObserver {
 public:
  BraveCanvasPageHandler(
      mojo::PendingRemote<brave_canvas::mojom::Page> page,
      mojo::PendingReceiver<brave_canvas::mojom::PageHandler> receiver,
      BrowserWindowInterface& browser,
      ninja_layout::WindowLayoutController& controller,
      content::WebContents& web_contents);
  BraveCanvasPageHandler(const BraveCanvasPageHandler&) = delete;
  BraveCanvasPageHandler& operator=(const BraveCanvasPageHandler&) = delete;
  ~BraveCanvasPageHandler() override;

  // brave_canvas::mojom::PageHandler:
  void GetState(GetStateCallback callback) override;
  void GetImage(int32_t id, GetImageCallback callback) override;
  void SetViewport(brave_canvas::mojom::ViewportPtr viewport) override;
  void MoveCards(
      std::vector<brave_canvas::mojom::CardPositionPtr> cards,
      std::vector<brave_canvas::mojom::StackPositionPtr> stacks) override;
  void OpenCard(int32_t id) override;
  void CloseTab(int32_t id) override;
  void ShowContextMenu(const std::vector<int32_t>& ids,
                       const std::string& stack_id,
                       bool stack_expanded,
                       double x,
                       double y) override;
  void RenameStack(const std::string& id, const std::string& title) override;

  // TabStripModelObserver:
  void OnTabStripModelChanged(
      TabStripModel* tab_strip_model,
      const TabStripModelChange& change,
      const TabStripSelectionChange& selection) override;
  void OnTabChangedAt(tabs::TabInterface* tab,
                      TabChangeType change_type) override;
  void OnTabGroupChanged(const TabGroupChange& change) override;
  void TabGroupedStateChanged(TabStripModel* tab_strip_model,
                              std::optional<tab_groups::TabGroupId> old_group,
                              std::optional<tab_groups::TabGroupId> new_group,
                              tabs::TabHandle tab) override;

 private:
  // Sends the state once the current changes are done.
  void SchedulePush();
  void Push();
  // Also gives a place to cards and stacks that have none.
  brave_canvas::mojom::StatePtr BuildState();
  // The tab strip index of a card, or nullopt once its tab is gone.
  std::optional<int> IndexOf(int32_t id) const;
  std::optional<tab_groups::TabGroupId> GroupOf(const std::string& id) const;

  mojo::Receiver<brave_canvas::mojom::PageHandler> receiver_;
  mojo::Remote<brave_canvas::mojom::Page> page_;
  const raw_ref<BrowserWindowInterface> browser_;
  const raw_ref<ninja_layout::WindowLayoutController> controller_;
  base::CallbackListSubscription cards_subscription_;
  base::CallbackListSubscription mode_subscription_;
  // The canvas page itself, to place the menu on screen.
  const raw_ref<content::WebContents> web_contents_;
  std::unique_ptr<BraveCanvasContextMenu> context_menu_;
  bool push_pending_ = false;
  base::WeakPtrFactory<BraveCanvasPageHandler> weak_factory_{this};
};

#endif  // BRAVE_BROWSER_UI_WEBUI_BRAVE_CANVAS_BRAVE_CANVAS_PAGE_HANDLER_H_
