#!/usr/bin/env python3
"""Check that every Makefile.am EXTRA_DIST entry exists and stays portable."""
from __future__ import annotations
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
EXTRA_DIST_RE = re.compile(r"^EXTRA_DIST\s*\+?=")


def load_tracked_paths() -> tuple[set[str], set[str]] | None:
    if not (ROOT / ".git").exists():
        return None
    try:
        out = subprocess.check_output(
            ["git", "-C", str(ROOT), "ls-files"], text=True
        )
    except (OSError, subprocess.CalledProcessError):
        return None
    files = set(out.splitlines())
    dirs: set[str] = set()
    for rel in files:
        parent = Path(rel).parent
        while str(parent) not in ("", "."):
            dirs.add(parent.as_posix())
            parent = parent.parent
    return files, dirs


def entry_exists(
    parent: Path, token: str, tracked: tuple[set[str], set[str]] | None
) -> bool:
    norm_path = Path(os.path.normpath(str(parent / token)))
    try:
        rel_path = norm_path.relative_to(ROOT).as_posix()
    except ValueError:
        return False
    # Autotools-generated dist files created by autoreconf / configure from
    # tracked templates (e.g. Makefile.in from Makefile.am, foo from foo.in).
    if norm_path.name == "Makefile.in":
        am = norm_path.with_name("Makefile.am").relative_to(ROOT).as_posix()
        return am in tracked[0] if tracked is not None else norm_path.with_name("Makefile.am").exists()
    template = rel_path + ".in"
    if tracked is not None:
        files, dirs = tracked
        return rel_path in files or rel_path in dirs or template in files
    return norm_path.exists() or Path(str(norm_path) + ".in").exists()


def audit_makefile(
    makefile: Path, tracked: tuple[set[str], set[str]] | None
) -> tuple[list[str], list[str]]:
    errors: list[str] = []
    tokens: list[str] = []
    parent = makefile.parent
    rel = makefile.relative_to(ROOT)
    lines = makefile.read_text(encoding="utf-8").splitlines()
    in_extra_dist = False
    for lineno, line in enumerate(lines, 1):
        stripped = line.strip()
        if stripped.startswith("#"):
            if in_extra_dist and not line.rstrip().endswith("\\"):
                in_extra_dist = False
            continue
        if EXTRA_DIST_RE.match(stripped):
            in_extra_dist = True
            rhs = line.split("=", 1)[1]
        elif in_extra_dist:
            rhs = line
        else:
            continue
        cont = rhs.rstrip().endswith("\\")
        body = rhs.rstrip()[:-1] if cont else rhs
        if "$(wildcard" in body:
            errors.append(f"{rel}:{lineno}: non-portable $(wildcard ...) in EXTRA_DIST")
        if "$(shell" in body:
            errors.append(f"{rel}:{lineno}: non-portable $(shell ...) in EXTRA_DIST")
        for token in body.split():
            if token.startswith("#"):
                break
            if token.startswith("$") or token.endswith(")"):
                continue
            if "*" in token or "?" in token:
                errors.append(f"{rel}:{lineno}: wildcard token {token!r} in EXTRA_DIST")
                continue
            tokens.append(token)
            if not entry_exists(parent, token, tracked):
                errors.append(f"{rel}:{lineno}: missing EXTRA_DIST path {token!r}")
        if not cont:
            in_extra_dist = False
    return errors, tokens


def main() -> int:
    tracked = load_tracked_paths()
    errors: list[str] = []
    wml_tokens: list[str] = []
    wml_makefile = ROOT / "tools/wml/Makefile.am"
    for makefile in sorted(ROOT.rglob("Makefile.am")):
        mf_errors, mf_tokens = audit_makefile(makefile, tracked)
        errors.extend(mf_errors)
        if makefile == wml_makefile:
            wml_tokens = mf_tokens

    if "wmluiltok.l" not in wml_tokens:
        errors.append("tools/wml/Makefile.am: wmluiltok.l missing from EXTRA_DIST")

    if errors:
        for err in errors[:50]:
            print(f"FAIL {err}", file=sys.stderr)
        if len(errors) > 50:
            print(f"... and {len(errors) - 50} more", file=sys.stderr)
        return 1
    print("PASS all Makefile.am EXTRA_DIST entries exist and are VPATH-portable")
    return 0


if __name__ == "__main__":
    sys.exit(main())
