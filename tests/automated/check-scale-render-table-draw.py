#!/usr/bin/env python3
"""Ensure XmScale's non-Xft value path measures and draws render-table text."""

from pathlib import Path

source = (Path(__file__).parents[2] / "lib/Xm/Scale.c").read_text()
show_start = source.index("static void \nShowValue(")
show_end = source.index("static void \nCalcScrollBarData(", show_start)
show_value = source[show_start:show_end]

guard_token = "if (sw->scale.font_struct == NULL && sw->scale.font_list == NULL)"
if guard_token not in show_value:
    raise SystemExit("XmScale render-table entry guard missing: " + guard_token)
guard_pos = show_value.index(guard_token)

measure_start = show_value.index("#else\n    XmString value_str =")
if guard_pos >= measure_start:
    raise SystemExit("XmScale render-table entry guard must precede measurement")
measure_end = show_value.index("#endif", measure_start)
measure = show_value[measure_start:measure_end]

measure_required = (
    "XmString value_str = sw->scale.font_list ? XmStringCreateLocalized(buffer) : NULL;",
    "if (sw->scale.font_struct != NULL)",
    "memset(&width_return, 0, sizeof(width_return));",
    "if (value_str != NULL)",
    "XmStringExtent(sw->scale.font_list, value_str, &str_w, &str_h);",
    "if (sw->scale.font_struct == NULL || (int)str_w > width)",
    "width_return.lbearing = 0;",
    "width_return.rbearing = width > SHRT_MAX ? SHRT_MAX : (short)width;",
    "if (sw->scale.font_struct == NULL || (int)str_h > height)",
)
missing = [item for item in measure_required if item not in measure]
if missing:
    raise SystemExit("XmScale render-table measure contract missing: " + ", ".join(missing))

size_w_token = "sw->scale.show_value_width = width;"
size_h_token = "sw->scale.show_value_height = height;"
for token in (size_w_token, size_h_token):
    if token not in show_value[measure_end:]:
        raise SystemExit("XmScale render-table size store missing after measurement: " + token)
size_pos = max(
    show_value.index(size_w_token, measure_end),
    show_value.index(size_h_token, measure_end),
)

place_x_token = "ScaleBoundedPosition((int64_t)x + width_return.lbearing)"
place_y_token = "ScaleBoundedPosition((int64_t)y - height + 1)"
for token in (place_x_token, place_y_token):
    if token not in show_value[size_pos:]:
        raise SystemExit("XmScale non-Xft value placement missing after size store: " + token)
place_pos = max(
    show_value.index(place_x_token, size_pos),
    show_value.index(place_y_token, size_pos),
)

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
