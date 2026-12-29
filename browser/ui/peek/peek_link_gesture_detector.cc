/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/peek/peek_link_gesture_detector.h"

#include "base/functional/bind.h"
#include "brave/browser/ui/peek/peek_utils.h"
#include "brave/browser/ui/peek/public/peek_controller.h"
#include "content/public/browser/page_navigator.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/drop_data.h"
#include "third_party/blink/public/common/input/web_input_event.h"
#include "third_party/blink/public/common/input/web_mouse_event.h"

namespace {

// How far, in DIPs, the pointer may drift during a long press. Further is a
// drag.
constexpr float kMaxDrift = 8;

}  // namespace

PeekLinkGestureDetector::PeekLinkGestureDetector(PeekController& controller,
                                                 content::WebContents& contents)
    : content::WebContentsObserver(&contents), controller_(controller) {
  // Widgets outlive this, so the callback holds a weak pointer.
  callback_ = base::BindRepeating(
      [](base::WeakPtr<PeekLinkGestureDetector> detector,
         const blink::WebMouseEvent& event) {
        return detector && detector->OnMouseEvent(event);
      },
      weak_factory_.GetWeakPtr());
  contents.ForEachRenderFrameHost(
      [this](content::RenderFrameHost* frame) { Watch(*frame); });
}

PeekLinkGestureDetector::~PeekLinkGestureDetector() = default;

void PeekLinkGestureDetector::RenderFrameCreated(
    content::RenderFrameHost* frame) {
  Watch(*frame);
}

void PeekLinkGestureDetector::RenderFrameHostChanged(
    content::RenderFrameHost* old_host,
    content::RenderFrameHost* new_host) {
  Watch(*new_host);
}

void PeekLinkGestureDetector::PrimaryPageChanged(content::Page& page) {
  timer_.Stop();
  target_url_ = GURL();
}

void PeekLinkGestureDetector::OnVisibilityChanged(
    content::Visibility visibility) {
  if (visibility == content::Visibility::HIDDEN) {
    timer_.Stop();
  }
}

void PeekLinkGestureDetector::DidStartDrag(
    content::RenderFrameHost* source_frame,
    const content::DropData& drop_data) {
  timer_.Stop();
  if (drop_data.url_infos.empty()) {
    return;
  }
  const GURL& url = drop_data.url_infos.front().url;
  // An image that isn't a link drags its own URL.
  if (url == drop_data.file_contents_source_url) {
    return;
  }
  controller_->OnLinkDragStarted(*source_frame, url);
}

void PeekLinkGestureDetector::Watch(content::RenderFrameHost& frame) {
  if (auto* widget = frame.GetRenderWidgetHost()) {
    // Frames can share a widget, which takes a callback only once.
    widget->RemoveMouseEventCallback(callback_);
    widget->AddMouseEventCallback(callback_);
  }
}

bool PeekLinkGestureDetector::OnMouseEvent(const blink::WebMouseEvent& event) {
  if (sending_release_) {
    return false;
  }

  const bool left = event.button == blink::WebPointerProperties::Button::kLeft;
  switch (event.GetType()) {
    case blink::WebInputEvent::Type::kMouseDown:
      drop_release_ = false;
      timer_.Stop();
      // Clicks with modifiers have meanings of their own.
      if (left && event.click_count <= 1 &&
          !(event.GetModifiers() & blink::WebInputEvent::kKeyModifiers) &&
          peek::IsPeekableURL(target_url_)) {
        pressed_url_ = target_url_;
        pressed_position_ = event.PositionInScreen();
        timer_.Start(FROM_HERE, kDelay, this,
                     &PeekLinkGestureDetector::OnLongPress);
      }
      return false;
    case blink::WebInputEvent::Type::kMouseMove:
      if ((event.PositionInScreen() - pressed_position_).Length() > kMaxDrift ||
          !(event.GetModifiers() & blink::WebInputEvent::kLeftButtonDown)) {
        timer_.Stop();
      }
      return false;
    case blink::WebInputEvent::Type::kMouseUp:
      timer_.Stop();
      if (left && drop_release_) {
        drop_release_ = false;
        return true;
      }
      return false;
    default:
      return false;
  }
}

void PeekLinkGestureDetector::OnLongPress() {
  content::WebContents* contents = web_contents();
  // The page may have changed what is under the pointer.
  if (!contents || target_url_ != pressed_url_ ||
      !controller_->CanOpenFrom(contents)) {
    return;
  }

  // The press focused the frame holding the link.
  content::RenderFrameHost* frame = contents->GetFocusedFrame();
  if (!frame) {
    frame = contents->GetPrimaryMainFrame();
  }

  const content::OpenURLParams params =
      peek::MakeOpenParams(*frame, pressed_url_);
  if (!peek::CanOpenInPeek(params)) {
    return;
  }

  // Releases the button outside the page, so the link isn't clicked when the
  // user lets go.
  auto* widget = frame->GetRenderWidgetHost();
  blink::WebMouseEvent release(blink::WebInputEvent::Type::kMouseUp,
                               blink::WebInputEvent::kNoModifiers,
                               base::TimeTicks::Now());
  release.button = blink::WebPointerProperties::Button::kLeft;
  release.click_count = 1;
  release.SetPositionInWidget(-1, -1);
  release.SetPositionInScreen(pressed_position_);
  drop_release_ = true;
  sending_release_ = true;
  widget->ForwardMouseEvent(release);
  sending_release_ = false;

  controller_->Open(*contents, params);
}
