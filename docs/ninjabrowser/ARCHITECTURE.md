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
3. Horizontal order is: vertical tabs, sidebar, side panel / web panel,
   then page contents. Left/right alignment can flip this.

Sidebar alignment pref: Chromium `prefs::kSidePanelHorizontalAlignment`
(`side_panel.is_right_aligned`). `true` means the panel/sidebar is on the
right. `BraveBrowserView::UpdateSideBarHorizontalAlignment()` applies it to
the sidebar and, when the web-panel feature is on, to
`BraveMultiContentsView::SetWebPanelOnLeft()`.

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
`use_mobile_user_agent`.

Built-in catalog: `brave/browser/ui/sidebar/built_in_item_catalog.cc`.
Current built-in types include Talk, Wallet, Bookmarks, Reading List,
Playlist, Chat UI, News. Adding a built-in item requires a new unused
`BuiltInItemType` value; never renumber existing ids.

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
- `BASE_FEATURE(kSidebarWebPanel, FEATURE_DISABLED_BY_DEFAULT)`
- about:flags name: `sidebar-web-panel`

When the feature is off, a stored web-panel item opens as a tab
(`SidebarItem::is_web_panel_type()`).

## Website panel lifecycle (current Brave behavior)

Controller: `sidebar::SidebarWebPanelController`.

Open path:

1. User clicks a web-panel sidebar item.
2. `SidebarController::OnItemPressed()` closes any side panel without
   animation, then `ToggleWebPanel()`.
3. `OpenWebPanel()` creates a `WebContents` for the current profile.
4. `WebPanelMarker` is attached **before** tab-strip insertion.
5. The contents are inserted as a pinned background tab at index 0.
6. `BraveMultiContentsView::SetWebPanelContents()` shows them beside the
   main page.
7. The URL is loaded with `NavigationController::LoadURLWithParams()`.

Important current facts:

- The panel uses the profile's default storage partition.
  `OpenWebPanel()` does **not** set a container / storage partition.
- Closing the panel closes the panel tab (`chrome::CloseWebContents`).
- Reopening creates a **new** `WebContents` and loads the item URL again.
- Mid-close re-click of the same URL can reverse the close animation and
  keep the existing tab.
- Shutdown uses `CloseWebPanelForShutdown()`, which detaches synchronously
  and skips unload handlers.
- `WebPanelMarker` keeps the pinned panel tab out of shared pinned-tab
  tracking and pinned-tab reset.

Mini toolbar: `BraveMultiContentsViewMiniToolbar` with `Style::kWebPanel`.
It currently shows favicon, domain, and close. Close goes through
`SidebarWebPanelController::CloseWebPanel()`. Back / forward / reload are
**not** on the panel toolbar. "Open in tab" is a sidebar item context-menu
action, not a panel toolbar button.

Resize: `WebPanelResizeArea` inside
`brave/browser/ui/views/frame/split_view/brave_multi_contents_view.cc`.
Width lives on `BraveMultiContentsView::web_panel_width_`.

Focus helpers: `IsWebPanelRelatedFocusChange()` in
`brave/browser/ui/sidebar/sidebar_utils.cc`.

## Containers

Windows build flag: `enable_containers` is true on Win/Mac/Linux
(`brave/components/containers/buildflags/buildflags.gni`).

Runtime feature: `containers::features::kContainers`, enabled by default.

Navigation inheritance helper:
`containers::GetStoragePartitionConfigToInherit()` in
`brave/browser/containers/containers_navigator_utils.cc`.

A new website panel that should honor a chosen container must create its
`WebContents` with the matching `StoragePartitionConfig`. Do not invent a
second isolation mechanism.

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

1. `kSidebarWebPanel` is off by default.
2. Closing the panel destroys the page; reopen reloads.
3. Panel mini toolbar lacks back / forward / reload / open-in-tab buttons.
4. New panel `WebContents` is not created with a chosen container.
5. Optional Brave features are still compiled in.
6. This session has not rebuilt or relaunched `brave.exe` after inspection.
