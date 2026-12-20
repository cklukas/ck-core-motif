# StackLayout

`XmStackLayout` is an additive WP-30 horizontal/vertical stacking manager built
on `XmManager` and Xt `Constraint`.  It handles single-axis stacking, gaps,
outer padding, main- and cross-axis alignment (including single-child
centering), logical visibility, surplus expansion, constrained-space shrinking,
and right-to-left mirroring without altering `XmRowColumn` or `XmForm` defaults
or semantics.

<!-- gallery-demo-tabs: begin -->
## Component demo

Captured gallery example and its corresponding source excerpt.

::: tabs
== Demo

![xmStackLayoutWidgetClass demo](gallery-screenshots/xm-stacklayoutwidgetclass.png)

== Source

Actual gallery excerpt: class = xmStackLayoutWidgetClass.
The host supplies parent, name, callback and client_data.
Shared factory locals: Widget example; XmString label = NULL.
The shared factory frees label, attaches callbacks and sizes the preview.
Helpers and the complete factory are in gallery_examples.c.

<<< @/demos/programs/ckmotif-gallery/gallery_examples.c#L875-L922

[Complete demo source](../demos/programs/ckmotif-gallery/gallery_examples.c) · [Public header](../lib/Xm/StackLayout.h)

:::
<!-- gallery-demo-tabs: end -->

## Manager and constraint resources

`XmStackLayout` reuses standard Motif geometry resources where semantics match
and defines focused additive resources for stacking policy:

- `XmNorientation`: `XmVERTICAL` (default) or `XmHORIZONTAL`.
- `XmNspacing`: gap between adjacent visible managed children (default `8`,
  participating in appearance density profiles).
- `XmNmarginWidth`, `XmNmarginHeight`: outer horizontal and vertical padding
  inside the manager shadow (default `8`).
- `XmNstackMainAlignment`: main-axis distribution of remaining surplus space:
  `XmSTACK_ALIGN_START` (default), `XmSTACK_ALIGN_CENTER`, `XmSTACK_ALIGN_END`,
  `XmSTACK_ALIGN_SPACE_BETWEEN`, `XmSTACK_ALIGN_SPACE_AROUND`, or
  `XmSTACK_ALIGN_SPACE_EVENLY`.
- `XmNstackCrossAlignment`: default cross-axis alignment for children:
  `XmSTACK_CROSS_STRETCH` (default), `XmSTACK_CROSS_START`,
  `XmSTACK_CROSS_CENTER`, or `XmSTACK_CROSS_END`.
- `XmNstackHomogeneous`: Boolean (default `False`).  When `True`, visible
  children share an equal main-axis allocation (bounded by per-child min/max).
- `XmNstackOverflowPolicy`: deterministic behavior when allocated space is
  smaller than natural content size:
  - `XmSTACK_OVERFLOW_SHRINK` (default): proportionally shrinks children down
    to their minimum constraints, then compresses gaps toward `0`, then
    proportionally reduces floors toward `1px` so children remain bounded and
    non-overlapping.
  - `XmSTACK_OVERFLOW_CLIP`: preserves constrained natural child sizes and
    advances deterministically from logical start without mutating sibling sizes.

Per-child constraint resources:

- `XmNstackVisible`: Boolean (default `True`).  When `False`, the child is
  excluded from space and gap calculations, unmapped (windowed widgets) or moved
  offscreen (gadgets), and skipped by keyboard focus traversal without needing
  to unmanage or lose constraint state.
- `XmNstackExpand` (Boolean, default `False`) and `XmNstackWeight` (`int`,
  default `0`): children with `weight > 0` or `expand == True` (effective weight
  `1`) receive surplus main-axis space proportionally using iterative
  water-filling that respects `XmNstackMaxWidth`/`XmNstackMaxHeight` and
  distributes integer division remainders deterministically in child order.
- `XmNstackCrossAlignment`: per-child override (`XmSTACK_CROSS_INHERIT` by
  default).
- `XmNstackMinWidth`, `XmNstackMinHeight`, `XmNstackMaxWidth`,
  `XmNstackMaxHeight`: optional per-child pixel bounds (`0` means unset).

### Single-child centering (no separate CentreLayout)

Placing one child inside `XmStackLayout` with
`XmNstackMainAlignment = XmSTACK_ALIGN_CENTER` and
`XmNstackCrossAlignment = XmSTACK_CROSS_CENTER` provides complete horizontal and
vertical centering without adding a separate `CentreLayout` class.

## RTL, focus traversal, Xt geometry, and accessibility

- Setting `XmNlayoutDirection = XmRIGHT_TO_LEFT` mirrors horizontal stacking so
  child `0` begins at the right edge (`START` = right, `END` = left), and
  mirrors vertical cross-axis `START`/`END` alignment accordingly.
- `XmStackLayout` uses standard `XmManager` keyboard traversal across visible
  managed children in composite order and never inspects private child records.
- `QueryGeometry`, `GeometryManager` (including `XtCWQueryOnly`),
  `ChangeManaged`, `Resize`, and `ConstraintSetValues` share a pure
  side-effect-free solver with bounded parent geometry negotiation so nested
  stacks settle deterministically without relayout loops.
- `Accessible.c` exposes `XmStackLayout` as `XmACCESSIBLE_PANEL` (`"Stack
  layout"` default name and orientation description), while child controls
  remain ordinary accessible children.

## Testing

`tests/automated/run-stack-layout.py` (`tests/automated/check-stack-layout.c`)
and `tests/automated/check-stack-layout-contract.py` verify horizontal/vertical
stacking, single-child centering, surplus/weighted expansion, constrained-space
shrinking and clipping, logical visibility for widgets and gadgets, nested
stacks, RTL mirroring, explicit child sizes and `XtQueryGeometry`/`GeometryManager`
negotiation, dynamic insertion/removal, keyboard focus traversal, accessibility,
appearance/DPI reflow, callback-triggered destruction reentrancy, and unchanged
`XmRowColumn` control geometry under both hardened and ASan+UBSan builds.
