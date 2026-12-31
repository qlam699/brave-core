# Tasks

Last updated: 2026-12-31.

Crash on launch: restoring a container `chrome://newtab/` tab skipped the
container SiteInstance because the URL is WebUI, so the NTP committed in the
default partition and session save CHECKed `containers` vs empty. Restore now
pins the container partition with a blank SiteInstance (`browser_tabrestore.cc`).
`pnpm run build --ninja j:8` succeeded. Live check with the Development profile:
the previous session restored, a Social container New Tab stayed in Social, and
`chrome_debug.log` had no CHECK. `brave_browser_tests.exe` is still absent, so
`HotRestoreClosedContainerNewTab` was not run.

Canvas right-click menus (D26): changed files compile; full build and live check
not done.

Canvas web panel header (D25): the user did not see it; it lacked a layer and
was painted under the canvas. Fixed, not yet checked live.

Fix: the address bar stayed hidden in Tabs after switching from Canvas with no
card open (`UpdateTopContainerForCanvas` now shows the top container again).
The user confirmed it works (2026-12-31).

Ads in builds without `brave_services_key` (fixed 2026-12-31, D24): the fallback
`resources.json` had no uBlock scriptlets, so no `+js(...)` rule ran. uBlock's
are now bundled. Full build passed; on a new profile YouTube's ad fields were
pruned. Not checked: a video with a real ad, unit tests, browser tests.

Link preview (D19): holding the left button on a link for 1 second, or
dragging it onto the zone in the middle of the page, opens it in Brave's Peek
card, now on by default, with "Open as tab" and "Open in split view" buttons.
Full build and real-mouse checks passed on 2026-12-29 (hold, drag to the zone
and off it, cross-origin iframe, short click, close, both buttons). Escape, dark
theme, unit tests and browser tests have not been run.

Real Windows input differs from DevTools clicks (a mouse move arrives while the
button is down). Verify mouse features with real input.

Build with `pnpm run build --ninja j:8` if clang reports "out of memory".

Collapsed vertical tabs now have a configurable icon size (D18, task 2.4):
Settings → Appearance → Tabs → "Icon size when vertical tabs are
collapsed", with Default (16px icon, 32px row), Large (20/40) and Extra
large (24/48).

Tabs of the same site (eTLD+1) are now grouped automatically across all
containers once two or more are open (D17, task 6.4). The toggle is
Settings → Appearance → Tabs → "Automatically group tabs from the same
site", on by default. The same toggle is the last item of the tab group
right-click menu ("Auto-group tabs by site: On/Off").

Sidebar website items now keep the container captured when they were
added. Live check on 2026-12-27 with `pnpm start` and
`http://127.0.0.1:8767/?account=A` / `?account=B`: a Personal item stayed
`account=A` after the main tab switched to Social, a Social item opened
as `account=B`, and switching the main tab back to Personal left the
Social panel at `account=B`. Each sidebar icon kept its own container
badge.

Status key: `todo` / `doing` / `done` / `blocked`.

MVP is **not implemented**. Phase 0, Phase 1, the website-panel open path,
web-panel keep-alive / extension support, panel Shields parity, overlay
layout, overlay resize, hiding the panel tab from the main strip, the
sidebar audio badge, Phase 4 panel mini-toolbar controls (Back / Forward /
Reload-Stop / Open in tab), Phase 6 containers, and the sidebar container
badge are done. Sidebar website items open in the Brave web panel as a floating
overlay. The inner edge of that overlay sits flush against the main page,
shows a 2px dark-blue border, and can be dragged to make the panel wider
or narrower. Closing that panel hides the UI and keeps the page, media,
and extension scripts alive. The panel uses the same Shields/adblock path
as the main tab. Opening the panel does not show or pin a tab on the main
strip. Adding a site stores that tab's container on the sidebar item.
Later opens of that item reuse the stored container, independent of the
currently selected main tab. Each web-panel sidebar icon shows that
item's own container mark.

## Current next action

Canvas v2 (D21): C0, C1 and the C4 preview are done, start at C2 when asked.

Website items open as independent, persistent, resizable overlay web panels
(like MS Edge sidebar): each sidebar item keeps its own live `WebContents`
in its stored container, switching between sidebar items hides the previous
panel without unloading it, closing/hiding returns the omnibox to the main
tab while keeping all opened panels alive, and each sidebar icon shows a
subtle blue pill while its panel tab is live (plus independent audio and
container badges, and right-click Mute/Close for any live panel). Phase 2
vertical tabs is still todo.
Start the next unfinished phase when asked.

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
| 2.1 | Use Brave vertical tabs via `kBraveVerticalTabsEnabled` | done — covered by L2.1: Left and Right in View → Tab position set `kBraveVerticalTabsEnabled`. |
| 2.2 | Keep `TabStripModel` as the only tab state | done — no new tab state. |
| 2.3 | Do not also drive upstream `kVerticalTabsEnabled` as a second backend | done — upstream `kVerticalTabsEnabled` is not driven. |
| 2.4 | Configurable icon size for collapsed vertical tabs (D18) | done — built on 2026-12-28. Screenshots with temporary profiles: sizes 16 and 24 laid out correctly, the new-tab `+` stayed centered under the icons, and choosing "Extra large" in Settings resized the open window at once. Not checked: hover-expanded strip, pinned tabs, the audio icon (it is not enlarged), RTL. Fixed on 2026-12-28: titles drifted right on every hover relayout in the floating strip; built, hover-expanded view not yet visually confirmed. No tests added; `brave_browser_tests.exe` is still absent. |

## Phase 3 — one website panel

Depends on D1.

| ID | Task | Status |
| --- | --- | --- |
| 3.1 | Enable `kSidebarWebPanel` for ninjabrowser | done — `kSidebarWebPanel` is `FEATURE_ENABLED_BY_DEFAULT`. Existing custom tab items are migrated once to panel items. |
| 3.2 | Add one configurable web-panel item | done — adding the current tab now stores a web-panel item with that URL and the tab's container. N1 default URL is still unset; no site is seeded automatically. |
| 3.3 | Load it through `SidebarWebPanelController` | done — rebuilt `brave.exe` opened `https://example.com/` in the panel. Main tab stayed `about:blank`. |
| 3.4 | Keep `WebPanelMarker` attached before tab insertion | done — existing `OpenWebPanel()` still attaches `WebPanelMarker` before `Navigate()`. |
| 3.5 | Block ads in the web panel the same way as the main tab | done — panel `WebContents` already uses the tab Shields path. This unofficial Component build could not load the official filter-list catalog (`BRAVE_SERVICES_KEY` empty, component updater HTTP 403), so both surfaces had empty engines. Fallback now seeds public lists, downloads `resources.json`, and opens catalog gates if the catalog stays empty. Live check on 2026-12-26: additional engine 129,017 network filters; `ads.html` showed `script=blocked fetch=blocked` on both the main tab and the web panel. |
| 3.6 | Open the web panel as a floating overlay over the main content | done — `BraveMultiContentsView` keeps the main contents at full host width and lays the panel plus resize area on top. Opening/closing the web panel no longer forces rounded corners or extra border/margin on the main contents (`ShouldUseBraveWebViewRoundedCornersForContents()` and `IsContentsAloneInBrowserFullscreen()` ignore `IsWebPanelVisible()`). Live check on 2026-12-27 with `pnpm start`: main web corners and border stayed square and flush before, during, and after activating the web panel. |
| 3.7 | Keep the web panel off the main tab strip | done — the panel still lives in `TabStripModel` as a hidden pinned tab, and `TabStripLayoutHelper::CalculateBoundsExcludingHiddenWebPanels()` excludes hidden `WebPanelMarker` tabs from ideal/preferred/minimum tab-strip width calculations so the New Tab (`+`) button never shifts right when panels open. Live check on 2026-12-27 with `pnpm start`: opening 3 simultaneous sidebar web panels (Google, Personal, Social) and adding a second main tab left `+` flush against the last main tab with zero extra blank space; tab search listed only main tabs. |
| 3.8 | Show an audio badge on the sidebar web-panel icon while the panel page is audible | done — badge overlays the top-right of the item favicon while the live panel page is recently audible, including after hide. Mute switches the badge to the muted speaker. Live check on 2026-12-27 with `pnpm start`: a YouTube panel video showed the speaker badge on top of the YouTube sidebar icon. |
| 3.9 | Show each web-panel item's stored container icon on its sidebar icon | done — web-panel items overlay the same `ContainerModel` icon used by tabs, at the bottom-left of the favicon. The badge uses the item's stored `container_id` and stays put when the main tab changes container. Items with no stored container stay unmarked. Live check on 2026-12-27 with `pnpm start`: the Personal cookie item kept the blue Personal badge while the Social item kept the purple Social badge, including after switching the main tab. |
| 3.10 | Keep HTML5 fullscreen from sidebar web-panel players contained within the panel | done — `FullscreenController::MaybeToggleFullscreenWithinTab()` routes `WebPanelMarker` tabs through Chromium's `FullscreenWithinTabHelper` (`rewrite/chrome/browser/ui/exclusive_access/fullscreen_controller.cc.yaml` + `chromium_src/chrome/browser/ui/exclusive_access/fullscreen_controller.cc`) so player fullscreen fills only the web panel viewport instead of entering OS fullscreen. `BraveMultiContentsViewMiniToolbar::DidToggleFullscreenModeForTab()` hides the mini toolbar during panel fullscreen (and `BraveContentsContainerOutline::OnViewVisibilityChanged()` repaints without the bottom-right notch) so bottom-right player controls stay unobstructed, restoring both on exit. Added `WebPanelFullscreenStaysWithinPanel` to `web_panel_browsertest.cc` (`brave_browser_tests.exe` absent in `src/out/Component/`, so not run). Live check on 2026-12-27 with `pnpm start`: panel fullscreen filled only the panel (`476x1130`), hid the mini toolbar cleanly, exited via both bottom-right player button and `Esc`, stayed fullscreen when focusing the main tab, and left main-tab fullscreen entering OS fullscreen (`2048x1280`). |

## Phase 4 — panel controls

| ID | Task | Status |
| --- | --- | --- |
| 4.1 | Hide the floating bottom-right mini toolbar on sidebar web panels (D10) | done — user decided on 2026-12-27 to remove the bottom-right mini toolbar from sidebar web panels entirely (`BraveContentsContainerView::UpdateBorderAndOverlay()` + `BraveMultiContentsViewMiniToolbar::UpdateState()` keep `Style::kWebPanel` hidden; split view is unchanged) because focusing the panel already routes the main browser toolbar (Back, Forward, Reload, Omnibox) to the panel, and the sidebar icon / context menu handles hide/close/open-in-tab. Live check on 2026-12-27 with `pnpm start`: Google web panel rendered with a clean 2px `#0B57D0` border and zero mini toolbar both when inactive and when focused, while focusing it switched the main toolbar/omnibox to `google.com`. Added `WebPanelMiniToolbarHidden` in `web_panel_browsertest.cc` (`brave_browser_tests.exe` absent in `src/out/Component/`, so not run). |

## Phase 5 — resize, focus, lifecycle

Depends on D2.

| ID | Task | Status |
| --- | --- | --- |
| 5.1 | Keep using `WebPanelResizeArea` | done — the overlay handle lives inside the panel container, paints to a layer above the outline, and keeps an 8px hit target. The page sits flush against the main contents, and the entire web panel perimeter plus its bottom mini address bar share a unified 2px `#0B57D0` blue focus border (`BraveContentsContainerOutline::Style::kWebPanel`). The web-panel close button (`×`) has its circular `views::FocusRing` removed and uses `FocusBehavior::ACCESSIBLE_ONLY`. All normal-window focus borders (`kColorBraveSplitViewActiveWebViewBorder`, `kColorLocationBarFocusRing`, `ui::kColorFocusableBorderFocused`, `ui::kColorSysStateFocusRing`) now use `#0B57D0` (2px). Live check on 2026-12-27 with `pnpm start`: dragging the inner edge changed panel `innerWidth` to 476 then 400 while the main tab stayed `innerWidth=1224`; zoom checks confirmed the 2px `#0B57D0` border wraps both the inactive (`127.0.0.1:8767 ×`) and active (`×`) mini toolbar cleanly without clipping, and closing via `×` then reopening leaves no focus ring on `×`. |
| 5.2 | Preserve keyboard focus/navigation with existing helpers | todo |
| 5.3 | Collapse/hide must not recreate the page | done — UI close/toggle hides the active panel and reuses the same `WebContents`. Switching between sidebar website items parks the previous panel alive (`Visibility::HIDDEN`, no `KeepPageVisible()`, per D11) and opens/reuses the target item's own `PanelEntry` (`std::vector<std::unique_ptr<PanelEntry>> panels_`), so multiple sidebar sites stay open simultaneously like tabs (MS Edge sidebar style) while throttling background CPU/GPU. Live check on 2026-12-27 with `pnpm start` and `chrome://discards`: hidden Google and YouTube panels reported `Visibility: hidden`, YouTube audio kept playing while hidden, and reopening Google preserved typed text (`test-freeze-keep`) without reload. |
| 5.4 | Full close still needs explicit cleanup of the panel tab/`WebContents` | done — UI `×` / toggle hides and returns `TabStripModel` focus to the main tab if the panel was active. Right-click **Close** (`kItemClosePanel`) / sidebar item removal / URL edit / switching item away from web-panel destroys only that item's panel tab (`DestroyWebPanelForItem()` / `DestroyOrphanedPanels()`). Shutdown (`CloseWebPanelForShutdown()`) detaches all live panel tabs synchronously. Live check on 2026-12-27 with `pnpm start`: right-click **Close** on the background Social panel closed only Social while Google and Personal stayed alive. |
| 5.5 | Per-item Auto-freeze (default 20 min, skip audible) + manual Freeze & frozen visual state (D11, D12, D15) | done — persisted `freeze_timeout_minutes` (default `20`, `0` = Off) on `SidebarItem` (`kSidebarItemFreezeTimeoutMinutesKey`). Hidden non-audible panels start `PanelEntry::freeze_timer` and freeze via `WebContents::SetPageFrozen(true)` (bypassing `FreezingPolicy`'s MRU/recently-visible vetoes); audible panels cancel/skip freezing and never show `Freeze panel now`. Right-click sidebar context menu exposes `Auto-freeze` submenu (`Off`, `5`, `10`, `20 (default)`, `30`, `60` min) plus `Freeze panel now` / `Freeze all inactive panels`. Frozen background icons dim to `0.55f` opacity with a muted slate-gray trailing pill (`#64748B` at 60% alpha) and unfreeze instantaneously on click (`SetPageFrozen(false)` / `WasShown()`) with zero reload. Live check on 2026-12-27 with `pnpm start` + `chrome://discards`: verified `After 20 minutes (default)`, `After 5 minutes` persisted across browser restart, `Freeze panel now` transitioned Google to real `Lifecycle State: frozen` + dimmed icon/slate pill, clicking woke it back to `passive` with `test-freeze-keep` intact, and `Freeze all inactive panels` froze Google while leaving audible hidden YouTube playing and unfrozen. Added `WebPanelAutoFreezeAndManualFreeze` in `web_panel_browsertest.cc` (`brave_browser_tests.exe` absent, not run). |
| 5.6 | Enable `InfiniteTabsFreezing` by default for background main tabs (D13) | done — enabled `kInfiniteTabsFreezing`, `kInfiniteTabsFreezingOnMemoryPressure`, and `kDisablePeriodicUnfreezeOnCriticalMemoryPressure` via `rewrite/components/performance_manager/features.cc.yaml` + `patches/components-performance_manager-features.cc.patch` and registered all three in `base/compile_overridden_features.inc`. Live check on 2026-12-27 in `chrome://discards`: `FreezingPolicy` actively enforced `most recently used` rules from `InfiniteTabsFreezing`. |
| 5.7 | Auto-close (hide) sidebar web panel when clicking main content outside the panel (D16) | done — `SidebarWebPanelController::OutsideClickEventObserver` (on Aura, a `kSystem`-priority `PreTargetHandler` on the browser `root_window` scoped to `content_window` so it runs before `wm::FocusController` detaches/reattaches `WebContents` on tab focus transitions; `views::EventMonitor::CreateWindowMonitor` on non-Aura) checks `BraveMultiContentsView::IsPointInMainContentsOutsideWebPanel()` on mouse/touch press and posts `CloseWebPanel(/*suppress_animations=*/false)` to keep the panel `WebContents` alive in background. Clicking inside the panel, dragging its 8px inner resize border, clicking browser toolbar/omnibox, or clicking the desktop/other apps keeps the panel open. Added `WebPanelMainContentsHitTestForClickOutsideClose` in `web_panel_browsertest.cc` (`brave_browser_tests.exe` absent, not run). Live check on 2026-12-27 with `pnpm start`: verified all 6 cases (1-click close when web panel is active AND when main tab is active, click inside panel stays open, drag resize border resizes and stays open, click omnibox stays open, click desktop stays open). |

## Phase 6 — containers

| ID | Task | Status |
| --- | --- | --- |
| 6.1 | Store the container when a site is added; later opens ignore the active main tab | done — user correction 2026-12-27. `AddItemWithCurrentTab()` writes `container_id` from the active tab. There is no extra container picker on the sidebar item. Switching the main tab does not change the open panel. |
| 6.2 | Create panel `WebContents` with the item's stored storage partition | done — `CreatePanelWebContents()` builds a `SiteInstance` for the stored container. Opening a different item, or reopening an item whose live page is in another partition, recreates the panel `WebContents`. Live check on 2026-12-27 with `pnpm start`: Personal panel stayed `account=A` after the main tab moved to Social; opening the Social item showed `account=B`; switching the main tab back to Personal left the panel at `account=B`. |
| 6.3 | Reuse container storage APIs; same URL may exist in more than one container | done — panel creation uses `GetStoragePartitionConfigForContainerSpecifier()`, `tab_util::GetSiteInstanceForNewTab()`, and `GetContainerIdForWebContents()`. Item identity is URL plus `container_id`. `WebPanelKeepsItemContainerIndependentOfMainTab` was added, but `brave_browser_tests.exe` was still absent after `pnpm run build`, so that test was not run. |

| 6.4 | Auto-group tabs of the same site across containers (D17) | done — `DomainTabGroupController` (per normal window, `TabStripModelObserver`) groups http(s) tabs by eTLD+1 once 2+ share it, titles the group with the domain, ungroups a site down to 1 tab, skips pinned/split/web-panel tabs and user-made groups, opts out tabs the user moves in/out of a group until they change site, and waits while a tab drag is active. Pref `brave.tabs.auto_group_by_domain` (default on) with a toggle in Settings → Appearance → Tabs. `autoninja ... brave` succeeded on 2026-12-28. Added `domain_tab_group_controller_browsertest.cc` (`brave_browser_tests.exe` absent, not run). Live check on 2026-12-28 with `pnpm start` was done by the user, who reported it working; the agent did not drive the UI. |
| 6.5 | Toggle auto-grouping from the tab group right-click menu | done — `rewrite/chrome/browser/ui/views/tabs/groups/tab_group_editor_bubble_view.cc.yaml` adds a last item to `TabGroupEditorBubbleView::RebuildMenuContents()` that shows "Auto-group tabs by site: On/Off", flips `brave.tabs.auto_group_by_domain` and closes the bubble; `rewrite/.../groups/BUILD.gn.yaml` adds the `brave_tab_prefs` and `brave_generated_resources_grit` deps. Applied with `plaster.py apply`; `autoninja ... brave` succeeded on 2026-12-28. Not yet checked live by the agent. |

## Phase 7 — optional Brave features

| ID | Task | Status |
| --- | --- | --- |
| 7.1 | Add verified GN args to disable wallet/rewards/VPN/news/talk/tor/stats | done — disabled `enable_brave_wallet`, `enable_brave_rewards`, `enable_brave_vpn_v1`, `enable_brave_vpn_v2`, `enable_brave_news`, `enable_brave_talk`, `enable_tor`, `enable_brave_stats_updater` in `src/out/Component/args.gn` (no directories deleted). Live check on 2026-12-27 with `pnpm start`: toolbar, sidebar, NTP, and Settings are free of Wallet, Rewards, VPN, News, Talk, and Tor. |
| 7.2 | Keep AI Chat (Leo) and Sync compiled in (D14) | done — `enable_ai_chat` and Brave Sync left enabled. Live check on 2026-12-27: Leo icon appears on toolbar/sidebar and Settings shows both `Leo` and `Sync` (`brave://settings/braveSync`). |
| 7.3 | Disable P3A only after verifying a supported mechanism | todo |
| 7.4 | Do not use `is_brave_origin_branded` | done — `is_brave_origin_branded` remains `false`. |

## Canvas v2 (D21) — C0, C1 and C4 done, C2 next

Replaces the look and surface of the L3 canvas. Tabs mode does not change.
L4 (morph) is now C5.

Keeps from L3: `window_layout_controller`, `layout_session`, `canvas_tab_data`,
`canvas_snapshot_store`, `canvas_model`. Replaced `views/layout/canvas_view.*`,
deleted in C1.

### Files

| New | Purpose |
| --- | --- |
| `browser/ui/webui/brave_canvas/` (UI, page handler) | Internal page and its bridge to the tab strip |
| `components/brave_canvas/common/` (mojom) | Page interface |
| `components/brave_canvas/resources/` (React, Leo/Nala) | Cards, pan/zoom with `translate3d`/`scale`, selection, stacks, carousel, pills, minimap |
| `browser/ui/views/layout/canvas_web_view.*` | Hosts the page and places the live card |

| Modified | Change |
| --- | --- |
| `split_view/brave_multi_contents_view.*` | Host the page; show the live card over it |
| `brave_browser_view.*`, tabbed layout impl, layout delegate override | Hide toolbar and sidebar in Canvas |
| WebUI config and resource registration, strings | New internal page |
| `ui/layout/canvas_model.*`, `window_layout_controller.*` | Grid align, commands used by the page handler |

### Phases

| ID | Task | Status |
| --- | --- | --- |
| C0 | Spike: show a tab's own page (no reload, no copy) in an inset full-height panel over an internal page. | done — the panel drew above the dimming, and the dimming above an internal page used as a temporary stand-in. |
| C1 | WebUI canvas with what L3 has (cards, pan/zoom, Space + drag, selection, move, expand stacks, restore), new look: soft gradient, shadows, title under the card, thin orange highlight. | done — `components/brave_canvas/`, `ui/webui/brave_canvas/`, `views/layout/canvas_web_view.*`; `canvas_view` deleted. Checked through DevTools input: drag, rubber band, group move, Ctrl+click, Ctrl+wheel, scroll, middle drag, expand stack, double-click, Enter, middle-click close, restart. Not checked: Space + drag, Escape, the × button, collapse, touch and touchpad, dark theme, private windows. Alt+Shift+1 from the focused canvas confirmed by the user. |
| C2 | Canvas replaces the toolbar and sidebar: right pill (layout switch, sidebar items, new tab, settings, browser menu), bottom bar (find open tabs or enter URL), zoom indicator and minimap, window buttons and drag area. | todo |
| C3 | With 2+ cards selected the bottom bar becomes Stack, Align grid, and group move with a slight tilt. Stack card badge `name · N cards`; opening it blurs the canvas and shows a 3D fanned carousel with title, URL, copy, open, unstack, close. | todo |
| C4 | Single click only selects a card: no tab load, no live page. Double-click or Enter opens a Peek-style preview: full-height live panel over a dimmed canvas, with close and open-full-window buttons; Esc closes it. | done on the current Views canvas (`views/layout/canvas_preview_frame.*`) — double-click, close, open full window, Esc and header title checked with posted input. Enter, split view and Esc with focus on the header not checked. |
| C5 | Morph between page and card for layout switch and card open/close (under 300 ms, instant with reduced motion). | todo |
| C6 | No address bar in Canvas; the card header is the toolbar (D22). | done on Windows. Checked: toolbar hidden, floating window buttons, preview header with suggestions and navigation to a typed address, full window, close, Ctrl+L and Ctrl+T (sent as commands), Tabs and back, drag area by hit test. Not checked: collapse from full window, copy link, permission prompts, downloads, extension popups, app menu, maximized and fullscreen, vertical tabs, infobars, dark theme, private windows, split view, sidebar on the left. |
| C7 | Ctrl+click on a link moves the open card to the new tab. | rolled back at the user's request (2026-12-30): Ctrl+click opens a background tab and the card stays. |
| C8 | Small live preview of a link opened in a background tab, Canvas only (D23). | done on Windows. Checked: preview, scaled page, click to switch, x, 5 s close, several links in a row, switching to the previewed tab, closing the card, changing to Tabs, nothing in Tabs, card images after closing the opener. Not checked: hover stopping the count (needs a real pointer), dark theme, private window, split view. |

### Risks to settle

- With the toolbar hidden, Canvas still has to show the origin and security
  state of a live or opened page, and place permission prompts, downloads and
  extension popups. Part of C2.
- The preview panel is a native page view: it draws above the canvas page's
  floating UI, so its buttons sit in its own header.
- A stack is a tab group, so Stack and Unstack reorder tabs in Tabs mode, and
  auto-grouping by site (D17) may affect manual stacks. Check in C3.

## Layout system (D20) — L3 done, L4 next

Two layouts per window, inspired by https://parkweb.co/ : **Tabs** and
**Canvas**. The Sidebar layout from the original request was dropped by the
user. Spaces are not built; tab groups serve as stacks.

Order: L0 → L1 → L2 → L3 → L4. Each phase ends with a working build.

### Scope rules for every phase

- `TabStripModel` stays the only tab state (R2). Card order follows tab order;
  moving a card never moves a tab.
- A stack is a tab group, one level deep. Groups made by auto-grouping (D17)
  are ordinary stacks.
- Layout belongs to the window. New windows take the last layout used.
- Only normal tabbed windows get layouts. Private windows can switch layouts
  but write nothing to disk.
- Web-panel tabs (`WebPanelMarker`) never appear as cards. The sidebar web
  panel and Peek work in both layouts.
- Switching layouts must not reload, reorder, regroup or close any tab.
- New UI lives under `brave/browser/ui/`, behind one `base::Feature`.

### L0 — spikes (done 2026-12-29)

| ID | Task | Status |
| --- | --- | --- |
| L0.1 | Card image source | done (source reading) — do not use `ThumbnailImage`. See findings. |
| L0.2 | Session restore of groups and extra data | done (source reading) — group ids change on restore. See findings. |
| L0.3 | Shortcuts | done (source reading) — Ctrl+Alt+digit cannot be used as a default. See findings. |
| L0.4 | Bottom tab strip prototype | done — built and screenshotted. See findings. |

Findings:

- **Card images (L0.1).** `ThumbnailImage` is hover-card sized (16:9 at the
  standard tab width, scaled by at least 1.5), too small for a zoomable card
  (estimate, not viewed). It captures continuously only while observed, and
  observing calls `LoadIfNecessary()`, which would load every restored tab.
  Instead take our own `CopyFromSurfaceSecure()` copy at card size when a tab
  is left (same moment as `TabStripModel`'s
  `CaptureThumbnailOnTabBackgrounded()`), and when the canvas opens for the
  active tab. A tab never shown keeps a placeholder or its cached image.
- **Groups (L0.2).** `session_restore.cc` gives every restored group a new
  `TabGroupId`. Do not key saved data by group id.
- **Extra data (L0.2).** Values written with `AddTabExtraData` /
  `AddWindowExtraData` are dropped when the session file is rebuilt unless
  they are written again there: extend `BuildCommandsForTabs()` in
  `chromium_src/chrome/browser/sessions/session_service_base.cc`. Reading back
  needs `MaybeRestoreBraveExtraData()` (restore), and closed tabs need
  `MaybePopulateBraveExtraData()`. Brave has no hook yet for window data,
  neither on restore nor for closed windows.
- **Shortcuts (L0.3).** `accelerator_table.cc` DCHECKs against Ctrl+Alt on
  Windows ("reserved by Windows"): it is AltGr on many keyboards. No
  Shift+digit shortcut exists in the Chromium or Brave tables, so
  Alt+Shift+1 / 2 look free. Not checked against user-remapped or system
  shortcuts.
- **Bottom strip (L0.4).** Works without new upstream patches. Prototype
  behind `--ninja-tabs-bottom` in `BraveBrowserViewTabbedLayoutImpl`: reserve
  the height in `DoPreLayoutComputations`, set upstream's strip type to
  `kNone` so the toolbar takes the caption-button row, then place the strip.
  The strip needs its own background (nothing paints the window bottom).
  Screenshot with two tabs: strip, page, sidebar rail and window buttons laid
  out correctly. **Not checked:** clicks, drag to reorder or tear off, menus,
  hover cards, window dragging by the toolbar, maximize, dark theme,
  inactive-window color, tab groups.

The first launch after a relink can take over two minutes to show a window on
this machine.

### L1 — layout framework and persistence

| ID | Task | Status |
| --- | --- | --- |
| L1.1 | Per-window layout controller with `Tabs` (default) and `Canvas`, leaving room for more. Canvas is an empty placeholder until L3. | done — `brave/browser/ui/layout/`, feature `kNinjaLayouts` (on by default). |
| L1.2 | Persist: window layout in session window extra data (needs new restore and rebuild hooks, see L0.2); last-used layout in a profile pref. | done — see checks below. The closed-window hook is not verified. |
| L1.3 | "View" submenu in the app (☰) menu, plus commands for Tabs and Canvas, remappable in Brave's shortcut settings. Default keys: Alt+Shift+1 (Tabs) and Alt+Shift+2 (Canvas). | done — menu and default keys checked; the shortcut settings page was not opened. |

Done when two windows keep different layouts across a restart.

Checked on 2026-12-29 (build, temporary profiles): the View submenu shows both
items and their keys; Canvas hides the page and leaves tab strip, toolbar and
sidebar; after a restart with `--restore-last-session` one window stayed Canvas
and one stayed Tabs; a new window took the last layout used; real Alt+Shift+1
and 2 input switched both ways and the page came back; a new tab kept Canvas.

**Not checked:** private windows, reopening a closed multi-tab window, the web
panel and split view while in Canvas, clicks on the placeholder, the shortcut
settings page. No tests written; `brave_browser_tests.exe` is absent.

### L2 — Tabs layout

| ID | Task | Status |
| --- | --- | --- |
| L2.1 | Tab position: Top (default), Bottom, Left, Right. Left and Right use Brave vertical tabs, not upstream's; this covers Phase 2 tasks 2.1–2.3. Profile-wide. | done — ☰ → View → Tab position (`brave/browser/ui/layout/tab_position.*`). No new control in Settings. Bottom is off on macOS. |
| L2.2 | Bottom tab strip as a setting, with its background following the frame; drag to reorder, drag out to a new window, hover cards, window dragging. | done — see checks below. The tab context menu was not opened. |
| L2.3 | A collapsed group shows its name and tab count; click expands. | done — `BraveTabGroupHeader::ShowStackCount()`: "name (N)", or "N" for an untitled group. A long name is elided, not the count. |
| L2.4 | Reorder by drag and middle-click close in all four positions. | done. |

Checked on 2026-12-30 (build, temporary profiles, real mouse input): each
position from the menu; drag to reorder and middle-click close in all four; in
Bottom also expanding a stack, the hover card opening upward, dragging a tab out
to a new window, moving the window by the toolbar and maximizing; the count on a
collapsed stack with tabs on Top, Bottom and Right, updating when a tab was
added; Bottom and the stack back after a restart.

**Not checked:** tab and group context menus or the group editor at the bottom,
dark theme, inactive-window color, fullscreen, the bookmarks bar, Canvas
together with another tab position, private windows, Linux, RTL, a long group
name, the collapsed vertical strip. No tests written or run.

### L3 — Canvas layout

A surface over the contents area (a Views surface in L3, a WebUI page since
C1). Cards are
page snapshots, not live pages; the tab strip is hidden. An address-bar or
bookmark navigation while the canvas is shown opens that tab's card.

| ID | Task | Status |
| --- | --- | --- |
| L3.1 | Unlimited 2D plane with one card per tab (snapshot taken as in L0.1, favicon, title). Placeholder card when there is no snapshot; opening the canvas must not load any tab. New tabs are placed without covering existing cards. | done — cards, snapshots, placeholders and placement of a new tab checked. Opening a tab with Ctrl+T in Canvas was not checked. |
| L3.2 | Pan (drag empty space with middle button, or Space + drag; scroll) and zoom around the pointer (Ctrl + scroll, pinch), with a zoom limit, "100%" and "show all". | done — Ctrl+scroll zoom, scroll, middle-drag pan, "100%" and "show all" checked. Space+drag, Shift+scroll, pinch and the zoom limits not checked live. |
| L3.3 | Drag cards to place them. Save positions per tab and viewport per window in session extra data, written when a gesture ends. | done — drag checked; positions, zoom and pan came back after a restart. |
| L3.4 | Click selects, Ctrl+click adds, drag on empty space draws a rubber band, dragging a selected card moves the whole selection. | done — Ctrl+click, rubber band and group move checked. |
| L3.5 | Double-click or Enter opens the card full-window as a normal live page. Esc returns to the canvas only if the page did not use the key; Alt+Shift+2 always returns. | done — double-click opens, Esc returns (checked). Enter and Alt+Shift+2 from an open card were not checked. |
| L3.6 | Stacks: a group is one card with name and count; click expands it into its tab cards and collapses it again. The stack position is stored on its member tabs, because group ids change on restore. | done — stack card, expand and collapse checked. Members of an expanded stack sit in a grid and move with it; they cannot be placed one by one. |
| L3.7 | Close a card (× and middle-click), and keep the canvas in step with tabs opened, closed, navigated or regrouped elsewhere. | built — middle-click close and a tab closed elsewhere checked; the × button and outside regroup/navigate not checked. Stack cards have no ×. |
| L3.8 | Keep snapshots across restarts in a disk cache inside the profile, matched to tabs by an id in tab extra data. Never write for private windows. Delete an image when its tab is gone for good, and all of them on "Clear browsing data". Cap the cache size and do disk work off the UI thread. | built — images came back after a restart and are deleted when the tab is closed. "Clear browsing data", the size cap and private windows not checked. |

Done when positions, zoom, pan, stacks and card images come back after a
restart.

### L4 — morph animation

| ID | Task | Status |
| --- | --- | --- |
| L4.1 | Switching layouts animates each snapshot between its tab position and its card position (under 300 ms). | todo |
| L4.2 | Same motion for opening a card and returning to the canvas. | todo |
| L4.3 | Instant switch when the system asks for reduced motion. Check frame rate with 50+ tabs. | todo |

### Verification

- Unit tests for the parts without UI: canvas transforms, hit-testing,
  rubber-band selection, card placement, saved-state parsing.
- Live checks with real mouse and keyboard input, not DevTools clicks.
- `brave_browser_tests.exe` has been absent so far; say so if tests are not
  run.

### Not in this plan

Sidebar layout, Spaces, nested stacks, live pages on the canvas, macOS menu
and shortcuts.

## Later, after MVP

- Per-profile persistence of ninjabrowser panel settings
- Extra customization
- Compact toolbar visibility/layout pass

## Likely files for phases 1–5

- `brave/components/sidebar/common/features.cc`
- `brave/browser/ui/sidebar/sidebar_web_panel_controller.*`
- `brave/browser/containers/container_specifier_utils.*`
- `brave/components/containers/content/browser/storage_partition_utils.*`
- `brave/chromium_src/chrome/browser/tab_contents/tab_util.*`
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
