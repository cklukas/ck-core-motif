#!/usr/bin/env python3
"""Verify XmGridLayout uses typed C track specs without CSS parsing or child-name inference."""
from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
SRC = (ROOT / "lib/Xm/GridLayout.c").read_text(encoding="utf-8")
HDR = (ROOT / "lib/Xm/GridLayout.h").read_text(encoding="utf-8")

FORBIDDEN = (
    "FormP.h",
    "RowColumnP.h",
    "LabelP.h",
    "XtName(",
    "grid-template",
)
for name, text in (("GridLayout.c", SRC), ("GridLayout.h", HDR)):
    for token in FORBIDDEN:
        if token in text:
            print(f"FAIL {name}: forbidden symbol {token!r}", file=sys.stderr)
            sys.exit(1)

for required in (
    "XmGRID_MAX_TRACKS",
    "XmGridLayoutSetColumnTracks",
    "XmGridLayoutSetRowTracks",
    "XmGridLayoutGetChildPlacement",
    "XmeConfigureObject",
    "XmeRedisplayGadgets",
    "XtCWQueryOnly",
    "_XmGetLayoutDirection",
):
    if required not in SRC:
        print(f"FAIL GridLayout.c: missing expected contract {required}", file=sys.stderr)
        sys.exit(1)

print("PASS XmGridLayout maintains typed non-CSS track contract")
