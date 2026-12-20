#!/usr/bin/env python3
"""Verify WP-25/WP-28 lazy/virtualized providers preserve ABI 9 widget record layout."""
from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
TV_P = (ROOT / "lib" / "Xm" / "TreeViewP.h").read_text(encoding="utf-8")
DG_P = (ROOT / "lib" / "Xm" / "DataGridP.h").read_text(encoding="utf-8")
TV_C = (ROOT / "lib" / "Xm" / "TreeView.c").read_text(encoding="utf-8")
DG_C = (ROOT / "lib" / "Xm" / "DataGrid.c").read_text(encoding="utf-8")
ELIST = (ROOT / "lib" / "Xm" / "libXm.elist").read_text(encoding="utf-8")

errors: list[str] = []

for forbidden in ("LazyProvider", "fetch_children", "TreeViewLazyState", "visible_rows_cache"):
    if forbidden in TV_P:
        errors.append(f"TreeViewP.h must not embed {forbidden!r} (ABI 9 preservation)")

for forbidden in ("VirtualProvider", "get_cell_text", "get_row_id", "commit_cell"):
    if forbidden in DG_P:
        errors.append(f"DataGridP.h must not embed {forbidden!r} (ABI 9 preservation)")

if "tv_free_lazy_state(widget);" not in TV_C:
    errors.append("TreeView.c Destroy must release side-table state via tv_free_lazy_state")
if "dg_free_scroll_state(widget);" not in DG_C:
    errors.append("DataGrid.c Destroy must release side-table state via dg_free_scroll_state")

required_exports = [
    "XmTreeViewSetLazyProvider",
    "XmTreeViewIsLazy",
    "XmTreeViewInvalidateNode",
    "XmTreeViewReloadNode",
    "XmTreeViewIsNodeLoaded",
    "XmTreeViewGetVisibleRowCount",
    "XmDataGridSetVirtualModel",
    "XmDataGridIsVirtual",
    "XmDataGridSetVirtualRowCount",
    "XmDataGridInvalidateRows",
    "XmDataGridSetSelectedIndices",
    "XmDataGridGetSelectedIndices",
]
for sym in required_exports:
    if f"public {sym}" not in ELIST:
        errors.append(f"libXm.elist missing export: public {sym}")

if errors:
    for err in errors:
        print(f"FAIL {err}", file=sys.stderr)
    raise SystemExit(1)

print("PASS WP-25/WP-28 lazy and virtualized providers preserve ABI 9 widget layouts")
