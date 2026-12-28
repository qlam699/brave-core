# Build and launch

Commands below match this Windows checkout. Re-check
`src/brave/docs/ninjabrowser/CHECKOUT.md` if the output directory or channel
changes.

## PATH

`gn` and `ninja` are in depot_tools, not necessarily on the session PATH.

Use `src/brave/vendor/depot_tools`. On 2026-12-28 `autoninja` from
`src/third_party/depot_tools` failed with `python3_bin_reldir.txt not found`.
For a direct `autoninja` call also set `DEPOT_TOOLS_WIN_TOOLCHAIN=0`.

PowerShell:

```powershell
$env:PATH = "D:\workspace\ninjabrowser\src\brave\vendor\depot_tools;$env:PATH"
```

bash:

```bash
export PATH="/d/workspace/ninjabrowser/src/brave/vendor/depot_tools:$PATH"
```

## Incremental Brave build

From `src/brave`:

```powershell
$env:PATH = "D:\workspace\ninjabrowser\src\brave\vendor\depot_tools;$env:PATH"
cd D:\workspace\ninjabrowser\src\brave
pnpm run build
pnpm run start
```

Direct launch of the existing binary:

```powershell
D:\workspace\ninjabrowser\src\out\Component\brave.exe
```

`pnpm run start` is the Brave wrapper around launching the built browser.
The website-panel open path, the keep-alive/extension change, the
unofficial Shields list fallback, the overlay panel layout, overlay
resize, the flush dark-blue panel edge, hiding the panel tab from the
main strip, the sidebar audio badge, Phase 6 stored item containers, and
the sidebar container badge were built with `pnpm run build` from `src/brave`.
The latest rebuild succeeded (`chrome.dll` mtime 2026-12-27 18:09).
`unit_tests.exe` and `brave_browser_tests.exe` were still absent
afterwards, so those tests were not run. After changing a plaster file
under `rewrite/`, run `vpython3 tools/cr/plaster.py apply <yaml>` before
the rebuild so the Chromium sources and patches update.

`pnpm run build` is incremental. It still touches `chromium_src` overrides,
updates branding, and regenerates Ninja files before compiling. After GN is
already generated, a C++-only edit can use the shorter loop:

```bash
export PATH="/d/workspace/ninjabrowser/src/brave/vendor/depot_tools:$PATH"
autoninja -C "D:/workspace/ninjabrowser/src/out/Component" brave
D:/workspace/ninjabrowser/src/out/Component/brave.exe
```

Close the running browser before rebuilding on Windows. Use `pnpm run build`
again after `BUILD.gn`, `args.gn`, or `chromium_src` changes.

## GN args

User-editable file: `src/out/Component/args.gn`.

Keep the existing `import("//out/Component/args_generated.gni")` line.
Put ninjabrowser overrides **after** that import.

Do not delete feature directories to turn a Brave feature off. Use the
official flags listed in `ARCHITECTURE.md`.

Do **not** set `is_brave_origin_branded=true` for ninjabrowser.

P3A: no verified compile-out GN arg yet. Pref `brave.p3a.enabled` and policy
`BraveP3AEnabled` exist. Confirm a supported disable path before changing
P3A.

Active ninjabrowser overrides in `src/out/Component/args.gn` (keeping AI Chat & Sync):

```
enable_brave_wallet = false
enable_brave_rewards = false
enable_brave_vpn_v1 = false
enable_brave_vpn_v2 = false
enable_brave_news = false
enable_brave_talk = false
enable_tor = false
enable_brave_stats_updater = false
```

Only add a flag after confirming it is a real `declare_args()` in this
checkout. Regenerating GN is required after args change. Note: modifying
`brave/base/compile_overridden_features.inc` forces a wide rebuild across
Chromium/Blink (~21k targets) because `base/feature_internal.h` includes it.

## Tests

Narrowest relevant tests after sidebar / web-panel work:

- `brave/browser/ui/sidebar/web_panel_browsertest.cc`
- `brave/browser/ui/sidebar/sidebar_browsertest.cc`
- `brave/browser/ui/sidebar/web_panel_interactive_ui_tests.cc`
- `brave/components/sidebar/browser/sidebar_service_unittest.cc`

Use Brave's test wrapper from `src/brave` (`pnpm run test -- ...`) after
confirming the exact target name in this checkout. Do not claim a test
passed unless it was run.

## Format

Brave format helper:

```powershell
cd D:\workspace\ninjabrowser\src\brave
pnpm run format
```

Prefer formatting only the files you changed if a full format would touch
unrelated Brave/Chromium files.

## Do not

- Delete `src/out/` or caches unless the user explicitly asks.
- Run `gclient sync` / rebase unless the user asks.
- Overwrite `brave/build/commands/lib/repositories.ts`.
