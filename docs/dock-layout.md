# DockLayout

`XmDockLayout` is an additive WP-33 edge-and-center application-shell layout
manager built on `XmManager` and Xt `Constraint`.  It docks children on the
`TOP`, `BOTTOM`, `LEADING`, `TRAILING`, and `CENTER` regions with explicit
corner-precedence and center-conflict policies, RTL mirroring, and
deterministic constrained-space handling.

<!-- gallery-demo-tabs: begin -->
## Component demo

Captured gallery example and its corresponding source excerpt.

::: tabs
== Demo

![xmDockLayoutWidgetClass demo](gallery-screenshots/xm-docklayoutwidgetclass.png)

== Source

Actual gallery excerpt: class = xmDockLayoutWidgetClass.
The host supplies parent, name, callback and client_data.
Shared factory locals: Widget example; XmString label = NULL.
The shared factory frees label, attaches callbacks and sizes the preview.
Helpers and the complete factory are in gallery_examples.c.

<<< @/demos/programs/ckmotif-gallery/gallery_examples.c#L1092-L1136

[Complete demo source](../demos/programs/ckmotif-gallery/gallery_examples.c) · [Public header](../lib/Xm/DockLayout.h)

:::
<!-- gallery-demo-tabs: end -->

## Regions, corner precedence, and edge/center conflict policy

Manager resources:

- `XmNspacing`: gap between docked regions and stacked edge children (default
  `6`, participating in appearance density profiles).
- `XmNmarginWidth`, `XmNmarginHeight`: outer horizontal and vertical padding
  (default `0`).
- `XmNdockCornerPolicy`:
  - `XmDOCK_CORNER_HORIZONTAL_FIRST` (default): `TOP` and `BOTTOM` span full
    width first; `LEADING` and `TRAILING` occupy the height between them.
  - `XmDOCK_CORNER_VERTICAL_FIRST`: `LEADING` and `TRAILING` span full height
    first; `TOP` and `BOTTOM` span between them.
  - `XmDOCK_CORNER_CHILD_ORDER`: each edge child claims its edge sequentially
    from the remaining inner rectangle in composite child order.
- `XmNdockCenterPolicy`: explicit resolution when multiple visible children
  declare `XmDOCK_AREA_CENTER`:
  - `XmDOCK_CENTER_LAST_WINS` (default): the last visible center child occupies
    the center region; earlier conflicting center children are hidden cleanly.
  - `XmDOCK_CENTER_FIRST_WINS`: the first visible center child occupies the
    center region; later conflicting center children are hidden cleanly.
  - `XmDOCK_CENTER_STACK`: all visible center children share the center region
    stacked vertically with `XmNspacing` gap and zero overlap.
- `XmNdockMinCenterWidth`, `XmNdockMinCenterHeight` (default `48`): minimum
  center reservation protected against edge panes when space is constrained.

Per-child constraint resources:

- `XmNdockArea`: `XmDOCK_AREA_CENTER` (default), `TOP`, `BOTTOM`, `LEADING`, or
  `TRAILING`.  Multiple children on the same edge stack sequentially inward.
- `XmNdockVisible`: Boolean (default `True`).
- `XmNdockMinWidth`, `XmNdockMinHeight`, `XmNdockMaxWidth`, `XmNdockMaxHeight`:
  optional pixel bounds.

Constrained-space policy: when the container cannot fit all edge panes plus the
minimum center reservation and gaps, edge panes compress proportionally down to
their declared minimum floors, gaps compress toward `0`, and finally remaining
allocations scale proportionally down to `1px` so no panes overlap or escape
container bounds.

## RTL, accessibility, and testing

- Under `XmNlayoutDirection = XmRIGHT_TO_LEFT`, `XmDOCK_AREA_LEADING` docks on
  the physical right edge and `XmDOCK_AREA_TRAILING` docks on the physical left
  edge.
- `XmDockLayoutGetActiveCenter` reports the winning visible center child.
- `Accessible.c` exposes `XmDockLayout` as `XmACCESSIBLE_PANEL` (`"Dock
  layout"`).
- `tests/automated/run-dock-layout.py` (`tests/automated/check-dock-layout.c`)
  verifies all 5 dock regions, multiple panels on the same edge, all three
  corner policies, all three center conflict policies, constrained-space edge
  vs center reservation, RTL mirroring, dynamic area switching and child
  mutation, focus order, accessibility, appearance/DPI reflow, and
  callback-triggered destruction under both hardened and ASan+UBSan builds.
