# Checkout snapshot

Verified on 2026-12-26 in this workspace. Re-check git/version/build files
before relying on these values after a sync, rebase, or rebuild.
Source Control ignore config was added later the same day.

## Identity

| Item | Verified value |
| --- | --- |
| Workspace | `D:\workspace\ninjabrowser` |
| Workspace git | Not a git repository |
| Platform | Windows x64 |
| Chromium | `src/`, detached HEAD `160.0.8195.60` (`c63758ea9983d2ff472db32bdb71892d3cae06c5`) |
| Chrome VERSION file | `MAJOR=160 MINOR=1 BUILD=104 PATCH=0` |
| brave-core / ninjabrowser tree | `src/brave/`, branch `master`, commit `9a58a237017df1f837278ca759fe3163c1c59891` |
| Brave package.json version | `1.104.19` |
| GitHub ninjabrowser | https://github.com/qlam699/ninjabrowser (`master` = `0343066c519`) |
| GitHub origin / brave-core fork | https://github.com/qlam699/brave-core (`master` = `9a58a237017`) |
| Remotes in `src/brave` | `origin` → `https://github.com/qlam699/brave-core.git`; `ninjabrowser` → `https://github.com/qlam699/ninjabrowser.git` |
| gclient | Chromium `src` + `src/brave`, `target_os = ["windows"]` |
| Build dir | `src/out/Component` |
| Build type | component, `is_debug=false`, `is_official_build=false`, `brave_channel="development"`, `target_cpu="x64"`, `target_os="win"` |
| Binary | `src/out/Component/brave.exe` exists (mtime 2026-12-26 17:54). `chrome.dll` mtime 2026-12-26 23:22 after the overlay-resize rebuild. |
| Toolchain | `gn` / `ninja` / `autoninja` live in `src/third_party/depot_tools` |

## Git / dirty state

### Workspace root

No `.git`. Agent entry files `AGENTS.md` and `CLAUDE.md` live here.
ninjabrowser notes that should travel with the GitHub repo live in
`src/brave/docs/ninjabrowser/`.

### `src/` Chromium

Detached HEAD. `git status --porcelain` showed **2940** entries
(**2605** modified, **335** untracked). `git status --porcelain -uall`
expands to about **3442** files, which is what Cursor Source Control shows
for `src`. That is the normal brave-core patched Chromium tree. Do not treat
those files as ninjabrowser edits, and do not gitignore them.

Cursor Source Control for this workspace is configured to ignore `src` and
other Chromium nested repos, and to show `src/brave`.

### `src/brave/`

On `master`, tracking `origin/master`. Local `HEAD` is `9a58a237017`.
That commit is on `origin/master` (`qlam699/brave-core`).
`ninjabrowser/master` is still `0343066c519`. Uncommitted ninjabrowser
work as of 2026-12-26 covers the sidebar web-panel enablement, keep-alive,
Shields fallback, overlay layout, overlay resize, and these notes.
`repositories.ts` was not in the dirty list at this refresh.

`git push` from this branch goes to `origin` (`brave-core`), not
`ninjabrowser`. To publish ninjabrowser work:

```bash
git push ninjabrowser master
```

`.grok/` is ignored. Original Brave docs under `src/brave/docs/` must stay
intact. Do not replace `docs/README.md` with ninjabrowser notes.

Original Brave docs under `src/brave/docs/` must stay intact. Do not replace
`docs/README.md` with ninjabrowser notes.

## Build args currently on disk

`src/out/Component/args.gn` imports `args_generated.gni` and has no extra
user args after that import.

Generated args include:

- `is_component_build=true`
- `is_debug=false`
- `brave_channel="development"`
- `target_cpu="x64"`
- `target_os="win"`
- `skip_signing=true`
- `use_remoteexec=false`

Optional Brave feature flags such as wallet/rewards/VPN are **not** overridden
in `args.gn` yet. They currently use Brave defaults.

`sidebar::features::kSidebarWebPanel` is `FEATURE_ENABLED_BY_DEFAULT` for
ninjabrowser as of 2026-12-26.

## What this checkout already is

This is a Brave development checkout, not a from-scratch Chromium fork UI.
Sidebar, vertical tabs, split view, containers, and a website panel already
exist in `src/brave/`. ninjabrowser MVP should adapt those paths.

## Re-verify commands

```bash
git -C "D:/workspace/ninjabrowser/src" rev-parse HEAD
git -C "D:/workspace/ninjabrowser/src" describe --tags --always
git -C "D:/workspace/ninjabrowser/src/brave" status -sb
git -C "D:/workspace/ninjabrowser/src/brave" rev-parse HEAD
git -C "D:/workspace/ninjabrowser/src/brave" remote -v
```
