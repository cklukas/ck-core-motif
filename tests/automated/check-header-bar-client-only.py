#!/usr/bin/env python3
"""Verify XmHeaderBar stays strictly client-area and never mutates WM decorations."""
from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
SRC = (ROOT / "lib/Xm/HeaderBar.c").read_text(encoding="utf-8")
HDR = (ROOT / "lib/Xm/HeaderBar.h").read_text(encoding="utf-8")

FORBIDDEN = (
    "_MOTIF_WM_HINTS",
    "mwmDecorations",
    "mwmFunctions",
    "XmNmwmDecorations",
    "XmNmwmFunctions",
    "overrideRedirect",
    "XmNoverrideRedirect",
    "_NET_WM_MOVERESIZE",
    "XChangeProperty",
)
for name, text in (("HeaderBar.c", SRC), ("HeaderBar.h", HDR)):
    for token in FORBIDDEN:
        if token in text:
            print(f"FAIL {name}: forbidden WM/shell decoration symbol {token!r}", file=sys.stderr)
            sys.exit(1)

for required in ("GetTitleString", "GetSubtitleString", "synthetic_resources",
                 "XmeRedisplayGadgets", "XmCreatePopupMenu", "XtAllocateGC"):
    if required not in SRC:
        print(f"FAIL HeaderBar.c: missing expected contract {required}", file=sys.stderr)
        sys.exit(1)

print("PASS XmHeaderBar is strictly client-area and never modifies WM decorations")
