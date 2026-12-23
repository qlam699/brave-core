# Decisions

Last updated: 2026-12-26. User confirmed D1 and D2 during Phase 0.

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

D1 changes current Brave default behavior in this checkout
(`FEATURE_DISABLED_BY_DEFAULT`). D2 changes current
`SidebarWebPanelController` close/reopen lifecycle.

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
