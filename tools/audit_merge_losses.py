#!/usr/bin/env python3
"""Heuristic: lines with identifiers in upstream v2.1.0 or fork main but missing from HEAD."""
from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
UP = "v2.1.0"
FORK = "main"
IDENT = re.compile(r"[A-Za-z_][A-Za-z0-9_]{4,}")

EXTS = {".h", ".hpp", ".cpp", ".cc", ".mm", ".c", ".rs", ".cmake", ".inc", ".tsv", ".hlsli", ".hlsl"}


def changed_both() -> set[str]:
    mb = subprocess.check_output(["git", "merge-base", FORK, UP], cwd=ROOT, text=True).strip()
    fork = set(subprocess.check_output(["git", "diff", "--name-only", mb, FORK], cwd=ROOT, text=True).splitlines())
    up = set(subprocess.check_output(["git", "diff", "--name-only", mb, UP], cwd=ROOT, text=True).splitlines())
    return fork & up


def show(rev: str, path: str) -> str | None:
    try:
        return subprocess.check_output(["git", "show", f"{rev}:{path}"], cwd=ROOT, stderr=subprocess.DEVNULL).decode(
            "utf-8", errors="replace"
        )
    except subprocess.CalledProcessError:
        return None


def sig_lines(text: str) -> set[str]:
    out: set[str] = set()
    for line in text.splitlines():
        s = line.strip()
        if not s or s.startswith("//") or s.startswith("/*") or s.startswith("*"):
            continue
        if IDENT.search(s):
            out.add(s)
    return out


def main() -> int:
    paths = sorted(p for p in changed_both() if any(p.endswith(e) for e in EXTS) and not p.startswith("third_party/"))
    total = 0
    hot: list[tuple[int, str, str, list[str]]] = []
    for path in paths:
        head_path = ROOT / path
        if not head_path.is_file():
            continue
        head = head_path.read_text(encoding="utf-8", errors="replace")
        head_s = sig_lines(head)
        for label, rev in (("upstream", UP), ("fork", FORK)):
            parent = show(rev, path)
            if parent is None:
                continue
            missing = sig_lines(parent) - head_s
            if len(missing) < 5:
                continue
            hot.append((len(missing), path, label, sorted(missing)[:8]))
            total += len(missing)
    hot.sort(reverse=True)
    print(f"Scanned {len(paths)} paths touched on both sides since merge-base.\n")
    for count, path, label, sample in hot[:40]:
        print(f"{path} ({label}): ~{count} signature lines missing; e.g.:")
        for line in sample:
            print(f"  - {line[:110]}")
    print(f"\nTotal missing signature lines (overcounted): {total}")
    return 0


if __name__ == "__main__":
    sys.exit(main())