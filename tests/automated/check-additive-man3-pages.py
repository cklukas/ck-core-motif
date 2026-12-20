#!/usr/bin/env python3
"""Verify all 46 CK Core Motif ABI 9 additive widgets and layout managers have
valid, installed man3 manual pages in doc/man/man3/."""
from __future__ import annotations

from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
MAN3 = ROOT / "doc" / "man" / "man3"
MAKEFILE_AM = (MAN3 / "Makefile.am").read_text(encoding="utf-8")

ADDITIVE_WIDGETS = (
    "AutoSuggestBox", "Avatar", "Badge", "BreadcrumbBar", "Calendar",
    "Chip", "ColorPicker", "CommandPalette", "DataGrid", "DatePicker",
    "Disclosure", "Divider", "DockLayout", "DropHighlight", "EmptyState",
    "FlexLayout", "Flyout", "FormSection", "GridLayout", "HeaderBar",
    "IconLabel", "InfoBar", "LabeledScale", "Link", "NumberBox",
    "OverlayLayout", "ProgressBar", "ProgressRing", "Prompt", "RatingControl",
    "RowActions", "SearchBox", "SegmentedControl", "Sidebar", "Skeleton",
    "Spinner", "SplitLayout", "StackLayout", "StatusBar", "Stepper",
    "TeachingTip", "TimePicker", "Toast", "ToggleSwitch", "Toolbar", "TreeView",
)

mandoc = shutil.which("mandoc")

for widget in ADDITIVE_WIDGETS:
    page = MAN3 / f"Xm{widget}.3"
    assert page.is_file(), f"missing man3 page: {page}"
    assert f"Xm{widget}.3" in MAKEFILE_AM, f"{page.name} missing from doc/man/man3/Makefile.am"
    text = page.read_text(encoding="utf-8")
    assert text.startswith(f".TH Xm{widget} 3 "), f"{page.name} missing .TH header"
    assert ".SH NAME\n" in text, f"{page.name} missing .SH NAME"
    assert ".SH SYNOPSIS\n" in text, f"{page.name} missing .SH SYNOPSIS"
    assert f"#include <Xm/{widget}.h>" in text, f"{page.name} missing header include"
    assert ".SH DESCRIPTION\n" in text, f"{page.name} missing .SH DESCRIPTION"
    assert ".SH SEE ALSO\n" in text, f"{page.name} missing .SH SEE ALSO"
    if mandoc:
        res = subprocess.run([mandoc, "-Tlint", "-Wwarning", str(page)],
                             capture_output=True, text=True)
        assert res.returncode == 0, f"mandoc lint failed for {page.name}:\n{res.stdout}{res.stderr}"

print(f"PASS additive man3 pages: {len(ADDITIVE_WIDGETS)} pages verified" +
      (" (mandoc -Tlint clean)" if mandoc else ""))
