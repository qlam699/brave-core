/* Copyright (c) 2026 The Brave Authors. All rights reserved.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this file,
 * You can obtain one at https://mozilla.org/MPL/2.0/. */

#include "brave/browser/ui/peek/peek_utils.h"

#include "content/public/browser/page_navigator.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/site_instance.h"
#include "content/public/common/referrer.h"
#include "ui/base/page_transition_types.h"
#include "ui/base/window_open_disposition.h"
#include "url/gurl.h"
#include "url/origin.h"
#include "url/url_constants.h"

namespace peek {

bool IsPeekableURL(const GURL& url) {
  return url.is_valid() && url.SchemeIsHTTPOrHTTPS();
}

bool IsPeekableInitiator(const url::Origin& origin) {
  return !origin.opaque() && (origin.scheme() == url::kHttpScheme ||
                              origin.scheme() == url::kHttpsScheme);
}

content::OpenURLParams MakeOpenParams(content::RenderFrameHost& source_frame,
                                      const GURL& url) {
  content::OpenURLParams params(
      url, content::Referrer(), WindowOpenDisposition::kCurrentTab,
      ui::PAGE_TRANSITION_LINK, /*is_renderer_initiated=*/true);
  params.initiator_origin = source_frame.GetLastCommittedOrigin();
  params.initiator_navigation_state =
      source_frame.GetCurrentInitiatorNavigationState();
  params.source_site_instance = source_frame.GetSiteInstance();
  params.user_gesture = true;
  return params;
}

bool CanOpenInPeek(const content::OpenURLParams& params) {
  return IsPeekableURL(params.url) && params.initiator_origin.has_value() &&
         IsPeekableInitiator(*params.initiator_origin) &&
         params.initiator_navigation_state;
}

}  // namespace peek
