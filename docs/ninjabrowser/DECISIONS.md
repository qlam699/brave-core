# Decisions

Last updated: 2026-12-27. User confirmed D1 and D2 during Phase 0. D3 and
D4 were requested on 2026-12-26. The flush dark-blue panel edge was
requested on 2026-12-27. D5, D6, D7, and D8 were requested on 2026-12-27.
D7 was corrected the same day so the sidebar item keeps its own container.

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
| D4 | Open the web panel as a floating overlay on top of the main content. Do not resize the main browser contents or change the main content's border/rounded corners when opening or closing the web panel. | User request, 2026-12-26; border rule, 2026-12-27 |
| D5 | Keep the web panel separate from the main tab strip. Opening a panel site must not show or pin that page as a main tab. | User request, 2026-12-27 |
| D6 | Show a small audio badge on the sidebar web-panel icon while that panel page is playing sound. | User request, 2026-12-27 |
| D7 | Adding a site to the sidebar stores that tab's container on the item. Later opens of that item reuse the stored container and stay independent of the currently selected main tab. Opening the panel does not ask the user to pick a container. | User correction, 2026-12-27 |
| D8 | Show the corresponding container icon on sidebar web-panel icons, matching that item's stored container, so the user can see which container that web belongs to. Switching the main tab does not change those badges. | User request, 2026-12-27; isolation correction the same day |
| D9 | HTML5 fullscreen triggered by a site/player inside a sidebar web panel must stay contained inside that web panel ("fullscreen within tab") instead of putting the browser window into OS fullscreen. Main-tab fullscreen keeps normal OS fullscreen behavior. | User request, 2026-12-27 |
| D10 | Do not show the floating bottom-right mini toolbar on sidebar web panels. Focusing the open sidebar web panel lets the main browser toolbar handle Back/Forward/Reload/Omnibox, and the sidebar icon / right-click menu handles hide/close/open-in-tab, leaving panel content unobstructed with a plain 2px border. | User request, 2026-12-27 |
| D11 | Hidden sidebar web panels must NOT hold `WebContents::KeepPageVisible()`; let them transition naturally to `Visibility::HIDDEN` so timers throttle, 60fps RAF stops, and GPU compositor tiles free while DOM, session, and audio keep running. | User request (mục 1), 2026-12-27 |
| D12 | Per-item Auto-freeze for hidden sidebar web panels: default 20 minutes of inactivity, configurable per sidebar item via right-click `Auto-freeze` submenu (`Off`, `5`, `10`, `20 (default)`, `30`, `60` minutes), persisted in `brave.sidebar.sidebar_items`, and never freezing audible panels (music/video). | User request (mục 2), 2026-12-27 |
| D13 | Enable Chromium 160 `InfiniteTabsFreezing` (`kInfiniteTabsFreezing`, `kInfiniteTabsFreezingOnMemoryPressure`, `kDisablePeriodicUnfreezeOnCriticalMemoryPressure`) by default for background main tabs. | User request (mục 4), 2026-12-27 |
| D14 | Disable unused Brave features via `args.gn` (without deleting directories): Wallet, Rewards, VPN (`v1`/`v2`), News, Talk, Tor, Stats updater. Keep AI Chat (Leo) and Sync compiled in. Do not set `is_brave_origin_branded=true`. | User request (mục 7), 2026-12-27 |
| D15 | Show frozen visual state on sidebar web-panel icons (dimmed `0.55f` favicon opacity + muted slate-gray trailing pill) and provide right-click `Freeze panel now` / `Freeze all inactive panels` quick actions. | User request (mục 8), 2026-12-27 |
| D16 | Clicking the browser's main content area outside an open sidebar web panel automatically closes (hides) the web panel while keeping its `WebContents` alive. Clicking the desktop, another app window, the browser toolbar/omnibox, inside the panel, or its resize border keeps the panel open. | User request, 2026-12-27 |
| D17 | Automatically group tabs of the same site: one group per registrable domain (eTLD+1, e.g. `mail.google.com` and `docs.google.com` → `google.com`), across all containers, for every web tab (container or not). Group only when at least 2 tabs share the domain. On by default, with a Settings → Appearance → Tabs toggle (`brave.tabs.auto_group_by_domain`). Never move tabs in groups the user made, and leave a tab alone after the user moves it in or out of a group until it navigates to another site. | User request + AskQuestion answers, 2026-12-28 |
| D18 | The user can enlarge the icons of collapsed vertical tabs so they are easier to click. Three sizes. Applies only to the collapsed strip; hovering to expand it keeps the chosen size so rows do not move under the pointer. | User request, 2026-12-28; sizes and hover behavior chosen by the agent |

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

D7 is implemented: `AddItemWithCurrentTab()` stores
`GetContainerIdForWebContents()` on the new `SidebarItem`. `OpenWebPanel()`
creates the panel `WebContents` from that stored `container_id` through
`GetStoragePartitionConfigForContainerSpecifier()`. The same URL can be
added once per container. Switching the main tab does not recreate the
panel. Same-item hide/reopen still reuses the live page while that live
page's container still matches the item. Items added before this change
have no `container_id`, open in default profile storage, and should be
re-added from the desired container. The 2026-12-27 `pnpm start` check
kept a Personal panel at `account=A` after the main tab moved to Social,
opened the Social item as `account=B`, and left that Social panel at
`account=B` after switching the main tab back to Personal.

D8 is implemented: web-panel sidebar items overlay that item's stored
container icon on the bottom-left of the favicon. The icon is the same
`ContainerModel` image used by tabs. Built-in sidebar items and items
with no stored container are unmarked. The 2026-12-27 `pnpm start` check
kept the blue Personal badge on the Personal cookie item and the purple
Social badge on the Social cookie item while the main tab changed.

D9 is implemented: `FullscreenController::MaybeToggleFullscreenWithinTab()`
(via `rewrite/chrome/browser/ui/exclusive_access/fullscreen_controller.cc.yaml`
and `chromium_src/chrome/browser/ui/exclusive_access/fullscreen_controller.cc`)
treats `WebPanelMarker` tabs as fullscreen-within-tab (`FullscreenWithinTabHelper`),
so `Element.requestFullscreen()` expands the player to 100% of the sidebar
web panel without entering OS fullscreen or showing the OS fullscreen exit
bubble. Exiting via the player button or `Esc` restores normal layout. The
2026-12-27 `pnpm start` live check confirmed panel fullscreen stayed at
`476x1130` inside the panel, exited cleanly via both button and `Esc`,
stayed fullscreen while focusing the main tab, and left main-tab fullscreen
entering OS fullscreen (`2048x1280`).

D10 is implemented: `BraveContentsContainerView::UpdateBorderAndOverlay()`
and `BraveMultiContentsViewMiniToolbar::UpdateState()` always keep the
floating bottom-right mini toolbar hidden for `for_web_panel_` /
`Style::kWebPanel` (split view and standalone focus mode are unchanged).
`BraveContentsContainerOutline` paints a plain 2px `#0B57D0` rectangular
frame around the panel with no bottom-right notch. The 2026-12-27
`pnpm start` live check confirmed the Google web panel had no mini toolbar
when inactive or focused, while focusing the panel routed the main toolbar
and omnibox (`google.com`) directly to the panel.

## D19: link preview (Peek)

User request + AskUserQuestion answers, 2026-12-29. Built on Brave's existing
Peek (`brave/browser/ui/peek/`), now enabled by default:

- Opens by holding the left button on a link for 1 second (changed the same
  day from Alt+click, on user request). Alt+click and Shift+click keep their
  default behavior.
- Dragging a link also shows a drop zone in the middle of the page; dropping
  on it opens Peek (user request, 2026-12-29).
- Centered card with a dimmed backdrop. Closes with Escape or the close
  button; clicking the backdrop does nothing.
- "Open as tab" and "Open in split view" move the loaded page without reload.
- One Peek per tab, kept while another tab is active.

## D20: layout system

User request + AskUserQuestion answers, 2026-12-29. L1 (framework), L2
(tabs layout) and L3 (canvas) are built; tasks and status are in `TASKS.md`.

User decisions:

- Layouts are remembered per window. No Spaces; use tab groups.
- A stack is a Brave tab group. Auto-groups (D17) are ordinary stacks.
- Canvas cards are snapshots; opening one shows the live page.
- The Sidebar layout is dropped, so there are two layouts: Tabs and Canvas.
- Windows first.
- Shortcuts: Alt+Shift+1 (Tabs), Alt+Shift+2 (Canvas).
- Order: framework, then Tabs, then Canvas.
- Canvas snapshots are kept across restarts (page images stored in the
  profile).

Agent choices, open to change: Tabs as the default,
tab position is profile-wide, morph animation comes last, no nested stacks.

L3 agent choices, open to change:

- An expanded stack lays its members out in a grid that moves as one.
- A card image is deleted when the user closes the tab, not when the window
  closes, so a reopened closed tab shows a placeholder until visited.
- Card images are JPEG, capped at 100 MB (oldest dropped). "Clear browsing
  data" (history or cache) deletes the files, not the copies in memory.
- Esc on an open card stops a loading page first.

## D21: Canvas v2

User request + AskUserQuestion answers, 2026-12-30. Tasks in `TASKS.md`.

- Layout, positions and stacks stay per window; no Spaces.
- The canvas is rebuilt as WebUI (React), replacing the Views surface.
- Cards are always snapshots. One click selects only; double-click opens a
  full-height live preview like Peek (replaces the earlier "click makes the
  card live").
- In Canvas the floating UI replaces the toolbar and sidebar.
- Right pill: layout switch, sidebar items, new tab, settings, browser menu.
- The bottom bar finds open tabs or takes a URL; no AI "ask".

## Not decided yet

| ID | Topic | Notes |
| --- | --- | --- |
| N1 | Default website-panel URL | Plan says "one item with a configurable URL". Default URL is unset. |
| N4 | P3A disable mechanism | No compile-out GN arg verified. Pref/policy exist. |
| N5 | Compact toolbar exact control set | Layout/visibility change only; exact hidden buttons unset. |
## How to record a new decision

Add a row with date, ID, decision, and source (user message or code fact).
Move confirmed items out of the open list. Update `TASKS.md` if a blocked
phase can start.

## D22 — Canvas has no address bar; the card header is the toolbar (2026-12-30)

Asked and confirmed by the user. Changes the Canvas part of D21.

- Canvas hides the toolbar. Tabs mode does not change.
  `BraveBrowserView::UpdateTopContainerForCanvas()` must show the top container
  on leaving Canvas: the Tabs layout sets its bounds, not its visibility.
- The header of an open card holds the window's own toolbar (not a copy), so
  suggestions, the security icon, permissions, Shields and navigation behave as
  usual. Beside it: copy link, full window / back to preview, close.
- "Full window" stays in Canvas, with the same header.
- Window buttons float over the canvas; its top 16px move the window.
- Ctrl+T opens the new tab in the preview; Ctrl+L opens the preview.
- Ctrl+click on a link in an open card opens a background tab; the card stays
  on its page. The user asked for the card to follow the new tab, then had it
  rolled back (2026-12-30).
- With no card open there is no app menu button; the sidebar stays until C2.

## D23 — Canvas shows a small live preview of a background tab (2026-12-30)

Asked and confirmed by the user.

- Canvas only, with a card open. Tabs layout does not change.
- Ctrl+click or middle click on a link opens a background tab as before, and a
  small live preview of it appears in the bottom right corner. Not for "open in
  new tab" from the context menu.
- The page is laid out 1200px wide and shown scaled down (temporary zoom, the
  site's saved zoom is not touched). It is the tab itself, not a second load.
- A click switches the card to that tab. x only hides the preview.
- It hides after 5 s, shown by a shrinking bar. Pointing at it stops the count,
  which starts over when the pointer leaves.
- Several links in a row: 500 ms debounce, only the latest is shown.
- Closing the card, leaving Canvas or switching tabs hides it.
- Its page also becomes the image of that tab's card: taken when loading ends,
  and again when the preview goes. A link skipped by the debounce has no image
  until its tab is viewed.

## D24 — Bundle uBlock scriptlets for builds without a services key (2026-12-31)

The user asked for a permanent fix for ads showing.

- Without `brave_services_key` the component updater gets 403, so there is no
  adblock resources component. Brave's public `resources.json` fallback has only
  Brave's own resources.
- `components/third_party/adblock/ubo_resources/ubo_resources.json` (uBlock
  Origin redirects and scriptlets, GPL-3.0-or-later, pinned tag) is in
  `brave_components_static.pak`. `AdBlockDefaultResourceProvider` puts it
  before the fallback file. Builds with a key, or with the component, do not use
  it.
- Update it with `node script/ninja_generate_ubo_resources.mjs <uBlock tag>`
  and rebuild. It does not update by itself; newer filter rules can need it.
- Distributing the browser means meeting GPL-3.0 for this file.

## D25 — Canvas web panel has a compact header (2026-12-31)

Asked and confirmed by the user (address can be typed). Tabs does not change.

- Reload button, security icon and address field over the sidebar web panel
  (`WebPanelHeaderView`). Enter opens the address or searches, in the panel. No
  suggestion list. Escape restores the page address.
- The panel starts 8px below the floating window buttons (the user asked for a
  gap), read at each layout, so the
  header is clickable and not covered.
- Hidden while the page is fullscreen within the panel.

## D26 — Canvas right-click menus (2026-12-31)

The user asked for menus on tabs and stacks and chose the extras.

- Tab (all selected tabs): open preview, duplicate, new tab in container, add
  to group, remove from group, close, close others (pinned tabs stay).
- Stack: expand/collapse, new tab in group, new tab in container, rename, color,
  ungroup, close group.
- A new container tab joins the group of the tab or stack clicked. "Open in
  another container" was removed: the user saw it as the same thing.
- Bare canvas: new tab, new tab in container, tidy up cards.
- Native menu (`BraveCanvasContextMenu`). Expand, rename and tidy are done by the
  page. Stacks show their group color.
