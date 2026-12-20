#!/usr/bin/env python3
"""Verify WP-33 Overlay/Split/Dock layouts stay additive and never alter PanedWindow/Form/RowColumn."""
from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
FILES = {
    "OverlayLayout.c": (ROOT / "lib/Xm/OverlayLayout.c").read_text(encoding="utf-8"),
    "SplitLayout.c": (ROOT / "lib/Xm/SplitLayout.c").read_text(encoding="utf-8"),
    "DockLayout.c": (ROOT / "lib/Xm/DockLayout.c").read_text(encoding="utf-8"),
}

FORBIDDEN = ("FormP.h", "RowColumnP.h", "PanedWP.h", "SashP.h", "LabelP.h")
for name, text in FILES.items():
    for token in FORBIDDEN:
        if token in text:
            print(f"FAIL {name}: forbidden legacy/private dependency {token!r}", file=sys.stderr)
            sys.exit(1)

for req in ("XRestackWindows", "ShapeInput", "XmOverlayLayoutHitTest", "sort_z_order"):
    if req not in FILES["OverlayLayout.c"]:
        print(f"FAIL OverlayLayout.c: missing contract {req}", file=sys.stderr)
        sys.exit(1)

for req in ("_XmCallCallbacksUntilDestroyed", "SplitDividerKey", "SplitDividerDrag",
            "XC_sb_h_double_arrow", "XC_sb_v_double_arrow", "XmSplitLayoutGetDivider"):
    if req not in FILES["SplitLayout.c"]:
        print(f"FAIL SplitLayout.c: missing contract {req}", file=sys.stderr)
        sys.exit(1)

for req in ("XmDOCK_CORNER_HORIZONTAL_FIRST", "XmDOCK_CORNER_VERTICAL_FIRST",
            "XmDOCK_CORNER_CHILD_ORDER", "XmDOCK_CENTER_LAST_WINS",
            "XmDOCK_CENTER_FIRST_WINS", "XmDOCK_CENTER_STACK",
            "XmDockLayoutGetActiveCenter"):
    if req not in FILES["DockLayout.c"]:
        print(f"FAIL DockLayout.c: missing contract {req}", file=sys.stderr)
        sys.exit(1)

print("PASS WP-33 Overlay/Split/Dock layouts maintain additive isolated contracts")
