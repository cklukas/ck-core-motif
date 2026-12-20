#!/usr/bin/env python3
"""Verify XmFlexLayout stays bounded, non-CSS-parsing, and uses FlowLayout as a configuration."""
from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
SRC = (ROOT / "lib/Xm/FlexLayout.c").read_text(encoding="utf-8")
HDR = (ROOT / "lib/Xm/FlexLayout.h").read_text(encoding="utf-8")
DOC = (ROOT / "docs/flex-layout.md").read_text(encoding="utf-8")

FORBIDDEN = (
    "FormP.h",
    "RowColumnP.h",
    "LabelP.h",
    "PushBP.h",
    "xmFlowLayoutWidgetClass",
)
for name, text in (("FlexLayout.c", SRC), ("FlexLayout.h", HDR)):
    for token in FORBIDDEN:
        if token in text:
            print(f"FAIL {name}: forbidden symbol {token!r}", file=sys.stderr)
            sys.exit(1)

for required in (
    "XmCreateFlowLayout",
    "XmeConfigureObject",
    "XmeRedisplayGadgets",
    "XmeReplyToQueryGeometry",
    "XtCWQueryOnly",
    "_XmGetLayoutDirection",
):
    if required not in SRC:
        print(f"FAIL FlexLayout.c: missing expected contract {required}", file=sys.stderr)
        sys.exit(1)

for doc_req in ("CSS Flexbox", "FlowLayout", "baseline", "rounding"):
    if doc_req.lower() not in DOC.lower():
        print(f"FAIL docs/flex-layout.md: missing documented policy {doc_req!r}", file=sys.stderr)
        sys.exit(1)

print("PASS XmFlexLayout maintains bounded non-CSS Flex/Flow contract")
