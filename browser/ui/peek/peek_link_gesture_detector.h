/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#ifndef BRAVE_BROWSER_UI_PEEK_PEEK_LINK_GESTURE_DETECTOR_H_
#define BRAVE_BROWSER_UI_PEEK_PEEK_LINK_GESTURE_DETECTOR_H_

#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "content/public/browser/render_widget_host.h"
#include "content/public/browser/web_contents_observer.h"
#include "ui/gfx/geometry/point_f.h"
#include "url/gurl.h"

class PeekController;

namespace blink {
class WebMouseEvent;
}  // namespace blink

// Watches one tab for the gestures that open a link in Peek: holding the left
// mouse button still on it, and dragging it, which offers a drop zone. This is
// done here rather than in the page, so it needs no renderer changes.
class PeekLinkGestureDetector : public content::WebContentsObserver {
 public:
  static constexpr base::TimeDelta kDelay = base::Seconds(1);

  PeekLinkGestureDetector(PeekController& controller,
                          content::WebContents& contents);
  PeekLinkGestureDetector(const PeekLinkGestureDetector&) = delete;
  PeekLinkGestureDetector& operator=(const PeekLinkGestureDetector&) = delete;
  ~PeekLinkGestureDetector() override;

  // The link under the pointer, empty if there is none.
  const GURL& target_url() const { return target_url_; }
  void set_target_url(const GURL& url) { target_url_ = url; }

  // content::WebContentsObserver:
  void DidStartDrag(content::RenderFrameHost* source_frame,
                    const content::DropData& drop_data) override;
  void RenderFrameCreated(content::RenderFrameHost* frame) override;
  void RenderFrameHostChanged(content::RenderFrameHost* old_host,
                              content::RenderFrameHost* new_host) override;
  void PrimaryPageChanged(content::Page& page) override;
  void OnVisibilityChanged(content::Visibility visibility) override;

 private:
  void Watch(content::RenderFrameHost& frame);
  // Returns true to keep `event` from the page.
  bool OnMouseEvent(const blink::WebMouseEvent& event);
  void OnLongPress();

  const raw_ref<PeekController> controller_;

  GURL target_url_;
  // The link and the screen position of the press being timed.
  GURL pressed_url_;
  gfx::PointF pressed_position_;
  base::OneShotTimer timer_;
  // Set after a long press: the button's release was already sent to the page,
  // so the real one is dropped.
  bool drop_release_ = false;
  bool sending_release_ = false;

  content::RenderWidgetHost::MouseEventCallback callback_;
  base::WeakPtrFactory<PeekLinkGestureDetector> weak_factory_{this};
};

#endif  // BRAVE_BROWSER_UI_PEEK_PEEK_LINK_GESTURE_DETECTOR_H_
