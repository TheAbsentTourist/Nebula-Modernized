#!/usr/bin/env python3
"""Three-way merge helper for v2.1.0 port: merge-file then stage if clean."""
from __future__ import annotations

import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
SKIP = {
    "native/include/nebula_game_api.h",
    "README.md",
    ".github/workflows/website.yml",
}
BINARY_SUFFIX = {
    ".png",
    ".profdata",
    ".jpg",
    ".jpeg",
    ".webp",
    ".ico",
    ".bin",
}


def run(*args: str, check: bool = True) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        args,
        cwd=REPO,
        text=True,
        capture_output=True,
        check=check,
    )


def main() -> int:
    base = run("git", "merge-base", "main", "v2.1.0").stdout.strip()
    conflicts = [
        line.strip()
        for line in run("git", "diff", "--name-only", "--diff-filter=U").stdout.splitlines()
        if line.strip()
    ]
    merged_ok: list[str] = []
    still_conflict: list[str] = []
    failed: list[str] = []

    tmp = REPO / "build" / "merge_tmp"
    tmp.mkdir(parents=True, exist_ok=True)

    for rel in conflicts:
        if rel in SKIP or rel.startswith("website/"):
            continue
        if any(rel.endswith(s) for s in BINARY_SUFFIX):
            run("git", "checkout", "--theirs", "--", rel)
            run("git", "add", rel)
            merged_ok.append(rel)
            continue
        path = REPO / rel
        ours_f = tmp / "ours"
        base_f = tmp / "base"
        theirs_f = tmp / "theirs"
        for stage, out in ((2, ours_f), (1, base_f), (3, theirs_f)):
            blob = subprocess.run(
                ["git", "show", f":{stage}:{rel}"],
                cwd=REPO,
                capture_output=True,
                check=False,
            )
            if blob.returncode != 0:
                failed.append(rel)
                break
            out.write_bytes(blob.stdout)
        else:
            out_path = tmp / "merged"
            proc = subprocess.run(
                [
                    "git",
                    "merge-file",
                    "-p",
                    str(ours_f),
                    str(base_f),
                    str(theirs_f),
                ],
                cwd=REPO,
                capture_output=True,
                check=False,
            )
            merged_text = proc.stdout.decode("utf-8", errors="replace")
            if proc.returncode == 0 and "<<<<<<<" not in merged_text:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(merged_text, encoding="utf-8")
                run("git", "add", rel)
                merged_ok.append(rel)
            else:
                if proc.returncode == 0:
                    path.write_text(merged_text, encoding="utf-8")
                still_conflict.append(rel)

    print(f"base={base}")
    print(f"merge-file clean: {len(merged_ok)}")
    print(f"still conflicted: {len(still_conflict)}")
    print(f"failed to read stages: {len(failed)}")
    if still_conflict:
        print("--- still need hand merge ---")
        for r in still_conflict:
            print(r)
    return 0


if __name__ == "__main__":
    sys.exit(main())