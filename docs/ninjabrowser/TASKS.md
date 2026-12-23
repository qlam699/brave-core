# Tasks

Last updated: 2026-12-26.

Status key: `todo` / `doing` / `done` / `blocked`.

MVP is **not implemented**. Inspection and planning are done. Product code
has not been changed for ninjabrowser.

## Current next action

Phase 0 is complete. D1 and D2 are confirmed. Start Phase 1 when asked.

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
| 1.1 | Confirm collapse and left/right alignment still work on this build | todo |
| 1.2 | Keep show options `kShowAlways` / `kShowOnMouseOver` / `kShowNever` | todo |
| 1.3 | No second sidebar implementation | todo |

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
| 3.1 | Enable `kSidebarWebPanel` for ninjabrowser | todo — D1 confirmed |
| 3.2 | Add one configurable web-panel item | todo |
| 3.3 | Load it through `SidebarWebPanelController` | todo |
| 3.4 | Keep `WebPanelMarker` attached before tab insertion | todo |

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
| 5.1 | Keep using `WebPanelResizeArea` | todo |
| 5.2 | Preserve keyboard focus/navigation with existing helpers | todo |
| 5.3 | Collapse/hide must not recreate the page | todo — D2 confirmed |
| 5.4 | Full close still needs explicit cleanup of the panel tab/`WebContents` | todo |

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
