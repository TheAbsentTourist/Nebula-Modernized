# Nebula-Modernized — agent rules

Working tree: fork of [keepvaibin/nebula](https://github.com/keepvaibin/nebula). Follow these rules on every change.

## Isolate fork changes

Put Nebula-Modernized-only behavior in dedicated modules (e.g. `Nebula*`, `modernized_*`). Touch upstream files only for small hooks. Keep upstream diffs minimal to reduce merge pain.

## Sync upstream via merge branches

Never rebase or force-push `main`. Pull `keepvaibin/nebula` (`upstream/main`) on a `sync/upstream-YYYYMMDD` branch, resolve conflicts, verify builds, then open a PR into `main`. Use `tools/sync_upstream.sh` (see `docs/upstream-sync.md`).

## Keep upstream branding removed (PR #8)

On modify/delete conflicts for paths removed in PR #8 (`51bbe40a3`, tip `ba52e5f83`), keep them deleted (`git rm`). Do not restore upstream logos, the marketing `website/` tree, installer Nebula artwork, or upstream download links. Full path list: `docs/upstream-sync.md`.

## Preserve attribution and license notices

Keep GPL-3.0 §5(a) modification notices, credits, and non-affiliation statements intact in `README.md` and `THIRD-PARTY-NOTICES.md`.

## UI copy

Short, clear labels only. No taglines, subtitles, filler, or redundant descriptions—omit text that isn't needed.

## Coding practices

**Do not hard-code values that can change or break.** Derive state, flags, limits, counts, paths, and defaults from the real source of truth (settings, runtime APIs, game bridge) instead of assuming constants. Pass real runtime flags (e.g. `holds_player`, `menu_inject`) rather than hard-coding `true`.

**Verify boundary contracts, types, and units.** Read the exact header or struct definition before converting across APIs, host↔game bridges, or ports (e.g. float `[-1, 1]` vs int16 `[-32767, 32767]`).

**Keep host↔game ABI in sync.** When modifying structs shared between host EXEs and `smg_game*.dll` (`NebulaOrbitGameBridge`, `NebulaHostServices`, etc.), keep all conversion paths matched, bump `NEBULA_GAME_API_VERSION` on layout changes, and rebuild host and game binaries together.

**Compiler strictness (MSVC `/W4 /WX`, Clang `-Werror`).** Use explicit casts only when the value range is verified. Avoid implicit narrowing (e.g. `uint32_t` → `uint8_t`). Remove unused helpers and variables.

**Minimal, scoped diffs and reuse.** Prefer existing helpers and patterns over duplicating logic. Keep edits scoped to the task (also helps upstream merges). Do not add dead code or speculative fallbacks.

**Verify what you change.** Run relevant tests and checks before opening a PR (e.g. `python3 tools/settings_table.py --check` when touching settings; unit tests where they exist). In the PR summary, state what was built or tested and what was not.

## Settings hygiene

Register new settings keys in `runtime/src/ui/settings_table.tsv` and run:

```bash
python3 tools/settings_table.py --check
```

## CI note

GitHub Actions is disabled on this fork. Build and smoke-test locally before merging sync or feature PRs.