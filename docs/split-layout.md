# SplitLayout

`XmSplitLayout` is an additive WP-33 modern two-pane split manager built on
`XmManager` and Xt `Constraint`.  It provides a pointer-draggable and
keyboard-operable focusable divider, per-pane minimum/maximum and collapse
constraints, configurable resize policies, RTL mirroring, appearance/DPI
integration, and accessibility value/action support—while keeping classic
`XmPanedWindow` completely untouched.

<!-- gallery-demo-tabs: begin -->
## Component demo

Captured gallery example and its corresponding source excerpt.

::: tabs
== Demo

![xmSplitLayoutWidgetClass demo](gallery-screenshots/xm-splitlayoutwidgetclass.png)

== Source

Actual gallery excerpt: class = xmSplitLayoutWidgetClass.
The host supplies parent, name, callback and client_data.
Shared factory locals: Widget example; XmString label = NULL.
The shared factory frees label, attaches callbacks and sizes the preview.
Helpers and the complete factory are in gallery_examples.c.

<<< @/demos/programs/ckmotif-gallery/gallery_examples.c#L1058-L1088

[Complete demo source](../demos/programs/ckmotif-gallery/gallery_examples.c) · [Public header](../lib/Xm/SplitLayout.h)

:::
<!-- gallery-demo-tabs: end -->

## Comparison with `XmPanedWindow`

| Aspect | `XmPanedWindow` (unchanged) | `XmSplitLayout` (WP-33 additive) |
| --- | --- | --- |
| Scope | Multi-pane classic Motif sash container | Focused two-pane modern split with one interactive divider |
| Divider model | Classic small corner `XmSash` handle + separator | Full-span themed, focusable divider with double-arrow cursor & grip |
| Keyboard control | Legacy sash bindings | Focusable Tab-stop with arrows, Shift+arrow fine step, PageUp/PageDown, Home/End, Space/Return reset |
| Resize policy | Legacy pane constraint negotiation | Explicit `PROPORTIONAL`, `KEEP_FIRST`, or `KEEP_SECOND` |
| Compatibility | ABI 9 & behavior preserved unchanged | Opt-in additive class |

## Manager, constraint resources, and keyboard/pointer behavior

Manager resources:

- `XmNorientation`: `XmHORIZONTAL` (default side-by-side) or `XmVERTICAL`
  (top-over-bottom).
- `XmNsplitDividerThickness`: divider thickness in pixels (default `8`,
  density-aware and DPI-scaled).
- `XmNsplitPosition`: explicit leading-pane pixel size (`0` derives from
  `XmNsplitRatio`).
- `XmNsplitRatio`: integer permille (`0`..`1000`, default `500`). Under
  `XmSPLIT_RESIZE_PROPORTIONAL`, temporary narrow resizes that clamp
  `XmNsplitPosition` to pane min/max limits preserve the pre-clamp
  `XmNsplitRatio` so widening the container restores the original proportion.
- `XmNsplitResizePolicy`: `XmSPLIT_RESIZE_PROPORTIONAL` (default),
  `XmSPLIT_RESIZE_KEEP_FIRST`, or `XmSPLIT_RESIZE_KEEP_SECOND`.
- `XmNsplitKeyboardStep`: pixel step for arrow keys (default `16`; `Shift`
  uses `step / 4`, `PageUp`/`PageDown` use `step * 4`).
- `XmNsplitLiveResize`: Boolean (default `True`) updating panes live during
  pointer drag.
- `XmNsplitPositionChangedCallback`, `XmNsplitDragCallback`: emit
  `XmSplitLayoutCallbackStruct` safely via `_XmCallCallbacksUntilDestroyed`.

Per-pane constraint resources (applied to the first two managed user children;
additional user children are hidden deterministically):

- `XmNsplitPaneMinSize` (default `48`), `XmNsplitPaneMaxSize` (default `0`,
  unbounded): enforced during drag, keyboard stepping, programmatic updates,
  and container resize (scaling proportionally if container is smaller than
  `min0 + min1 + divider`).
- `XmNsplitPaneCollapsible` (default `False`), `XmNsplitPaneCollapsed` (default
  `False`): collapsing a pane hides it cleanly while keeping the divider
  operable.

## RTL, accessibility, and testing

- Under `XmNlayoutDirection = XmRIGHT_TO_LEFT` in `XmHORIZONTAL` mode, the
  leading pane sits on the right, the trailing pane on the left, and visual
  pointer drags / Left & Right arrow keys move the divider naturally in
  physical screen direction (moving left widens the right-side leading pane).
- `Accessible.c` exposes `XmSplitLayout` as `XmACCESSIBLE_PANEL` with value
  range `0..1000` and exposes its internal divider (`XmSplitLayoutGetDivider`)
  as a focusable `XmACCESSIBLE_SLIDER` supporting `set_value` and
  `increment`/`decrement` actions.
- `tests/automated/run-split-layout.py`
  (`tests/automated/check-split-layout.c`) verifies pointer dragging, keyboard
  arrow/Shift/Page/Home/End/Return operation, min/max/collapsible pane
  constraints, all three resize policies (including pre-clamp `XmNsplitRatio`
  preservation across temporary narrow resizes), RTL mirroring, appearance/DPI
  reflow, accessibility value/actions plus a live D-Bus AT-SPI observer check
  for `PropertyChange:accessible-value` on `XmSplitLayoutGetDivider`,
  callback-triggered destruction, and an unchanged `XmPanedWindow` control
  fixture under both hardened and ASan+UBSan builds.
