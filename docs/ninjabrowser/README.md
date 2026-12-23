# ninjabrowser docs

These notes exist so a later agent can understand this checkout without
re-indexing Chromium/Brave. They record **verified facts from this workspace**,
not generic Brave knowledge.

If a later checkout, rebase, or Chromium upgrade changes a path, class, pref,
or flag, re-verify that item in source and update the matching doc. Do not
trust these notes over the current tree.

Keep these files in `src/brave/docs/ninjabrowser/`. Do not overwrite
`src/brave/docs/README.md` or other original Brave docs.

## Index

| File | Use when you need |
| --- | --- |
| [`CHECKOUT.md`](CHECKOUT.md) | Workspace layout, versions, git state, dirty files |
| [`ARCHITECTURE.md`](ARCHITECTURE.md) | Browser window, sidebar, tabs, web panel, containers, toolbar |
| [`FILE_MAP.md`](FILE_MAP.md) | Exact files to open for a given concern |
| [`TASKS.md`](TASKS.md) | MVP phases, status, next action |
| [`DECISIONS.md`](DECISIONS.md) | Confirmed choices and still-open questions |
| [`BUILD.md`](BUILD.md) | depot_tools PATH, GN args, build, launch, tests |

## Related upstream docs

Read these only when the current task needs them:

- `src/brave/.claude/CLAUDE.md` — Brave Core agent conventions
- `src/brave/docs/README.md` — Brave documentation index
- `src/brave/docs/best_practices.md` — Brave coding/security/Nala practices
- `src/brave/docs/plaster.md` — Chromium patching

## Maintenance

After any ninjabrowser implementation step:

1. Update `TASKS.md` status and the date.
2. Update `ARCHITECTURE.md` / `FILE_MAP.md` if ownership or file paths changed.
3. Record new product choices in `DECISIONS.md`.
4. Record new GN args or commands in `BUILD.md`.
