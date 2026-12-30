/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/layout/window_layout_controller.h"

#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/task/bind_post_task.h"
#include "base/time/time.h"
#include "brave/browser/sessions/brave_session_keys.h"
#include "brave/browser/ui/layout/canvas_snapshot_store.h"
#include "brave/browser/ui/layout/canvas_tab_data.h"
#include "brave/browser/ui/tabs/brave_tab_prefs.h"
#include "brave/browser/ui/tabs/public/web_panel_marker.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/sessions/session_service.h"
#include "chrome/browser/sessions/session_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/common/webui_url_constants.h"
#include "components/prefs/pref_service.h"
#include "components/sessions/content/session_tab_helper.h"
#include "components/viz/common/frame_sinks/copy_output_result.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/render_widget_host_view.h"
#include "content/public/browser/web_contents.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/base/page_transition_types.h"
#include "ui/gfx/geometry/size_conversions.h"
#include "url/gurl.h"

namespace ninja_layout {

DEFINE_USER_DATA(WindowLayoutController);

namespace {

// Card images are 16:9, at twice the size they have at 100% zoom.
constexpr gfx::Size kSnapshotSize(640, 360);
constexpr base::TimeDelta kSnapshotTimeout = base::Seconds(3);

}  // namespace

WindowLayoutController::WindowLayoutController(BrowserWindowInterface& browser)
    : browser_(browser),
      scoped_unowned_user_data_(browser.GetUnownedUserDataHost(), *this) {
  mode_ = LayoutModeFromString(browser.GetProfile()->GetPrefs()->GetString(
                                   brave_tabs::kLastUsedWindowLayout))
              .value_or(LayoutMode::kTabs);
  browser.GetTabStripModel()->AddObserver(this);
}

WindowLayoutController::~WindowLayoutController() = default;

// static
WindowLayoutController* WindowLayoutController::From(
    BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

void WindowLayoutController::OpenCard(int index) {
  auto* tab_strip = browser_->GetTabStripModel();
  if (mode_ != LayoutMode::kCanvas || !tab_strip->ContainsIndex(index)) {
    return;
  }
  const bool was_open = card_view_ != CardView::kNone;
  if (!was_open) {
    card_view_ = CardView::kPreview;
  }
  tab_strip->ActivateTabAt(index);
  if (!was_open) {
    mode_changed_callbacks_.Notify();
  }
}

void WindowLayoutController::ToggleCardExpanded() {
  if (card_view_ != CardView::kNone) {
    card_view_ =
        card_view_ == CardView::kPreview ? CardView::kFull : CardView::kPreview;
    mode_changed_callbacks_.Notify();
  }
}

bool WindowLayoutController::CloseCard() {
  if (card_view_ == CardView::kNone) {
    return false;
  }
  CaptureSnapshot(browser_->GetTabStripModel()->GetActiveWebContents());
  card_view_ = CardView::kNone;
  mode_changed_callbacks_.Notify();
  return true;
}

void WindowLayoutController::SetViewport(const CanvasViewport& viewport) {
  viewport_ = viewport;
  SaveToSession();
}

void WindowLayoutController::SaveCard(content::WebContents* contents) {
  auto* data = CanvasTabData::FromWebContents(contents);
  if (!data) {
    return;
  }
  if (auto* service = SessionServiceFactory::GetForProfileIfExisting(
          browser_->GetProfile())) {
    service->AddTabExtraData(browser_->GetSessionID(),
                             sessions::SessionTabHelper::IdForTab(contents),
                             kBraveCanvasCardKey,
                             SerializeCardState(data->state()));
  }
}

base::CallbackListSubscription WindowLayoutController::AddCardsRestoredCallback(
    base::RepeatingClosure callback) {
  return cards_restored_callbacks_.Add(std::move(callback));
}

void WindowLayoutController::NotifyCardsRestored() {
  cards_restored_callbacks_.Notify();
}

void WindowLayoutController::LoadSnapshot(content::WebContents* contents,
                                          base::OnceClosure on_loaded) {
  auto* data = CanvasTabData::FromWebContents(contents);
  if (!data || browser_->GetProfile()->IsOffTheRecord() ||
      !data->TakeLoadRequest() || !data->snapshot().isNull()) {
    return;
  }
  snapshot_store::Load(
      browser_->GetProfile()->GetPath(), data->state().id,
      base::BindOnce(
          [](base::WeakPtr<CanvasTabData> data, base::OnceClosure on_loaded,
             const SkBitmap& bitmap) {
            // A newer capture wins over the stored image.
            if (!data || bitmap.drawsNothing() || !data->snapshot().isNull()) {
              return;
            }
            data->set_snapshot(gfx::ImageSkia::CreateFrom1xBitmap(bitmap));
            std::move(on_loaded).Run();
          },
          data->GetWeakPtr(), std::move(on_loaded)));
}

void WindowLayoutController::CaptureSnapshot(content::WebContents* contents) {
  auto* view = contents ? contents->GetRenderWidgetHostView() : nullptr;
  if (!view || !view->IsSurfaceAvailableForCopy() ||
      WebPanelMarker::FromWebContents(contents)) {
    return;
  }
  const gfx::Size size = view->GetViewBounds().size();
  if (size.IsEmpty()) {
    return;
  }
  // The top of the page, in the card's aspect ratio.
  const gfx::Rect source(
      size.width(),
      std::min(size.height(),
               size.width() * kSnapshotSize.height() / kSnapshotSize.width()));
  // Keeps the page drawn until the copy is done, as it is about to be hidden.
  auto capture_handle = contents->IncrementCapturerCount(
      gfx::Size(), /*stay_hidden=*/true, /*stay_awake=*/false,
      /*is_activity=*/false);
  view->CopyFromSurfaceSecure(
      source, kSnapshotSize, kSnapshotTimeout,
      base::BindPostTaskToCurrentDefault(base::BindOnce(
          [](base::WeakPtr<WindowLayoutController> self,
             base::WeakPtr<content::WebContents> contents,
             base::ScopedClosureRunner capture_handle,
             const content::CopyFromSurfaceResult& result) {
            if (self && result.has_value()) {
              self->OnSnapshotCaptured(contents, std::move(capture_handle),
                                       result->bitmap);
            }
          },
          weak_factory_.GetWeakPtr(), contents->GetWeakPtr(),
          std::move(capture_handle))));
}

void WindowLayoutController::OnSnapshotCaptured(
    base::WeakPtr<content::WebContents> contents,
    base::ScopedClosureRunner capture_handle,
    const SkBitmap& bitmap) {
  if (!contents || bitmap.drawsNothing()) {
    return;
  }
  CanvasTabData::CreateForWebContents(contents.get());
  auto* data = CanvasTabData::FromWebContents(contents.get());
  data->set_snapshot(gfx::ImageSkia::CreateFrom1xBitmap(bitmap));
  if (!browser_->GetProfile()->IsOffTheRecord()) {
    snapshot_store::Save(browser_->GetProfile()->GetPath(), data->state().id,
                         bitmap);
    SaveCard(contents.get());
  }
  cards_restored_callbacks_.Notify();
}

void WindowLayoutController::DidStartNavigation(
    content::NavigationHandle* navigation_handle) {
  // Something the user asked for from the browser, such as an address: show
  // the page it loads in, rather than loading it behind the canvas.
  if (mode_ != LayoutMode::kCanvas || card_view_ != CardView::kNone ||
      !navigation_handle->IsInPrimaryMainFrame() ||
      navigation_handle->IsRendererInitiated() ||
      navigation_handle->GetRestoreType() !=
          content::RestoreType::kNotRestored) {
    return;
  }
  const ui::PageTransition transition = navigation_handle->GetPageTransition();
  if ((transition & ui::PAGE_TRANSITION_FROM_ADDRESS_BAR) ||
      ui::PageTransitionCoreTypeIs(transition,
                                   ui::PAGE_TRANSITION_AUTO_BOOKMARK)) {
    OpenCard(browser_->GetTabStripModel()->active_index());
  }
}

void WindowLayoutController::SetMode(LayoutMode mode) {
  // A private window must leave nothing behind.
  if (!browser_->GetProfile()->IsOffTheRecord()) {
    browser_->GetProfile()->GetPrefs()->SetString(
        brave_tabs::kLastUsedWindowLayout,
        std::string(LayoutModeToString(mode)));
  }
  // Choosing the canvas again returns to it from an open card.
  if (mode == LayoutMode::kCanvas && CloseCard()) {
    return;
  }
  ApplyMode(mode);
}

void WindowLayoutController::RestoreViewport(const CanvasViewport& viewport) {
  viewport_ = viewport;
  SaveToSession();
  cards_restored_callbacks_.Notify();
}

void WindowLayoutController::RestoreMode(LayoutMode mode) {
  ApplyMode(mode);
}

base::CallbackListSubscription WindowLayoutController::AddModeChangedCallback(
    base::RepeatingClosure callback) {
  return mode_changed_callbacks_.Add(std::move(callback));
}

void WindowLayoutController::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  // The session only tracks a window once it has a tab. Without this, a window
  // whose layout was never changed would follow the pref after a restart.
  if (change.type() == TabStripModelChange::kInserted) {
    SaveToSession();
    // A tab moved from another window brings its card with it.
    for (const auto& inserted : change.GetInsert()->contents) {
      SaveCard(inserted.contents);
    }
  } else if (change.type() == TabStripModelChange::kReplaced) {
    // Discarding replaces the contents; the card stays.
    auto* replace = change.GetReplace();
    if (auto* old_data =
            CanvasTabData::FromWebContents(replace->old_contents)) {
      CanvasTabData::CreateForWebContents(replace->new_contents);
      auto* data = CanvasTabData::FromWebContents(replace->new_contents);
      data->set_state(old_data->state());
      data->set_snapshot(old_data->snapshot());
      SaveCard(replace->new_contents);
    }
  } else if (change.type() == TabStripModelChange::kRemoved &&
             !tab_strip_model->closing_all()) {
    // A closed tab's image goes. Closing a whole window keeps them, as the
    // window can be restored.
    for (const auto& removed : change.GetRemove()->contents) {
      auto* data = CanvasTabData::FromWebContents(removed.contents);
      if (data && removed.remove_reason == TabRemovedReason::kDeleted &&
          !browser_->GetProfile()->IsOffTheRecord()) {
        snapshot_store::Delete(browser_->GetProfile()->GetPath(),
                               data->state().id);
      }
    }
  }

  if (selection.active_tab_changed() ||
      change.type() == TabStripModelChange::kReplaced) {
    // The tab being left, unless it was closed.
    const bool page_shown =
        mode_ == LayoutMode::kTabs || card_view_ != CardView::kNone;
    if (page_shown && selection.old_contents &&
        tab_strip_model->GetIndexOfWebContents(selection.old_contents) !=
            TabStripModel::kNoTab) {
      CaptureSnapshot(selection.old_contents);
    }
    Observe(tab_strip_model->GetActiveWebContents());
  }

  // A new tab page asked for in the canvas opens in the preview, where the
  // address can be typed.
  if (mode_ == LayoutMode::kCanvas && card_view_ == CardView::kNone &&
      change.type() == TabStripModelChange::kInserted &&
      selection.active_tab_changed()) {
    auto* contents = tab_strip_model->GetActiveWebContents();
    if (contents &&
        contents->GetVisibleURL() == GURL(chrome::kChromeUINewTabURL)) {
      card_view_ = CardView::kPreview;
      mode_changed_callbacks_.Notify();
    }
  }

  // Closing the page of the open card leads back to the canvas.
  if (card_view_ != CardView::kNone &&
      change.type() == TabStripModelChange::kRemoved &&
      selection.active_tab_changed()) {
    card_view_ = CardView::kNone;
    mode_changed_callbacks_.Notify();
  }
}

void WindowLayoutController::ApplyMode(LayoutMode mode) {
  if (mode_ == mode) {
    return;
  }
  if (mode == LayoutMode::kCanvas) {
    CaptureSnapshot(browser_->GetTabStripModel()->GetActiveWebContents());
  }
  card_view_ = CardView::kNone;
  mode_ = mode;
  SaveToSession();
  mode_changed_callbacks_.Notify();
}

void WindowLayoutController::SaveToSession() {
  // There is no session service for private profiles.
  if (auto* service = SessionServiceFactory::GetForProfileIfExisting(
          browser_->GetProfile())) {
    service->AddWindowExtraData(browser_->GetSessionID(), kBraveWindowLayoutKey,
                                std::string(LayoutModeToString(mode_)));
    service->AddWindowExtraData(browser_->GetSessionID(),
                                kBraveCanvasViewportKey,
                                SerializeViewport(viewport_));
  }
}

}  // namespace ninja_layout
