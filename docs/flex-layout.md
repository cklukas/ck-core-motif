# FlexLayout (and FlowLayout mode)

`XmFlexLayout` is an additive WP-31 bounded flexible and wrapping layout
manager built on `XmManager` and Xt `Constraint`.  It supports single-line
grow/shrink distribution and multi-line wrapping (**FlowLayout** mode) with
deterministic, non-looping Xt geometry negotiation.  It intentionally defines a
compact native Xt/Motif subset rather than browser CSS Flexbox.

<!-- gallery-demo-tabs: begin -->
## Component demo

Captured gallery example and its corresponding source excerpt.

::: tabs
== Demo

![xmFlexLayoutWidgetClass demo](gallery-screenshots/xm-flexlayoutwidgetclass.png)

== Source

Actual gallery excerpt: class = xmFlexLayoutWidgetClass.
The host supplies parent, name, callback and client_data.
Shared factory locals: Widget example; XmString label = NULL.
The shared factory frees label, attaches callbacks and sizes the preview.
Helpers and the complete factory are in gallery_examples.c.

<<< @/demos/programs/ckmotif-gallery/gallery_examples.c#L926-L952

[Complete demo source](../demos/programs/ckmotif-gallery/gallery_examples.c) · [Public header](../lib/Xm/FlexLayout.h)

:::
<!-- gallery-demo-tabs: end -->

## Manager and constraint resources

Manager resources:

- `XmNflexDirection`: `XmFLEX_DIRECTION_ROW` (default),
  `XmFLEX_DIRECTION_ROW_REVERSE`, `XmFLEX_DIRECTION_COLUMN`, or
  `XmFLEX_DIRECTION_COLUMN_REVERSE`.
- `XmNflexWrap`: `XmFLEX_WRAP_NONE` (default single-line),
  `XmFLEX_WRAP_WRAP` (multi-line FlowLayout mode), or
  `XmFLEX_WRAP_WRAP_REVERSE` (multi-line in reversed cross-axis stacking order).
- `XmNflexJustifyContent`: `XmFLEX_JUSTIFY_START` (default),
  `XmFLEX_JUSTIFY_CENTER`, `XmFLEX_JUSTIFY_END`,
  `XmFLEX_JUSTIFY_SPACE_BETWEEN`, `XmFLEX_JUSTIFY_SPACE_AROUND`, or
  `XmFLEX_JUSTIFY_SPACE_EVENLY`.
- `XmNflexAlignItems`: `XmFLEX_ALIGN_STRETCH` (default),
  `XmFLEX_ALIGN_START`, `XmFLEX_ALIGN_CENTER`, or `XmFLEX_ALIGN_END`.
- `XmNflexAlignContent`: multi-line cross-axis distribution
  (`XmFLEX_CONTENT_START` default, `CENTER`, `END`, `SPACE_BETWEEN`,
  `SPACE_AROUND`, `STRETCH`).
- `XmNflexMainGap`, `XmNflexCrossGap`: main-axis and wrapped-line cross-axis
  gaps (default `8`, participating in density profiles).
- `XmNmarginWidth`, `XmNmarginHeight`: outer horizontal and vertical padding
  (default `8`).

Per-child constraint resources:

- `XmNflexGrow`: non-negative integer grow weight (default `0`).
- `XmNflexShrink`: non-negative integer shrink weight (default `1`).  Weighted
  shrinking scales by `shrink * base_main` down to the child's minimum bound.
- `XmNflexBasis`: explicit pixel basis along the main axis (`0` = auto, using
  the child's preferred natural main size).
- `XmNflexAlignSelf`: per-child cross-axis override (`XmFLEX_ALIGN_AUTO`
  inherits `XmNflexAlignItems`).
- `XmNflexMinWidth`, `XmNflexMinHeight`, `XmNflexMaxWidth`,
  `XmNflexMaxHeight`: optional pixel bounds (`0` = unset).
- `XmNflexVisible`: Boolean (default `True`), hiding both widgets and gadgets
  without unmanaging or losing constraint state.

## FlowLayout configuration

FlowLayout is shipped as a documented configuration of `XmFlexLayout` rather
than a duplicate widget class.  `XmCreateFlowLayout(parent, name, args, count)`
constructs an `XmFlexLayout` with default arguments:

- `XmNflexDirection = XmFLEX_DIRECTION_ROW`
- `XmNflexWrap = XmFLEX_WRAP_WRAP`
- `XmNflexAlignItems = XmFLEX_ALIGN_CENTER`

Any caller-supplied `args` override these defaults.  `XmFlexLayoutGetLineCount`
reports the exact number of wrapped lines produced by the latest layout pass.

## Rounding, baseline policy, and differences from CSS Flexbox

To remain deterministic, ABI-safe, and free of private child-record coupling,
`XmFlexLayout` explicitly defines the following contract boundaries:

- **Integer weights and rounding:** `XmNflexGrow` and `XmNflexShrink` are
  non-negative integers (`XmRInt`), avoiding floating-point `XtArgVal`
  portability issues.  Proportional shares use bounded iterative water-filling
  with integer floor division; remaining pixels (`rem`) are assigned `1px` each
  in deterministic child order so allocations always sum exactly to the
  available span with zero subpixel drift.
- **No text baseline alignment (`baseline` unsupported):** `XmFlexLayout` never
  inspects private child font metrics or label records.  Use
  `XmFLEX_ALIGN_CENTER` to visually align controls of differing heights.
- **No CSS syntax parsing:** there are no string shorthand resources (such as
  `"1 0 auto"`), percentages, `calc()`, or multi-pass intrinsic `min-content` /
  `max-content` browser negotiation.
- **No `order` visual reordering:** visual item order stays coupled to
  composite child order (with logical direction and reverse modes), keeping
  Motif keyboard traversal and accessibility tree order predictable.
- **Constrained-space safety:** if `shrink == 0` items or minimum bounds still
  exceed the allocated container size, line gaps compress toward `0` and
  over-constrained items clamp proportionally down to `1px` so children stay
  bounded without relayout loops.

## RTL, geometry negotiation, and accessibility

- Under `XmNlayoutDirection = XmRIGHT_TO_LEFT`, `ROW` lays out right-to-left
  (`START` = right, `END` = left), `ROW_REVERSE` mirrors to left-to-right, and
  `COLUMN` cross-axis start/end and wrapped columns mirror horizontally.
- `QueryGeometry` honors proposed `CWWidth` / `CWHeight` when wrapping so
  height-for-width negotiation settles in a single bounded pass.
- `Accessible.c` exposes `XmFlexLayout` as `XmACCESSIBLE_PANEL` (`"Flow
  layout"` when wrapping is enabled, `"Flex layout"` otherwise).

## Testing

`tests/automated/run-flex-layout.py` (`tests/automated/check-flex-layout.c`)
and `tests/automated/check-flex-layout-contract.py` test mixed fixed/flexible
grow and shrink with caps/mins, `XmNflexBasis`, wrapping thresholds and
`XmCreateFlowLayout`, `WRAP_REVERSE`, `alignContent`, `ROW_REVERSE` and
`COLUMN` directions, RTL mirroring, `QueryGeometry` height-for-width,
`GeometryManager` (`XtCWQueryOnly` and live), dynamic child mutation, resize
storms, keyboard focus order, accessibility, appearance/density/DPI reflow,
and callback-triggered destruction under both hardened and ASan+UBSan builds.
