#!/usr/bin/env bash
# Merge upstream/main into a dated sync branch (never modifies main directly).
set -euo pipefail

UPSTREAM_URL="https://github.com/keepvaibin/nebula.git"
UPSTREAM_REMOTE="upstream"
UPSTREAM_BRANCH="main"
# PR #8 remove-upstream-branding: deleted paths (6645ad08f..ba52e5f83)
PR8_MERGE_BASE="6645ad08f"
PR8_BRANCH_TIP="ba52e5f83"

usage() {
  cat <<'EOF'
Usage: sync_upstream.sh [OPTIONS]

Create sync/upstream-YYYYMMDD from origin/main and merge upstream/main,
or preview the merge without changing the working tree.

Options:
  --dry-run           Fetch upstream and report commits/conflicts only
  --branch NAME       Sync branch name (default: sync/upstream-YYYYMMDD)
  -h, --help          Show this help

Safety:
  - Refuses a dirty working tree or unresolved merge/rebase
  - Ensures remote "upstream" -> keepvaibin/nebula with push URL "no_push"
  - Never pushes to any remote
EOF
}

log() { printf '%s\n' "$*"; }
err() { printf 'sync_upstream.sh: %s\n' "$*" >&2; }

require_git() {
  git rev-parse --git-dir >/dev/null 2>&1 || {
    err "not inside a git repository"
    exit 1
  }
}

working_tree_clean() {
  if ! git diff-index --quiet HEAD -- 2>/dev/null; then
    return 1
  fi
  [[ -z "$(git status --porcelain)" ]]
}

ensure_no_in_progress_operation() {
  if [[ -d "$(git rev-parse --git-path rebase-merge)" ]] ||
    [[ -d "$(git rev-parse --git-path rebase-apply)" ]] ||
    [[ -f "$(git rev-parse --git-path MERGE_HEAD)" ]]; then
    err "merge or rebase in progress; finish or abort it first"
    exit 1
  fi
}

ensure_upstream_remote() {
  local url push_url
  if git remote | grep -qx "$UPSTREAM_REMOTE"; then
    url="$(git remote get-url "$UPSTREAM_REMOTE")"
    if [[ "$url" != "$UPSTREAM_URL" && "$url" != "${UPSTREAM_URL%.git}" &&
      "$url" != git@github.com:keepvaibin/nebula.git &&
      "$url" != git@github.com:keepvaibin/nebula &&
      "$url" != *github.com/keepvaibin/nebula* ]]; then
      err "remote $UPSTREAM_REMOTE URL must point at keepvaibin/nebula (got: $url)"
      err "fix with: git remote set-url $UPSTREAM_REMOTE $UPSTREAM_URL"
      exit 1
    fi
  else
    log "adding remote $UPSTREAM_REMOTE -> $UPSTREAM_URL"
    git remote add "$UPSTREAM_REMOTE" "$UPSTREAM_URL"
  fi
  push_url="$(git remote get-url --push "$UPSTREAM_REMOTE" 2>/dev/null || true)"
  if [[ "$push_url" != "no_push" ]]; then
    log "setting push URL for $UPSTREAM_REMOTE to no_push"
    git remote set-url --push "$UPSTREAM_REMOTE" no_push
  fi
}

pr8_deleted_paths() {
  git diff --diff-filter=D --name-only "$PR8_MERGE_BASE" "$PR8_BRANCH_TIP" 2>/dev/null || true
}

path_in_pr8_deleted() {
  local path="$1" del
  while IFS= read -r del; do
    [[ -z "$del" ]] && continue
    if [[ "$path" == "$del" ]]; then
      return 0
    fi
  done < <(pr8_deleted_paths)
  return 1
}

print_pr8_conflict_hints() {
  local -a paths=()
  if (($# > 0)); then
    paths=("$@")
  else
    while IFS= read -r line; do
      [[ "$line" =~ ^UU\  ]] || continue
      paths+=("${line#UU }")
    done < <(git status --porcelain 2>/dev/null || true)
  fi
  local flagged=0 p
  for p in "${paths[@]}"; do
    if path_in_pr8_deleted "$p"; then
      if ((flagged == 0)); then
        log ""
        log "PR #8 branding/website paths in conflict — keep deleted:"
        flagged=1
      fi
      log "  git rm -- $p"
    fi
  done
  if ((flagged == 1)); then
    log "(see docs/upstream-sync.md for the full deleted-path list)"
  fi
}

commits_upstream_ahead() {
  git rev-list --count "$1..$UPSTREAM_REMOTE/$UPSTREAM_BRANCH" 2>/dev/null || echo 0
}

dry_run_preview() {
  local base_ref="$1"
  local ahead
  ahead="$(commits_upstream_ahead "$base_ref")"
  log "Base ref: $base_ref"
  log "Commits on $UPSTREAM_REMOTE/$UPSTREAM_BRANCH not in $base_ref: $ahead"
  if [[ "$ahead" == "0" ]]; then
    log "Nothing to merge from upstream."
    return 0
  fi
  log ""
  log "Upstream commits:"
  git log --oneline "$base_ref..$UPSTREAM_REMOTE/$UPSTREAM_BRANCH" | sed 's/^/  /'
  log ""

  local mb tree_out
  mb="$(git merge-base "$base_ref" "$UPSTREAM_REMOTE/$UPSTREAM_BRANCH")"
  tree_out="$(git merge-tree "$mb" "$base_ref" "$UPSTREAM_REMOTE/$UPSTREAM_BRANCH" 2>/dev/null || true)"

  if [[ -z "$tree_out" ]]; then
    log "merge-tree produced no output (fast-forward or clean merge expected)."
    return 0
  fi

  if grep -q '^<<<<<<<\|^CONFLICT\|changed in both' <<<"$tree_out"; then
    log "merge-tree indicates possible conflicts (review before merging)."
  else
    log "merge-tree: no conflict markers reported."
  fi

  log ""
  log "Files changed on upstream since base (overlap with PR #8 deletions):"
  local overlap=0 f
  while IFS= read -r f; do
    [[ -z "$f" ]] && continue
    if path_in_pr8_deleted "$f"; then
      log "  [PR #8 keep deleted] $f"
      overlap=1
    fi
  done < <(git diff --name-only "$base_ref" "$UPSTREAM_REMOTE/$UPSTREAM_BRANCH" 2>/dev/null || true)
  if [[ "$overlap" == "0" ]]; then
    log "  (none)"
  fi
}

main() {
  local dry_run=0
  local sync_branch=""
  local date_stamp
  date_stamp="$(date -u +%Y%m%d)"

  while (($# > 0)); do
    case "$1" in
      --dry-run) dry_run=1 ;;
      --branch)
        shift
        [[ $# -gt 0 ]] || {
          err "--branch requires a name"
          exit 1
        }
        sync_branch="$1"
        ;;
      -h | --help)
        usage
        exit 0
        ;;
      *)
        err "unknown option: $1"
        usage >&2
        exit 1
        ;;
    esac
    shift
  done

  require_git
  ensure_no_in_progress_operation

  if ! working_tree_clean; then
    err "working tree is dirty; commit or stash changes first"
    exit 1
  fi

  ensure_upstream_remote

  log "fetching $UPSTREAM_REMOTE $UPSTREAM_BRANCH ..."
  git fetch "$UPSTREAM_REMOTE" "$UPSTREAM_BRANCH"

  local base_ref="origin/main"
  if ! git rev-parse --verify "$base_ref" >/dev/null 2>&1; then
    base_ref="main"
  fi
  if ! git rev-parse --verify "$base_ref" >/dev/null 2>&1; then
    err "could not find origin/main or main"
    exit 1
  fi

  [[ -n "$sync_branch" ]] || sync_branch="sync/upstream-${date_stamp}"

  if ((dry_run == 1)); then
    dry_run_preview "$base_ref"
    exit 0
  fi

  if git show-ref --verify --quiet "refs/heads/$sync_branch"; then
    err "branch $sync_branch already exists"
    exit 1
  fi

  log "creating branch $sync_branch from $base_ref"
  git checkout -b "$sync_branch" "$base_ref"

  log "merging $UPSTREAM_REMOTE/$UPSTREAM_BRANCH (--no-commit --no-ff) ..."
  if git merge --no-commit --no-ff "$UPSTREAM_REMOTE/$UPSTREAM_BRANCH"; then
    log "merge completed cleanly (staged; not committed)."
  else
    log "merge stopped with conflicts."
    print_pr8_conflict_hints
    log ""
    log "Resolve conflicts, then: git commit"
    log "To abort: git merge --abort && git checkout main"
    exit 2
  fi

  print_pr8_conflict_hints
  log ""
  log "Next: resolve if needed, build, commit, push branch, open PR to main."
}

main "$@"