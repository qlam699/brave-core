# Architecture

Verified against this checkout on 2026-12-26. Paths are relative to `src/`
unless noted. If a later revision disagrees, trust the source and update this
file.

## Layering

```
ninjabrowser workspace
  src/                  Chromium
  src/brave/            Brave customizations
    chromium_src/       Brave overlays / plaster patches of Chromium
    browser/            Brave browser UI and services
    components/         Brave components (sidebar, containers, p3a, ...)
```

Prefer Brave files under `src/brave/` for ninjabrowser UI work. Touch
Chromium files only when Brave already patches that path, and keep the change
minimal.

## Browser window and layout

Owner: `BraveBrowserView` in
`brave/browser/ui/views/frame/brave_browser_view.cc`.

For a normal tabbed window with sidebar support:

1. `BraveBrowserView` creates `SidebarContainerView`.
2. Layout is `BraveBrowserViewTabbedLayoutImpl`.
3. Horizontal order is: vertical tabs, sidebar, side panel, then page
   contents. Left/right alignment can flip this. The website panel overlays
   the page contents and does not take a layout column.

Sidebar alignment pref: Chromium `prefs::kSidePanelHorizontalAlignment`
(`side_panel.is_right_aligned`). `true` means the panel/sidebar is on the
right. `BraveBrowserView::UpdateSideBarHorizontalAlignment()` applies it to
the sidebar and, when the web-panel feature is on, to
`BraveMultiContentsView::SetWebPanelOnLeft()`.

## Window layouts (D20)

`ninja_layout::WindowLayoutController` (`brave/browser/ui/layout/`, one per
normal window) owns the window's mode, `Tabs` or `Canvas`. It does not own tab
state. `BraveBrowserView::UpdateWindowLayout()` applies the mode through
`BraveMultiContentsView::SetCanvasVisible()`, which shows
the canvas page and moves the contents containers out of view; upstream layout
reads the containers' own visibility, so hiding them would not be undone.

The mode is stored in session window extra data (`brave_window_layout`) and,
except off the record, in the pref `brave.ninja_layout.last_used` for new
windows. Window extra data needs its own hooks: rebuild
(`session_service_base.cc`), restore (`session_restore.cc`) and closed windows
(`browser_live_tab_context.cc`).

Tab position is profile-wide: Left and Right are Brave vertical tabs, Bottom is
`brave.tabs.horizontal_tabs_at_bottom`. For Bottom, the layout sets upstream's
strip type to `kNone` so the toolbar takes the caption-button row, places the
horizontal strip itself, and `BraveBrowserView` paints the strip's background.

### Canvas

The canvas is an internal page, `chrome://brave-canvas` (React in
`brave/components/brave_canvas/`), hosted by `CanvasWebView` in each window that
has shown it. `BraveCanvasPageHandler` (`ui/webui/brave_canvas/`) sends it the
cards built from `TabStripModel` (web panel tabs excluded), places new cards,
and carries out moves, opens and closes. The page does pan, zoom, selection and
stack expansion. It refuses to work in a tab. Images and favicons go over mojo
as data URLs. While a preview is shown the page's native window ignores events,
so that the views drawn over it can be clicked. An open
card is a state on the controller, preview or full window: the mode stays
`Canvas` while the page shows.

In Canvas the contents area takes the whole height and the top container is
moved above it in z-order. It holds only the real toolbar, laid out at
`CanvasPreviewFrame::ToolbarBounds()` while a card is open and hidden otherwise
(`brave_browser_view_tabbed_layout_impl`,
`BraveBrowserView::UpdateTopContainerForCanvas`). The Windows caption buttons
get a layer to stay above the page. The preview is not a copy: the active tab's
contents container is laid out inside `CanvasPreviewFrame`. Containers not on
show are moved outside the view, never hidden or emptied, because session
restore needs a non-empty contents size.

- Geometry and serialization: `layout/canvas_model.*` (unit tests in
  `ninja_layout_unittests`).
- Per-tab state (random id, card position, stack position, image):
  `CanvasTabData`, saved as tab extra data `brave_canvas_card`. Pan and zoom
  are window extra data `brave_canvas_viewport`. Never key saved data by tab
  group id; restore relabels groups.
- Images are taken when a page is left, not when the canvas opens, so opening
  it loads nothing. `canvas_snapshot_store.*` keeps them in
  `<profile>/Canvas Snapshots/`, off the UI thread, never off the record.

## Sidebar

Do not write a new sidebar. Reuse:

| Piece | Role |
| --- | --- |
| `SidebarService` | Per-profile item list, order, show option |
| `SidebarController` | Per-window runtime controller, owned via user data |
| `SidebarModel` | Window model over the service items |
| `SidebarContainerView` | Views host, collapse / mouse-over / hide |
| `SidebarItem` | Built-in or custom web item |

Show option pref: `sidebar::kSidebarShowOption`
(`brave.sidebar.sidebar_show_option`).

Values in `SidebarService::ShowSidebarOption`:

- `kShowAlways = 0`
- `kShowOnMouseOver = 1`
- `kShowNever = 3` (value 2 is retired)

Default: `GetDefaultShowSidebarOption()` in
`brave/browser/ui/sidebar/sidebar_utils.cc`. On this development channel,
non-stable defaults to `kShowAlways` unless
`--dont-show-on-sidebar-non-stable` is set. Stable defaults to `kShowNever`
unless the Griffin first-run target-user flag is set.

Item persistence: `sidebar::kSidebarItems` (`brave.sidebar.sidebar_items`).
Custom web items store `url`, `title`, `open_in_panel`,
`use_mobile_user_agent`, `freeze_timeout_minutes` (default `20`, `0` = Off),
and `container_id` when the item was added from a container tab. Empty
`container_id` means default profile storage. The same URL may appear once
per container.

Built-in catalog: `brave/browser/ui/sidebar/built_in_item_catalog.cc`.
Current built-in types include Talk, Wallet, Bookmarks, Reading List,
Playlist, Chat UI, News. Adding a built-in item requires a new unused
`BuiltInItemType` value; never renumber existing ids.

Phase 1 runtime check on 2026-12-26, using
`src/out/Component/brave.exe` and an isolated profile:

- Default LTR launch showed the sidebar rail on the right.
- Setting `side_panel.is_right_aligned` to `false` moved that same rail
  to the left.
- `brave.sidebar.sidebar_show_option=3` (`kShowNever`) hid the rail and
  showed the toolbar `Show sidebar` button.
- `sidebar_show_option=1` (`kShowOnMouseOver`) hid the rail until the
  pointer entered the left hot corner, then hid it again after the
  pointer left.
- The settings context menu in `sidebar_control_view.cc` still lists
  Always, Mouse over, and Never, plus move left/right.

`brave_browser_tests.exe` / `browser_tests.exe` were not present in
`src/out/Component`, so `HideSidebarUITest` and `SidebarRightSideTest`
were not run.

## Vertical tabs

Brave and upstream Chromium vertical tabs currently coexist. MVP must use
**one** backend.

Brave backend:

- Pref: `prefs::kBraveVerticalTabsEnabled` (`brave.tabs.vertical_tabs_enabled`)
- Controller: `VerticalTabController`
- UI: `BraveVerticalTabStripRegionView`
- Tab state remains in `TabStripModel` / `BraveTabStripModel`

Upstream backend uses Chromium `prefs::kVerticalTabsEnabled`. Do not enable
both as sources of truth.

Default for Brave vertical tabs is off
(`VerticalTabControllerUnitTest.ShouldShowBraveVerticalTabsDefaultOff`).

### Collapsed icon size (D18)

Pref `brave.tabs.vertical_tabs_collapsed_icon_size` (16, 20 or 24; default
16). `VerticalTabController::GetVerticalTabIconSize()` returns it while the
window's strip is collapsed, including while floating over a collapsed
strip. The strip region view reports the state in `SetState()`, so
per-window expand state works. In Focus Mode the strip counts as collapsed.

`GetVerticalTabSize()` is twice the icon size and replaces the fixed 32px
for row height, collapsed width, pinned grid and new-tab button. Do not use
`tabs::kVerticalTabHeight` for new vertical-tab layout.

`BraveTab::EnlargeIconForCollapsedVerticalTabs()` grows the `TabIcon` view,
and a plaster on `TabIcon::OnPaint()` scales the painting to fill it.

It also offsets the title. `Tab::Layout()` only moves the title when
`target_title_bounds_` changes, so offset from that value, never from the
title's current bounds, or the offset adds up on every layout.

## Side panel vs website panel

These are different surfaces that share the same window space.

| Surface | Meaning |
| --- | --- |
| Chromium/Brave side panel | Built-in panels such as bookmarks, Leo, wallet |
| Sidebar web panel | User URL loaded in a browser-managed `WebContents` |

`SidebarItem::PanelType`:

- `kNone` — open in a normal tab
- `kSidePanel` — built-in side panel entry
- `kWebPanel` — website panel, **only effective when**
  `sidebar::features::kSidebarWebPanel` is enabled

Feature flag:

- File: `brave/components/sidebar/common/features.cc`
- `BASE_FEATURE(kSidebarWebPanel, FEATURE_ENABLED_BY_DEFAULT)`
- about:flags name: `sidebar-web-panel`

When the feature is off, a stored web-panel item opens as a tab
(`SidebarItem::is_web_panel_type()`).

ninjabrowser default: custom website items added from the current tab are
stored with `open_in_panel=true`. On first profile start with the feature
on, `SidebarServiceFactory` converts older custom tab items to panel items
and sets `brave.sidebar.custom_web_items_migrated_to_panel`. A later
"Open in tab" choice is kept. Built-in side-panel items such as Bookmarks,
Leo, and Reading List still open in the Chromium/Brave side panel.

## Website panel lifecycle (current ninjabrowser behavior)

Controller: `sidebar::SidebarWebPanelController`.

Open path:

1. User clicks a web-panel sidebar item.
2. `SidebarController::OnItemPressed()` closes any side panel without
   animation, then `ToggleWebPanel()`.
3. A cold `OpenWebPanel()` creates a `WebContents` in the sidebar item's
   stored container storage partition.
4. `WebPanelMarker` is attached **before** tab-strip insertion.
5. The contents are inserted as a pinned background tab at index 0.
   `BraveTab` hides that tab and `TabStripLayoutHelper::CalculateBoundsExcludingHiddenWebPanels()`
   excludes hidden `WebPanelMarker` slots from tab-strip ideal, preferred,
   and minimum width calculations, so it does not appear as a pinned tab
   and does not push the `+` (New Tab) button to the right.
6. `BraveMultiContentsView::SetWebPanelContents()` shows them as an overlay
   on top of the main page. The main contents keep their full width,
   margins, border, and corner radii (`ShouldUseBraveWebViewRoundedCornersForContents()`
   and `IsContentsAloneInBrowserFullscreen()` do not key off
   `IsWebPanelVisible()`).
7. `PreparePanelContentsForDisplay()` calls `WasShown()`, turns off
   auto-discard, and keeps the extension view type as tab contents.
8. The URL is loaded with `NavigationController::LoadURLWithParams()`.

Hide / switch / reopen path (multi-instance):

- `SidebarWebPanelController` maintains one `PanelEntry` per opened
  `(url, container_id)` sidebar item (`panels_`), each with its own pinned
  hidden tab (`WebPanelMarker`), `WebContentsObserver` audio/visibility
  tracking, and `base::OneShotTimer` auto-freeze countdown.
- UI `×`, clicking the active sidebar item, side-panel swap, and clicking
  the uncovered main content area (`OutsideClickEventObserver` +
  `BraveMultiContentsView::IsPointInMainContentsOutsideWebPanel()`) call
  `CloseWebPanel()`, hiding the displayed panel while keeping all opened
  panel tabs alive in the background (and activating the displayed main tab
  if the hidden panel was active in `TabStripModel`). On Aura,
  `OutsideClickEventObserver` attaches as a `kSystem`-priority
  `PreTargetHandler` on the browser `root_window` (filtered to
  `content_window` targets) so it observes clicks before
  `wm::FocusController` synchronously triggers
  `BrowserView::OnActiveTabChanged()` and detaches/reattaches the main
  `WebContents`. Clicking the desktop, another window, browser
  toolbar/omnibox, inside the web panel, or its 8px inner resize border
  keeps the panel open. Hidden panels do NOT
  hold `KeepPageVisible()`; they enter `Visibility::HIDDEN` naturally to
  throttle background timers/RAF/GPU while preserving DOM, session, and
  audio playback.
- Clicking another sidebar website item parks the currently displayed panel
  hidden in the background (`ScheduleFreeze()` after detaching from
  `WebView`) and shows the target item's existing `PanelEntry` (calling
  `CancelFreeze()` to unfreeze immediately with zero reload) or creates a
  new one if cold — without destroying or reloading the previous site. If
  the previous panel was the active tab in `TabStripModel`, the newly shown
  panel is activated in `TabStripModel` so the omnibox updates immediately.
- Hidden non-audible panels automatically freeze via
  `WebContents::SetPageFrozen(true)` after `item.freeze_timeout_minutes`
  (default 20 min, configurable per item via right-click `Auto-freeze`
  submenu). Audible panels (currently or recently audible) cancel/skip
  freezing so music/video keeps playing uninterrupted.
- Each sidebar item with a live panel shows a subtle `#0B57D0` pill on its
  trailing edge (short pill in background, taller pill when displayed) — or
  a muted slate-gray pill (`#64748B` at 60% alpha) plus `0.55f` favicon
  opacity while frozen in the background — and exposes per-item
  `Auto-freeze`, `Freeze panel now`, `Freeze all inactive panels`,
  Mute/Unmute, and **Close** (`DestroyWebPanelForItem()`) in its
  right-click context menu.
- Switching the active main tab does not reload or recreate any panel,
  and does not restore per-tab focus onto sidebar buttons
  (`SidebarButtonView` uses `FocusBehavior::ACCESSIBLE_ONLY` and
  `BraveBrowserView::OnActiveTabChanged()` clears any sidebar view from
  `ChromeWebContentsViewFocusHelper`).

Destroy path:

- `DestroyWebPanelForItem()` closes only that item's panel tab (used by
  right-click **Close**, `OnWillRemoveItem()`, and switching an item away
  from web-panel type). `DestroyOrphanedPanels()` cleans up panels after a
  sidebar item's URL is edited. `DestroyWebPanel()` closes all live panels.
- `IsWebPanelOnlyTab()` checks that every tab in `TabStripModel` is a web
  panel tab, and `BraveTabStripModel::DetermineNewSelectedIndexExcluding()`
  excludes all `WebPanelMarker` tabs so closing a main tab never exposes a
  hidden background panel in the main pane.
- Shutdown uses `CloseWebPanelForShutdown()`, which detaches and deletes
  every live panel tab in `panels_` synchronously and skips unload handlers.
- `HasOpenPanel()` is true only while a panel UI is open. `HasPanelTab()`
  stays true while any live panel tab remains. `HasPanelForItem(item)`
  checks whether a specific sidebar item has a live panel.
  `IsWebPanelOnScreen()` is true only while a panel occupies side-panel
  space, so hidden panels do not block side-panel open animation.
- `WebPanelMarker` and `SidebarController::IsWebPanelTab()` (`IsPanelContents()`)
  cover every live panel tab, so session restore and shared pinned-tab
  tracking skip all of them.
- Mid-close re-click of the same item can reverse the close animation and
  keep the existing tab.

Fullscreen within panel:

- `FullscreenController::MaybeToggleFullscreenWithinTab()` checks
  `ShouldUseFullscreenWithinTabForWebPanel(web_contents)` (`WebPanelMarker`)
  via `brave/rewrite/chrome/browser/ui/exclusive_access/fullscreen_controller.cc.yaml`
  and `brave/chromium_src/chrome/browser/ui/exclusive_access/fullscreen_controller.cc`.
- HTML5 `requestFullscreen()` from a sidebar web panel enters Chromium's
  `FullscreenWithinTabHelper` (`kPseudoContent`) instead of OS fullscreen,
  keeping the browser window, main tab, and sidebar untouched.
- Sidebar web panels always keep the floating bottom-right mini toolbar
  hidden (`BraveContentsContainerView::UpdateBorderAndOverlay()` and
  `BraveMultiContentsViewMiniToolbar::UpdateState()` for `Style::kWebPanel`),
  so `BraveContentsContainerOutline` draws a plain 2px `#0B57D0` border
  without a notch and bottom-right page/player controls stay unobstructed.
  Focusing the web panel drives the main browser toolbar and omnibox.

Shields / ad blocking:

- The panel is an ordinary tab `WebContents`, so Shields and ad blocking
  attach through the same tab path as the main page. No Shields code keys
  off `WebPanelMarker`.
- Live check on 2026-12-26: `http://127.0.0.1:8766/ads.html` blocked
  `pagead2.googlesyndication.com` and `googleads.g.doubleclick.net` on both
  the main tab and the open web panel
  (`script=blocked fetch=blocked`).
- This Component build has an empty `BRAVE_SERVICES_KEY`, so the official
  filter-list catalog component update fails with HTTP 403. Unofficial
  fallback seeds public EasyList / uBlock / Brave unbreak / ABPVN
  subscriptions once, downloads Brave `resources.json` into the profile
  `AdblockFallback` directory, and opens the DAT-cache catalog gates after
  2 seconds if the catalog stays empty. After that load, `chrome://adblock-internals`
  showed 129,017 additional-engine network filters.

Extensions:

- The panel is an ordinary tab `WebContents`. Content scripts inject the
  same way they do on a normal tab.
- `PreparePanelContentsForDisplay()` forces `WasShown()` because the panel
  is inserted as a background tab, and it sets
  `extensions::mojom::ViewType::kTabContents` when the view type is still
  invalid.
- Live check on 2026-12-26: a hover content script set
  `data-nb-hover-ready` on the panel page and recorded `hover-target` on
  mouseover inside the open panel.

Important current facts:

- The panel uses the sidebar item's stored container. `CreatePanelWebContents()`
  calls `containers::GetStoragePartitionConfigForContainerSpecifier()` and
  `tab_util::GetSiteInstanceForNewTab()`. `AddItemWithCurrentTab()` stores
  `GetContainerIdForWebContents()` on the item.
- Closing the panel UI hides the page. It does not unload it. Switching the
  main tab also leaves that live page in its stored container.
- Reopening the same item shows the existing `WebContents` when the panel
  container still matches the item.
- Live check on 2026-12-27 with `pnpm start`: a Personal cookie item kept
  the panel at `account=A` after the main tab moved to Social; opening the
  Social item showed `account=B`; switching the main tab back to Personal
  left the panel at `account=B`.
- Shutdown uses `CloseWebPanelForShutdown()`, which detaches synchronously
  and skips unload handlers.
- `WebPanelMarker` keeps the pinned panel tab out of shared pinned-tab
  tracking and pinned-tab reset.
- The same marker hides the tab from the main strip, tab search, Ctrl+Tab,
  and numbered-tab commands. Live check on 2026-12-27: opening
  `https://example.com/` in the sidebar panel left one visible main tab.
- While the live panel page is recently audible, its sidebar item shows a
  small speaker badge overlaying the top-right of the favicon. The badge
  remains after the panel UI is hidden, and uses the muted speaker while
  the panel is muted. Live check on 2026-12-27 with `pnpm start`: a
  YouTube panel video showed the speaker badge on top of the YouTube
  sidebar icon.
- Web-panel sidebar icons also overlay that item's stored container
  icon on the bottom-left of the favicon. The badge uses the same
  `ContainerModel` image as the tab strip, stays put when the active
  tab changes container, and hides when the item has no stored
  container. Live check on 2026-12-27 with `pnpm start`: the Personal
  cookie item kept the blue Personal badge and the Social cookie item
  kept the purple Social badge while the main tab changed.

Mini toolbar: `BraveMultiContentsViewMiniToolbar` with `Style::kWebPanel`.
It displays **Back**, **Forward**, **Reload/Stop**, favicon, domain (when
inactive), **Open in tab**, and **Close** (`×`). Back / Forward / Reload-Stop
drive the panel `WebContents`'s `NavigationController` directly and track
navigation/loading state via `content::WebContentsObserver`. **Open in tab**
opens the panel's current visible/committed URL in a new foreground main tab
preserving the panel's container (`storage_partition_config`), then hides the
overlay via `SidebarWebPanelController::CloseWebPanel()` while keeping the
panel alive. Close goes through `SidebarWebPanelController::CloseWebPanel()`
and hides the panel while keeping the page. `BraveContentsContainerOutline::Style::kWebPanel`
strokes both the notched web-panel ring and the outer right/bottom edges
around the mini toolbar with a unified 2px `#0B57D0` blue border, and
`BraveMultiContentsViewMiniToolbar::UpdateState()` reserves the 2px
stroke in its trailing/bottom margins so controls and text stay clear of
the border. In `Style::kWebPanel`, all mini-toolbar action buttons
remove `views::FocusRing` (`SetInstallFocusRingOnFocus(false)` +
`FocusRing::Remove()`) and use `FocusBehavior::ACCESSIBLE_ONLY` so no
circular focus border appears around them. All normal-window focus borders
(`kColorBraveSplitViewActiveWebViewBorder`, `kColorLocationBarFocusRing`,
`ui::kColorFocusableBorderFocused`, and `ui::kColorSysStateFocusRing`)
use `#0B57D0` (2px).

Resize: `WebPanelResizeArea` in
`brave/browser/ui/views/frame/split_view/brave_multi_contents_view.cc`.
The handle is a child of `BraveContentsContainerView` for the web panel, not
a sibling of the main contents. It paints to a compositor layer, sits above
the container outline, and keeps an 8px hit target on the panel's inner
edge. The handle overlays the page instead of reserving a gap. The visible
edge is a 2px dark-blue line (`#0B57D0`). Width lives on
`BraveMultiContentsView::web_panel_width_`. Dragging the handle changes only
the overlay width. The main contents stay full width.

Live check on 2026-12-27: with the overlay open, the main tab stayed
`innerWidth=1224`. The panel sat flush against the main page with a dark-blue
inner border. Dragging that edge widened the panel to `innerWidth=476` and
then narrowed it to `innerWidth=400`. The hover cursor on that edge was the
horizontal resize cursor.

Focus helpers: `IsWebPanelRelatedFocusChange()` in
`brave/browser/ui/sidebar/sidebar_utils.cc`.

## Containers

Windows build flag: `enable_containers` is true on Win/Mac/Linux
(`brave/components/containers/buildflags/buildflags.gni`).

Runtime feature: `containers::features::kContainers`, enabled by default.

Navigation inheritance helper:
`containers::GetStoragePartitionConfigToInherit()` in
`brave/browser/containers/containers_navigator_utils.cc`.

The website panel uses the container stored on the sidebar item. It
creates its `WebContents` with that item's `StoragePartitionConfig` and
does not follow the currently selected main tab. Adding the current tab
stores `container_id` on `SidebarItem`. Do not invent a second isolation
mechanism. Items with an empty `container_id` open in default profile
storage.

Restored container tabs are pinned in
`MaybeSetContainerSiteInstance()` (`chromium_src/chrome/browser/ui/browser_tabrestore.cc`).
HTTP(S) restores get a SiteInstance for the restored URL. WebUI restores
(`chrome://newtab/` and similar) get a blank SiteInstance in the same
container partition, so Chromium can still defer WebUI view creation
without loading the page in the default partition.

### Automatic tab groups by site

`DomainTabGroupController` is a per-window `TabStripModelObserver`
created in `BraveBrowserWindowFeatures::Init()` for normal windows. It
uses the regular `TabStripModel` tab-group API; there is no second tab
model. Tabs are keyed by the registrable domain (eTLD+1, private
registries included) of the last committed URL, or the host for IP
addresses and localhost. Only http(s) tabs count, and the container is
ignored, so one site gets one group across all containers.

A grouping pass runs 300 ms after a tab is inserted, replaced, removed,
or commits a URL on a different site, and again when the
`brave.tabs.auto_group_by_domain` pref is turned on. It is skipped while
a tab drag is active (retried later), while a group is in focus mode, or
while the strip is closing. Each site with two or more eligible tabs gets
one group titled with the domain; a site down to one tab is ungrouped.

The controller only moves tabs that are ungrouped or in its own groups.
It never touches pinned tabs, split tabs, the web panel tab, or groups
the user created. A group change it did not make (drag into or out of a
group, "Remove from group", "Add to new group") opts that tab out until
it navigates to another site. Its own groups are tracked in memory; after
a restart it adopts a group whose title equals the domain and whose tabs
are all on that domain.

The pref can also be flipped from the last item of the tab group
right-click bubble (`TabGroupEditorBubbleView`, patched through
`rewrite/chrome/browser/ui/views/tabs/groups/tab_group_editor_bubble_view.cc.yaml`).

## Toolbar

`BraveToolbarView` subclasses Chromium `ToolbarView`. It already has the
location bar plus Brave buttons (wallet, VPN, AI Chat, vertical-tab toggle,
side-panel button, and others). A cleaner ninjabrowser toolbar is a
visibility/layout change, not a new navigation engine.

## Optional Brave features

These are official `declare_args()` / buildflags. Defaults are on when the
build is not Brave Origin:

| Flag | File |
| --- | --- |
| `enable_brave_wallet` | `brave/components/brave_wallet/common/buildflags/buildflags.gni` |
| `enable_brave_rewards` | `brave/components/brave_rewards/core/buildflags/buildflags.gni` |
| `enable_brave_vpn` / `_v1` / `_v2` | `brave/components/brave_vpn/common/buildflags/buildflags.gni` |
| `enable_brave_news` | `brave/components/brave_news/common/buildflags/buildflags.gni` |
| `enable_brave_talk` | `brave/components/brave_talk/buildflags/buildflags.gni` |
| `enable_tor` | `brave/components/tor/buildflags/buildflags.gni` |
| `enable_ai_chat` | `brave/components/ai_chat/core/common/buildflags/buildflags.gni` |
| `enable_brave_stats_updater` | `brave/browser/brave_stats/buildflags.gni` |

P3A has **no** verified GN arg that compiles the whole component out.
Runtime/policy controls that do exist:

- Local-state pref `p3a::kP3AEnabled` (`brave.p3a.enabled`)
- Policy `BraveP3AEnabled`
- Component: `brave/components/p3a/`

Do not disable P3A by deleting the directory. Verify a supported switch
before changing it.

`is_brave_origin_branded=true` turns many of the flags above off, and also
changes branding. Do not use it as the ninjabrowser feature switch.

## Security boundaries to keep

- Panel pages are ordinary web content in a `WebContents`.
- No privileged JS bindings on panel sites.
- Respect profile, container, permission, download, and popup rules.
- Do not auto-grant camera, mic, location, or notifications.
- Do not weaken Safe Browsing, sandbox, cert checks, or updates.

## Known MVP gaps in current Brave behavior

1. `kSidebarWebPanel` is now on by default for ninjabrowser.
2. Phase 2 vertical tabs (`kBraveVerticalTabsEnabled`) is not yet wired as
   the ninjabrowser default.
3. Phase 7 optional Brave features (Wallet, Rewards, VPN v1/v2, News, Talk,
   Tor, Stats updater) are now disabled in `src/out/Component/args.gn`, while
   AI Chat (Leo) and Sync remain compiled in. P3A disable mechanism is still
   open (N4).
4. Phase 5.2 focus helpers are still the existing Brave implementation and
   have not had a dedicated ninjabrowser pass.
5. The latest rebuild used `pnpm run build` + `autoninja` on 2026-12-27
   (`chrome.dll` rebuilt at 22:25). `unit_tests.exe` and
   `brave_browser_tests.exe` were still absent, so the updated browser
   tests were not run.
