#!/usr/bin/env python3
"""Verify XmLabeledScale stays strictly on public XmScale APIs (no ScaleP.h)."""
from __future__ import annotations

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
SRC = (ROOT / "lib/Xm/LabeledScale.c").read_text(encoding="utf-8")
HDR = (ROOT / "lib/Xm/LabeledScale.h").read_text(encoding="utf-8")
PHDR = (ROOT / "lib/Xm/LabeledScaleP.h").read_text(encoding="utf-8")
PRIVATE_RE = re.compile(r"(?<![A-Za-z0-9_])(?:ScaleP\.h|XmScaleWidget|XmScaleRec)\b")

for name, text in (("LabeledScale.c", SRC), ("LabeledScale.h", HDR), ("LabeledScaleP.h", PHDR)):
    if PRIVATE_RE.search(text):
        print(f"FAIL {name}: references private XmScale records", file=sys.stderr)
        sys.exit(1)

for required in ("<Xm/Scale.h>", "xmScaleWidgetClass", "XmScaleGetValue",
                 "XmNvalueChangedCallback", "XmNdragCallback",
                 "XmNlabelString", "GetLabelString", "synthetic_resources"):
    if required not in SRC:
        print(f"FAIL LabeledScale.c: missing required public contract {required}", file=sys.stderr)
        sys.exit(1)

print("PASS XmLabeledScale uses public XmScale APIs only")
