#!/usr/bin/env python3
"""Ensure XmScale's non-Xft value path measures and draws render-table text."""

from pathlib import Path

source = (Path(__file__).parents[2] / "lib/Xm/Scale.c").read_text()
show_start = source.index("static void \nShowValue(")
show_end = source.index("static void \nCalcScrollBarData(", show_start)
show_value = source[show_start:show_end]

guard_missing = [
    item
    for item in (
        "if (sw->scale.font_struct == NULL && sw->scale.font_list == NULL)",
    )
    if item not in show_value
]
if guard_missing:
    raise SystemExit("XmScale render-table entry guard missing: " + ", ".join(guard_missing))

measure_start = show_value.index("#else\n    XmString value_str =")
measure_end = show_value.index("#endif", measure_start)
measure = show_value[measure_start:measure_end]

measure_required = (
    "XmString value_str = sw->scale.font_list ? XmStringCreateLocalized(buffer) : NULL;",
    "if (sw->scale.font_struct != NULL)",
    "if (value_str != NULL)",
    "XmStringExtent(sw->scale.font_list, value_str, &str_w, &str_h);",
    "if (sw->scale.font_struct == NULL || (int)str_w > width)",
    "if (sw->scale.font_struct == NULL || (int)str_h > height)",
)
missing = [item for item in measure_required if item not in measure]
if missing:
    raise SystemExit("XmScale render-table measure contract missing: " + ", ".join(missing))

place_pos = show_value.index("sw->scale.show_value_x =")
if measure_end > place_pos:
    raise SystemExit("XmScale render-table measurement must precede show_value_x placement")

draw_start = show_value.index("#else\n    /* Keep the legacy XFontStruct metrics", place_pos)
draw_end = show_value.index("#endif\n}", draw_start)
draw = show_value[draw_start:draw_end]

draw_required = (
    "if (value_str != NULL)",
    "XmStringDraw(XtDisplay(sw), XtWindow(sw), sw->scale.font_list",
    "sw->scale.show_value_x, sw->scale.show_value_y",
    "XmStringFree(value_str);",
    "else if (sw->scale.font_struct != NULL)",
    "XDrawImageString(XtDisplay(sw), XtWindow(sw)",
)
missing = [item for item in draw_required if item not in draw]
if missing:
    raise SystemExit("XmScale render-table draw contract missing: " + ", ".join(missing))

print("PASS XmScale value labels measure and draw through render tables when available")
