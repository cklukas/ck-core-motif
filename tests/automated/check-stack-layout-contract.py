#!/usr/bin/env python3
"""Verify XmStackLayout stays strictly additive and never inspects private child records."""
from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
SRC = (ROOT / "lib/Xm/StackLayout.c").read_text(encoding="utf-8")
HDR = (ROOT / "lib/Xm/StackLayout.h").read_text(encoding="utf-8")

FORBIDDEN = (
    "FormP.h",
    "RowColumnP.h",
    "PanedWP.h",
    "LabelP.h",
    "LabelGP.h",
    "PushBP.h",
    "PushBGP.h",
    "TextFP.h",
    "XmLabelWidget",
    "XmFormWidget",
    "XmRowColumnWidget",
)
for name, text in (("StackLayout.c", SRC), ("StackLayout.h", HDR)):
    for token in FORBIDDEN:
        if token in text:
            print(f"FAIL {name}: forbidden private child record dependency {token!r}", file=sys.stderr)
            sys.exit(1)

for required in (
    "XmeConfigureObject",
    "XmeRedisplayGadgets",
    "XmeReplyToQueryGeometry",
    "synthetic_resources",
    "constraint_synthetic_resources",
    "XtCWQueryOnly",
    "_XmGetLayoutDirection",
):
    if required not in SRC:
        print(f"FAIL StackLayout.c: missing expected contract {required}", file=sys.stderr)
        sys.exit(1)

print("PASS XmStackLayout maintains additive public-only layout contract")
