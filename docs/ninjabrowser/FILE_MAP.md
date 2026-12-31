# File map

Open these files first. Paths are under `src/` unless noted.

## Start / conventions

| Concern | Path |
| --- | --- |
| ninjabrowser agent entry | `../AGENTS.md` (workspace root) |
| ninjabrowser memory docs | `brave/docs/ninjabrowser/` |
| Brave agent conventions | `brave/.claude/CLAUDE.md` |
| Brave docs index | `brave/docs/README.md` |
| Brave best practices | `brave/docs/best_practices.md` |

## Window, layout, toolbar

| Concern | Path |
| --- | --- |
| Brave browser window | `brave/browser/ui/views/frame/brave_browser_view.h` `.cc` |
| Tabbed layout | `brave/browser/ui/views/frame/layout/brave_browser_view_tabbed_layout_impl.h` `.cc` |
| Layout tests | `brave/browser/ui/views/frame/layout/brave_browser_view_tabbed_layout_impl_unittest.cc` |
| Toolbar | `brave/browser/ui/views/toolbar/brave_toolbar_view.h` `.cc` |
| Side panel button | `brave/browser/ui/views/toolbar/side_panel_button.cc` |
| Window layout mode, session save/restore (D20) | `brave/browser/ui/layout/` |
| Layout commands, menu, shortcuts | `brave/browser/ui/brave_browser_command_controller.cc`, `brave/browser/ui/toolbar/brave_app_menu_model.cc`, `brave/chromium_src/chrome/browser/ui/accelerator_table.cc` |
| Canvas card header, toolbar placement | `views/layout/canvas_preview_frame.*`, `views/frame/layout/brave_browser_view_tabbed_layout_impl.*`, `brave_browser_view.*`, `brave_browser_frame_view_win.cc` |
| Canvas page: cards, gestures, look | `brave/components/brave_canvas/resources/`, mojom in `brave/components/brave_canvas/common/` |
| Canvas page browser side, host view | `brave/browser/ui/webui/brave_canvas/`, `brave/browser/ui/views/layout/canvas_web_view.*`, `split_view/brave_multi_contents_view.cc` |
| Canvas card preview (dimming, header) | `brave/browser/ui/views/layout/canvas_preview_frame.*` |
| Canvas geometry, saved state, unit tests | `brave/browser/ui/layout/canvas_model*`, `brave/browser/ui/layout/BUILD.gn` |
| Canvas tab data and image files | `brave/browser/ui/layout/canvas_tab_data.*`, `canvas_snapshot_store.*`, `brave/browser/browsing_data/brave_browsing_data_remover_delegate.cc` |
| Layout session hooks | `brave/chromium_src/chrome/browser/sessions/session_service_base.cc`, `session_restore.cc`, `brave/chromium_src/chrome/browser/ui/browser_live_tab_context.cc` and their `brave/rewrite/...yaml` |
| Tab position pref helpers, bottom tab strip | `brave/browser/ui/layout/tab_position.*`, `brave_browser_view_tabbed_layout_impl.cc`, `brave_browser_view.cc` (`UpdateTabStripPosition`) |
| Stack count on a collapsed group | `brave/browser/ui/views/tabs/brave_tab_group_header.cc`, `brave/rewrite/chrome/browser/ui/views/tabs/tab_group_header.h.yaml` |

## Sidebar

| Concern | Path |
| --- | --- |
| Feature flags | `brave/components/sidebar/common/features.h` `.cc` |
| Item model | `brave/components/sidebar/browser/sidebar_item.h` `.cc` |
| Prefs | `brave/components/sidebar/browser/pref_names.h` |
| Item JSON keys | `brave/components/sidebar/browser/constants.h` |
| Per-profile service | `brave/components/sidebar/browser/sidebar_service.h` `.cc` |
| Service factory / default show option | `brave/browser/ui/sidebar/sidebar_service_factory.cc` |
| Default show option helper | `brave/browser/ui/sidebar/sidebar_utils.h` `.cc` |
| Window controller | `brave/browser/ui/sidebar/sidebar_controller.h` `.cc` |
| Window model | `brave/browser/ui/sidebar/sidebar_model.h` `.cc` |
| Built-in catalog | `brave/browser/ui/sidebar/built_in_item_catalog.h` `.cc` |
| Built-in availability | `brave/browser/ui/sidebar/profile_built_in_item_provider.h` `.cc` |
| Sidebar Views host | `brave/browser/ui/views/sidebar/sidebar_container_view.h` `.cc` |
| Sidebar item list UI | `brave/browser/ui/views/sidebar/sidebar_items_contents_view.cc` |
| Sidebar item audio badge | `brave/browser/ui/views/sidebar/sidebar_item_view.h` `.cc` |
| Sidebar item container badge | `brave/browser/ui/views/sidebar/sidebar_item_view.h` `.cc`, `sidebar_items_contents_view.h` `.cc` |
| Sidebar browser tests | `brave/browser/ui/sidebar/sidebar_browsertest.cc` |
| Sidebar interactive tests | `brave/browser/ui/sidebar/sidebar_interactive_ui_tests.cc` |

## Website panel

| Concern | Path |
| --- | --- |
| Panel controller | `brave/browser/ui/sidebar/sidebar_web_panel_controller.h` `.cc` |
| Panel click-outside auto-close | `brave/browser/ui/sidebar/sidebar_web_panel_controller.h` `.cc` (`OutsideClickEventObserver`), `brave/browser/ui/views/frame/split_view/brave_multi_contents_view.h` `.cc` (`IsPointInMainContentsOutsideWebPanel()`) |
| Panel auto-freeze & frozen visual | `brave/browser/ui/sidebar/sidebar_web_panel_controller.*`, `brave/browser/ui/views/sidebar/sidebar_item_view.*`, `brave/browser/ui/views/sidebar/sidebar_items_contents_view.*`, `brave/components/sidebar/browser/sidebar_item.*`, `sidebar_service.*`, `constants.h` |
| Background tab freezing (`InfiniteTabsFreezing`) | `brave/rewrite/components/performance_manager/features.cc.yaml`, `brave/patches/components-performance_manager-features.cc.patch`, `brave/base/compile_overridden_features.inc` |
| Panel stored container | same controller: `CreatePanelWebContents()`, `PanelMatchesItemContainer()` |
| Hidden pinned-tab marker | `brave/browser/ui/tabs/public/web_panel_marker.h` |
| Hide panel tab on the strip | `brave/browser/ui/views/tabs/brave_tab.cc`, `brave_tab_container.h` `.cc`, `brave/chromium_src/chrome/browser/ui/views/tabs/tab_strip_layout_helper.cc`, `brave/rewrite/chrome/browser/ui/views/tabs/tab_strip_layout_helper.{h,cc}.yaml` |
| Skip panel tab in switching | `brave/rewrite/chrome/browser/ui/tabs/tab_strip_model.cc.yaml`, `brave/rewrite/chrome/browser/ui/browser_commands.cc.yaml` |
| Skip panel tab in tab search | `brave/rewrite/chrome/browser/ui/webui/tab_search/tab_search_page_handler.cc.yaml` |
| Multi-contents host / resize | `brave/browser/ui/views/frame/split_view/brave_multi_contents_view.h` `.cc` |
| Panel container / resize handle layout | `brave/browser/ui/views/frame/split_view/brave_contents_container_view.h` `.cc` |
| Panel outline / 2px `#0B57D0` border | `brave/browser/ui/views/frame/split_view/brave_contents_container_outline.h` `.cc` |
| Panel mini toolbar | `brave/browser/ui/views/frame/split_view/brave_multi_contents_view_mini_toolbar.h` `.cc` |
| Panel fullscreen-within-tab | `brave/rewrite/chrome/browser/ui/exclusive_access/fullscreen_controller.cc.yaml`, `brave/chromium_src/chrome/browser/ui/exclusive_access/fullscreen_controller.cc` |
| Focus border color mixers (`#0B57D0`) | `brave/browser/ui/tabs/brave_tab_color_mixer.cc`, `brave/browser/ui/color/brave_color_mixer.cc`, `brave/browser/ui/color/material_brave_color_mixer.cc`, `brave/chromium_src/ui/color/ui_color_mixer.cc` |
| Panel animations | `brave/browser/ui/views/animations/web_panel_animations.h` |
| about:flags entry | `brave/browser/about_flags.cc` (`sidebar-web-panel`) |
| Web panel browser tests | `brave/browser/ui/sidebar/web_panel_browsertest.cc` |
| Web panel interactive tests | `brave/browser/ui/sidebar/web_panel_interactive_ui_tests.cc` |

## Link preview (Peek, D19)

| Concern | Path |
| --- | --- |
| Spec, feature flag | `brave/browser/ui/peek/SPEC.md`, `peek_features.cc` (`kBravePeek`) |
| Card UI / per-tab controller | `brave/browser/ui/peek/peek_view.*`, `peek_controller_impl.*` |
| Page owner and delegate | `brave/browser/ui/peek/peek_contents.*` |
| 1 s long press, link drag start | `brave/browser/ui/peek/peek_link_gesture_detector.*` |
| Drop zone for a dragged link | `brave/browser/ui/peek/peek_drop_zone_view.*`, `peek_controller_impl.cc` |
| Link under the pointer | `brave/browser/ui/brave_browser_web_contents_delegate.cc` (`UpdateTargetURL`) |

## Background tab preview (Canvas, D23)

| Concern | Path |
| --- | --- |
| Trigger, widgets, countdown | `brave/browser/ui/views/new_tab_preview/new_tab_preview_controller.*`, owned by `BraveBrowserView` |

## Vertical tabs

| Concern | Path |
| --- | --- |
| Brave vertical-tab controller | `brave/browser/ui/tabs/public/vertical_tab_controller.h` |
| Controller impl | `brave/browser/ui/tabs/vertical_tab_controller.cc` |
| Brave prefs | `brave/chromium_src/chrome/common/pref_names.h` (`kBraveVerticalTabsEnabled`, collapse, side, width) |
| Region view | `brave/browser/ui/views/frame/vertical_tabs/vertical_tab_strip_region_view.h` `.cc` |
| Browser tests | `brave/browser/ui/views/frame/vertical_tabs/vertical_tab_strip_browsertest.cc` |
| Collapsed icon size (D18) | `brave/browser/ui/tabs/vertical_tab_controller.cc`, `brave/browser/ui/views/tabs/brave_tab.cc`, `brave_tab_strip_layout_helper.*`, `vertical_tab_strip_region_view.cc`, `brave/rewrite/chrome/browser/ui/views/tabs/tab/tab_icon.cc.yaml` |
| Tab strip model | `brave/browser/ui/tabs/brave_tab_strip_model.h` |
| Auto-group tabs by site (D17) | `brave/browser/ui/tabs/public/domain_tab_group_controller.h`, `brave/browser/ui/tabs/domain_tab_group_controller.cc`, created in `brave/browser/ui/browser_window/internal/brave_browser_window_features.cc` |
| Auto-group pref / setting | `brave/browser/ui/tabs/brave_tab_prefs.h` `.cc` (`kAutoGroupTabsByDomain`), `brave/browser/resources/settings/brave_appearance_page/tabs.html`, `brave/app/brave_settings_strings.grdp`, `brave/browser/extensions/api/settings_private/brave_prefs_util.cc`, `brave/browser/prefs/brave_pref_service_incognito_allowlist.cc` |
| Auto-group toggle in group right-click menu | `brave/rewrite/chrome/browser/ui/views/tabs/groups/tab_group_editor_bubble_view.cc.yaml`, `brave/rewrite/chrome/browser/ui/views/tabs/groups/BUILD.gn.yaml`, strings in `brave/app/brave_generated_resources.grd` (`IDS_TAB_GROUP_HEADER_CXMENU_AUTO_GROUP_BY_SITE_ON/OFF`) |
| Auto-group browser test | `brave/browser/ui/tabs/test/domain_tab_group_controller_browsertest.cc` |

## Containers

| Concern | Path |
| --- | --- |
| Build flag | `brave/components/containers/buildflags/buildflags.gni` |
| Runtime feature | `brave/components/containers/core/common/features.h` `.cc` |
| Inherit storage partition | `brave/browser/containers/containers_navigator_utils.h` `.cc` |
| Stored container partition | `brave/browser/containers/container_specifier_utils.h` `.cc` |
| Container id for a page | `brave/components/containers/content/browser/storage_partition_utils.h` `.cc` |
| New-tab SiteInstance helper | `brave/chromium_src/chrome/browser/tab_contents/tab_util.h` `.cc` |
| Container icon model | `brave/browser/ui/containers/container_model.h` `.cc` |
| Chromium navigator overlay | `brave/chromium_src/chrome/browser/ui/navigator/browser_navigator.cc` |
| Container tab restore | `brave/chromium_src/chrome/browser/ui/browser_tabrestore.cc` |

## Shields / ad blocking

| Concern | Path |
| --- | --- |
| Adblock service | `brave/components/brave_shields/core/browser/ad_block_service.h` `.cc` |
| Catalog / DAT gates | `brave/components/brave_shields/core/browser/ad_block_component_service_manager.h` `.cc` |
| Custom list subscriptions | `brave/components/brave_shields/core/browser/ad_block_subscription_service_manager.h` `.cc` |
| Subscription downloads | `brave/components/brave_shields/core/browser/ad_block_subscription_download_manager.cc` |
| Default resources | `brave/components/brave_shields/core/browser/ad_block_default_resource_provider.h` `.cc` |
| Shield pref names | `brave/components/brave_shields/core/common/pref_names.h` |
| Fallback list/resource constants | `brave/components/brave_shields/core/common/brave_shield_constants.h` |
| Tab Shields attach | `brave/browser/brave_tab_helpers.cc`, `brave/browser/brave_tab_features.cc` |

## Optional features / P3A / GN

| Concern | Path |
| --- | --- |
| Wallet flag | `brave/components/brave_wallet/common/buildflags/buildflags.gni` |
| Rewards flag | `brave/components/brave_rewards/core/buildflags/buildflags.gni` |
| VPN flags | `brave/components/brave_vpn/common/buildflags/buildflags.gni` |
| News flag | `brave/components/brave_news/common/buildflags/buildflags.gni` |
| Talk flag | `brave/components/brave_talk/buildflags/buildflags.gni` |
| Tor flag | `brave/components/tor/buildflags/buildflags.gni` |
| AI Chat flag | `brave/components/ai_chat/core/common/buildflags/buildflags.gni` |
| Stats updater flag | `brave/browser/brave_stats/buildflags.gni` |
| Origin branding flag | `brave/components/brave_origin/buildflags/buildflags.gni` |
| P3A component | `brave/components/p3a/` |
| P3A pref | `brave/components/p3a/pref_names.h` (`kP3AEnabled`) |
| P3A policy | `brave/components/policy/resources/templates/policy_definitions/BraveSoftware/BraveP3AEnabled.yaml` |
| Current GN args | `out/Component/args.gn` and `out/Component/args_generated.gni` |

## Preserve

| Path | Why |
| --- | --- |
| `brave/build/commands/lib/repositories.ts` | Uncommitted local diff as of 2026-12-26 |

## Adblock without a services key (D24)

- `components/brave_shields/core/browser/ad_block_default_resource_provider.cc`
  — merges bundled uBlock resources with the fallback file.
- `components/brave_shields/core/browser/ad_block_subscription_service_manager.cc`
  — default filter lists and fallback download.
- `script/ninja_generate_ubo_resources.mjs`,
  `components/third_party/adblock/ubo_resources/` — bundled resources.

## Canvas web panel header (D25)

- `browser/ui/views/frame/split_view/web_panel_header_view.{h,cc}`
- `brave_contents_container_view.cc` (places it),
  `brave_multi_contents_view.cc` (`SetCanvasVisible`: on/off, panel top inset).

## Canvas context menu (D26)

- `browser/ui/webui/brave_canvas/brave_canvas_context_menu.{h,cc}`
- `components/brave_canvas/resources/brave_canvas.tsx` (`openMenu`, rename
  field), `model.ts` (`tidy`), `common/brave_canvas.mojom`.
