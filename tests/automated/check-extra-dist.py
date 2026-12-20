#!/usr/bin/env python3
"""Check that every Makefile.am EXTRA_DIST entry exists and stays portable."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]


def audit_makefile(makefile: Path) -> list[str]:
    errors: list[str] = []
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
        if stripped.startswith("EXTRA_DIST"):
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
        for token in body.split():
            if token.startswith("#"):
                break
            if token.startswith("$") or token.endswith(")"):
                continue
            if "*" in token or "?" in token:
                errors.append(f"{rel}:{lineno}: wildcard token {token!r} in EXTRA_DIST")
                continue
            if not (parent / token).exists():
                errors.append(f"{rel}:{lineno}: missing EXTRA_DIST path {token!r}")
        if not cont:
            in_extra_dist = False
    return errors


def main() -> int:
    errors: list[str] = []
    for makefile in sorted(ROOT.rglob("Makefile.am")):
        errors.extend(audit_makefile(makefile))

    wml_make = (ROOT / "tools/wml/Makefile.am").read_text(encoding="utf-8")
    if "wmluiltok.l" not in wml_make.split("EXTRA_DIST = ", 1)[1].split("\n", 1)[0]:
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
