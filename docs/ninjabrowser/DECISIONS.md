# Decisions

Last updated: 2026-12-27. User confirmed D1 and D2 during Phase 0. D3 and
D4 were requested on 2026-12-26. The flush dark-blue panel edge was
requested on 2026-12-27. D5 and D6 were requested on 2026-12-27.

## Confirmed working rules

These come from the project rule and the 2026-12-26 inspection. They are
already in force for agents.

| ID | Decision |
| --- | --- |
| R1 | Reuse Brave sidebar, vertical tabs, web panel, and `TabStripModel`. |
| R2 | Do not create a second tab model or a second sidebar. |
| R3 | Disable optional Brave features with GN args, never by deleting directories. |
| R4 | Do not use `is_brave_origin_branded=true` for ninjabrowser. |
| R5 | Keep panel pages unprivileged. No internal bindings on website panels. |
| R6 | Preserve `src/brave/build/commands/lib/repositories.ts` local diff. |
| R7 | Treat ~2940 patched Chromium files in `src/` as brave-core state, not ninjabrowser work. |
| R8 | Implement in small phases. Do not start broad product edits before the MVP plan is confirmed. |

## Confirmed product decisions

| ID | Decision | Source |
| --- | --- | --- |
| D1 | Enable `kSidebarWebPanel` by default for ninjabrowser. | User confirmation, 2026-12-26 |
| D2 | Keep panel `WebContents` when the panel is only collapsed/hidden. Full close still cleans up the panel tab/contents. | User confirmation, 2026-12-26 |
| D3 | The web panel must block the same Shields/adblock rules as the main tab. | User request, 2026-12-26 |
| D4 | Open the web panel as a floating overlay on top of the main content. Do not resize the main browser contents. | User request, 2026-12-26 |
| D5 | Keep the web panel separate from the main tab strip. Opening a panel site must not show or pin that page as a main tab. | User request, 2026-12-27 |
| D6 | Show a small audio badge on the sidebar web-panel icon while that panel page is playing sound. | User request, 2026-12-27 |

D1 is implemented: `kSidebarWebPanel` is enabled by default.

D2 is implemented: closing, toggling, or swapping away from the web panel
hides the UI and keeps the same `WebContents` alive, so page session and
media continue. Reopening the same URL shows that live page again. The
panel tab is still destroyed when the URL is replaced, the item stops being
a web-panel item, the pinned panel tab is closed, or the window shuts down.
This matches the 2026-12-26 request that close/reopen keep the session and
audio, including while the sidebar web panel is closed.

D3 is implemented: the panel uses the same tab Shields path as the main
page. On this unofficial Component build, Shields also needed public
filter-list fallback because the official catalog component cannot update
without `BRAVE_SERVICES_KEY`. After that load, the 2026-12-26 ads.html
check blocked the same ad script and fetch on the main tab and the panel.

D4 is implemented: `BraveMultiContentsView` lays the panel and its resize
area over the main contents. The 2026-12-26 live check kept the main tab
at full width while the overlay panel was open. The same overlay can be
resized by dragging its inner edge; that drag changes only the panel width.
On 2026-12-27 that inner edge was tightened so the panel page sits flush
against the main content, with a 2px dark-blue border and the same drag
resize.

D5 is implemented: the panel remains a marked pinned tab in
`TabStripModel` so keep-alive, Shields, and session rules still apply, but
the main strip, tab search, and tab-switching commands skip that tab. The
2026-12-27 live check opened `https://example.com/` in the sidebar panel
and the main strip still showed only the user's Example Domain tab.

D6 is implemented: the sidebar item for the live web panel shows a small
speaker badge overlaying the top-right of its favicon while that page is
recently audible. The badge stays visible after the panel UI is hidden, and
switches to a muted speaker while the panel is muted. The 2026-12-27
`pnpm start` check showed that badge on top of the YouTube sidebar icon
while the panel video was playing.

## Not decided yet

| ID | Topic | Notes |
| --- | --- | --- |
| N1 | Default website-panel URL | Plan says "one item with a configurable URL". Default URL is unset. |
| N2 | Default container for a new panel | Phase 6. Current `OpenWebPanel()` uses profile default storage. |
| N3 | Whether AI Chat stays compiled in | Toolbar currently has AI Chat. GN flag exists. |
| N4 | P3A disable mechanism | No compile-out GN arg verified. Pref/policy exist. |
| N5 | Compact toolbar exact control set | Layout/visibility change only; exact hidden buttons unset. |

## How to record a new decision

Add a row with date, ID, decision, and source (user message or code fact).
Move confirmed items out of the open list. Update `TASKS.md` if a blocked
phase can start.
