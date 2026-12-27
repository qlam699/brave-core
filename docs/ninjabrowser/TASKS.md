# Tasks

Last updated: 2026-12-27.

Sidebar web-panel items now show a small audio badge overlaying the
top-right of the favicon while the live panel page is playing sound,
including after the panel UI is hidden. Live check on 2026-12-27 with
`pnpm start`: a YouTube panel video showed the speaker badge on top of the
YouTube sidebar icon.

Status key: `todo` / `doing` / `done` / `blocked`.

MVP is **not implemented**. Phase 0, Phase 1, the website-panel open path,
web-panel keep-alive / extension support, panel Shields parity, overlay
layout, overlay resize, and hiding the panel tab from the main strip are
done. Sidebar website items open in the Brave web panel as a floating
overlay. The inner edge of that overlay sits flush against the main page,
shows a 2px dark-blue border, and can be dragged to make the panel wider
or narrower. Closing that panel hides the UI and keeps the page, media,
and extension scripts alive. The panel uses the same Shields/adblock path
as the main tab. Opening the panel does not show or pin a tab on the main
strip.

## Current next action

Website items open as a resizable overlay web panel with a flush dark-blue
inner edge, survive close/reopen, block ads the same way as the main tab,
stay off the main tab strip, and show a sidebar audio badge while the panel
page is playing sound. Phase 2 vertical tabs is still todo. Start the next
unfinished phase when asked.

## Phase 0 — inspect and remember

| ID | Task | Status |
| --- | --- | --- |
| 0.1 | Inspect checkout, versions, build, dirty files | done — refreshed 2026-12-26 after GitHub remote and docs move |
| 0.2 | Trace window, sidebar, tabs, web panel, containers | done — source paths re-checked; behavior unchanged |
| 0.3 | Write agent memory docs | done — notes live in `src/brave/docs/ninjabrowser/`; original Brave `docs/` restored |
| 0.4 | Confirm MVP plan with user | done — D1 and D2 confirmed 2026-12-26 |

## Phase 1 — sidebar

Reuse `SidebarContainerView` / `SidebarController`. Do not write a new sidebar.

| ID | Task | Status |
| --- | --- | --- |
| 1.1 | Confirm collapse and left/right alignment still work on this build | done — relaunched `src/out/Component/brave.exe` on 2026-12-26. Default LTR sidebar is on the right. `side_panel.is_right_aligned=false` moved the rail to the left. `kShowNever` and unhovered `kShowOnMouseOver` hid the rail; left-edge hover showed it again. |
| 1.2 | Keep show options `kShowAlways` / `kShowOnMouseOver` / `kShowNever` | done — `ShowSidebarOption` still uses 0 / 1 / 3. Settings context menu still offers Always / Mouse over / Never. All three options were exercised on this build. |
| 1.3 | No second sidebar implementation | done — `BraveBrowserView` still creates one `SidebarContainerView`. No ninjabrowser sidebar was added. |

## Phase 2 — vertical tabs

| ID | Task | Status |
| --- | --- | --- |
| 2.1 | Use Brave vertical tabs via `kBraveVerticalTabsEnabled` | todo |
| 2.2 | Keep `TabStripModel` as the only tab state | todo |
| 2.3 | Do not also drive upstream `kVerticalTabsEnabled` as a second backend | todo |

## Phase 3 — one website panel

Depends on D1.

| ID | Task | Status |
| --- | --- | --- |
| 3.1 | Enable `kSidebarWebPanel` for ninjabrowser | done — `kSidebarWebPanel` is `FEATURE_ENABLED_BY_DEFAULT`. Existing custom tab items are migrated once to panel items. |
| 3.2 | Add one configurable web-panel item | done — adding the current tab now stores a web-panel item with that URL. N1 default URL is still unset; no site is seeded automatically. |
| 3.3 | Load it through `SidebarWebPanelController` | done — rebuilt `brave.exe` opened `https://example.com/` in the panel. Main tab stayed `about:blank`. |
| 3.4 | Keep `WebPanelMarker` attached before tab insertion | done — existing `OpenWebPanel()` still attaches `WebPanelMarker` before `Navigate()`. |
| 3.5 | Block ads in the web panel the same way as the main tab | done — panel `WebContents` already uses the tab Shields path. This unofficial Component build could not load the official filter-list catalog (`BRAVE_SERVICES_KEY` empty, component updater HTTP 403), so both surfaces had empty engines. Fallback now seeds public lists, downloads `resources.json`, and opens catalog gates if the catalog stays empty. Live check on 2026-12-26: additional engine 129,017 network filters; `ads.html` showed `script=blocked fetch=blocked` on both the main tab and the web panel. |
| 3.6 | Open the web panel as a floating overlay over the main content | done — `BraveMultiContentsView` keeps the main contents at full host width and lays the panel plus resize area on top. Live check on 2026-12-26: main tab `innerWidth=1224` with the overlay open, panel `innerWidth=396`; after close the main tab was `innerWidth=1230`. |
| 3.7 | Keep the web panel off the main tab strip | done — the panel still lives in `TabStripModel` as a hidden pinned tab, but `BraveTabContainer` hides and collapses that tab. Live check on 2026-12-27: opening `https://example.com/` in the sidebar panel left one visible main tab, with no pinned panel tab on the strip. Tab search listed only that main tab. |
| 3.8 | Show an audio badge on the sidebar web-panel icon while the panel page is audible | done — badge overlays the top-right of the item favicon while the live panel page is recently audible, including after hide. Mute switches the badge to the muted speaker. Live check on 2026-12-27 with `pnpm start`: a YouTube panel video showed the speaker badge on top of the YouTube sidebar icon. |

## Phase 4 — panel controls

| ID | Task | Status |
| --- | --- | --- |
| 4.1 | Add back, forward, reload on the panel mini toolbar | todo |
| 4.2 | Add open-in-tab on the panel mini toolbar | todo |
| 4.3 | Drive navigation through the panel `WebContents` `NavigationController` | todo |

## Phase 5 — resize, focus, lifecycle

Depends on D2.

| ID | Task | Status |
| --- | --- | --- |
| 5.1 | Keep using `WebPanelResizeArea` | done — the overlay handle lives inside the panel container, paints to a layer above the outline, and keeps an 8px hit target. The page sits flush against the main contents, with a 2px dark-blue inner border. Live check on 2026-12-27: dragging that edge changed panel `innerWidth` to 476 then 400 while the main tab stayed `innerWidth=1224`. |
| 5.2 | Preserve keyboard focus/navigation with existing helpers | todo |
| 5.3 | Collapse/hide must not recreate the page | done — UI close/toggle hides the panel and reuses the same `WebContents`. Live check on 2026-12-26: panel session stayed `7` across close/reopen, and panel audio kept running while hidden. |
| 5.4 | Full close still needs explicit cleanup of the panel tab/`WebContents` | done — UI close hides. `DestroyWebPanel()` / URL replace / item no longer web-panel / pinned-tab close / shutdown still remove the tab and `WebContents`. |

## Phase 6 — containers

| ID | Task | Status |
| --- | --- | --- |
| 6.1 | Let the user choose a container when opening a new panel | todo |
| 6.2 | Create panel `WebContents` with the matching storage partition | todo |
| 6.3 | Reuse `containers::GetStoragePartitionConfigToInherit()` / container APIs | todo |

## Phase 7 — optional Brave features

Do this after the UI MVP builds and works.

| ID | Task | Status |
| --- | --- | --- |
| 7.1 | Add verified GN args to disable wallet/rewards/VPN/news/talk/tor/stats | todo |
| 7.2 | Leave AI Chat on or off only after checking ninjabrowser toolbar needs | todo |
| 7.3 | Disable P3A only after verifying a supported mechanism | todo |
| 7.4 | Do not use `is_brave_origin_branded` | todo |

## Later, after MVP

- Multiple panel entries
- Per-profile persistence of ninjabrowser panel settings
- Extra customization
- Compact toolbar visibility/layout pass

## Likely files for phases 1–5

- `brave/components/sidebar/common/features.cc`
- `brave/browser/ui/sidebar/sidebar_web_panel_controller.*`
- `brave/browser/ui/views/frame/split_view/brave_multi_contents_view_mini_toolbar.*`
- `brave/browser/ui/views/sidebar/*` only if a default entry is required
- tests: `web_panel_browsertest.cc`, `sidebar_browsertest.cc`

## Verification checklist after each implementation phase

1. `git status` in `src/brave` and do not clobber `repositories.ts`.
2. Format changed files.
3. Build the affected target if the environment can.
4. Run the narrowest relevant tests.
5. Update this file and any stale architecture notes.
6. Report exact launch commands. Do not claim unrun builds/tests.
