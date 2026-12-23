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

Short, clear labels only. No taglines, subtitles, or filler text.

## Settings hygiene

Register new settings keys in `runtime/src/ui/settings_table.tsv` and run:

```bash
python3 tools/settings_table.py --check
```

## CI note

GitHub Actions is disabled on this fork. Build and smoke-test locally before merging sync or feature PRs.