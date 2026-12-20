# GridLayout

`XmGridLayout` is an additive WP-32 explicit rows-and-columns layout manager
built on `XmManager` and Xt `Constraint`.  It targets dense forms, inspector
panels, and multi-track dashboards with typed C track definitions and public
child placement constraints—without altering `XmForm` attachment semantics,
parsing CSS Grid strings, or inferring placement from child widget names.

<!-- gallery-demo-tabs: begin -->
## Component demo

Captured gallery example and its corresponding source excerpt.

::: tabs
== Demo

![xmGridLayoutWidgetClass demo](gallery-screenshots/xm-gridlayoutwidgetclass.png)

== Source

Actual gallery excerpt: class = xmGridLayoutWidgetClass.
The host supplies parent, name, callback and client_data.
Shared factory locals: Widget example; XmString label = NULL.
The shared factory frees label, attaches callbacks and sizes the preview.
Helpers and the complete factory are in gallery_examples.c.

<<< @/demos/programs/ckmotif-gallery/gallery_examples.c#L960-L1013

[Complete demo source](../demos/programs/ckmotif-gallery/gallery_examples.c) · [Public header](../lib/Xm/GridLayout.h)

:::
<!-- gallery-demo-tabs: end -->

## Track model and manager resources

Tracks are configured through typed `XmGridTrackSpec` arrays via
`XmGridLayoutSetColumnTracks` and `XmGridLayoutSetRowTracks` (no CSS string
syntax):

- `XmGRID_TRACK_AUTO`: sizes to the natural preferred content of its cells
  (respecting `min_size` / `max_size`; an empty `AUTO` track occupies
  `min_size`, defaulting to `0`).
- `XmGRID_TRACK_FIXED`: fixed pixel track (`value` pixels, clamped to
  `[min_size, max_size]`; an empty `FIXED` track preserves its pixel size).
- `XmGRID_TRACK_FLEX`: flexible weight track (`value` >= `1`, default weight
  `1`) that starts from its intrinsic/minimum floor and shares surplus space via
  bounded water-filling with deterministic pixel-remainder rounding.

Manager resources:

- `XmNgridColumns` (`int`, default `2`, clamped `[1, XmGRID_MAX_TRACKS]`):
  minimum explicit column count.
- `XmNgridRows` (`int`, default `0`, clamped `[0, XmGRID_MAX_TRACKS]`): minimum
  explicit row count (`0` grows implicitly from placed children).
- `XmNgridColumnGap`, `XmNgridRowGap`: inter-column and inter-row gaps (default
  `8`, participating in appearance density profiles).
- `XmNgridAutoFlow`: `XmGRID_AUTO_FLOW_ROW` (default) or
  `XmGRID_AUTO_FLOW_COLUMN`.
- `XmNgridHomogeneousColumns`, `XmNgridHomogeneousRows`: equalize track sizes
  along columns or rows.
- `XmNmarginWidth`, `XmNmarginHeight`: outer horizontal and vertical padding
  (default `8`).

## Child placement, spanning, validation, and failure behavior

Per-child constraint resources:

- `XmNgridRow`, `XmNgridColumn`: 0-based track index or `XmGRID_AUTO` (`-1`,
  default).
- `XmNgridRowSpan`, `XmNgridColumnSpan`: positive integer spans (default `1`).
- `XmNgridHorizontalAlignment`, `XmNgridVerticalAlignment`:
  `XmGRID_ALIGN_STRETCH` (default), `START`, `CENTER`, or `END`.
- `XmNgridVisible`: Boolean (default `True`) hiding widgets and gadgets cleanly.
- `XmNgridMinWidth`, `XmNgridMinHeight`, `XmNgridMaxWidth`,
  `XmNgridMaxHeight`: optional pixel bounds.

Deterministic constraint validation and failure policy:

- **Invalid indices and spans:** negative indices (`< 0`) normalize to
  `XmGRID_AUTO`; spans `< 1` normalize to `1`; all track counts and resolved
  placements are bounded by `XmGRID_MAX_TRACKS` (`256`) to prevent unbounded
  allocation from malformed constraints.
- **Deterministic placement phases:** (1) explicitly placed children
  (`row >= 0` and `column >= 0`) occupy their declared rectangles first
  (explicit overlapping coordinates are permitted deterministically in
  composite order without failing or hanging); (2) partially explicit children
  scan along their free axis for the first unoccupied span; (3) fully
  auto-placed children scan in `XmNgridAutoFlow` order for the first free
  rectangle, clamping auto-placed spans to the explicit flow-track count.
- **Over-constrained containers:** when allocated space is smaller than the sum
  of tracks and gaps, `XmGridLayout` shrinks deterministically in five bounded
  stages: `FLEX` tracks down to `min_size`, `AUTO` tracks down to `min_size`,
  `FIXED` tracks down to `min_size`, gaps down to `0`, and finally non-empty
  tracks down to `1px`.
- `XmGridLayoutGetChildPlacement` reports each visible child's resolved
  `(row, column, row_span, column_span)`.

## RTL, geometry negotiation, and accessibility

- Under `XmNlayoutDirection = XmRIGHT_TO_LEFT`, column `0` begins at the right
  edge and advances leftward, spanning cells occupy their mirrored physical
  span, and `START`/`END` horizontal alignment mirrors within every cell.
- `QueryGeometry`, `GeometryManager` (`XtCWQueryOnly` and live),
  `ConstraintSetValues`, `ChangeManaged`, and `Resize` share a single pure
  solver without inspecting private child records.
- `Accessible.c` exposes `XmGridLayout` as `XmACCESSIBLE_PANEL` (`"Grid
  layout"`, describing its resolved row-by-column dimensions).

## Testing

`tests/automated/run-grid-layout.py` (`tests/automated/check-grid-layout.c`)
and `tests/automated/check-grid-layout-contract.py` cover explicit tracks
(`FIXED`, `AUTO`, `FLEX` with min/max), empty tracks, row/column spanning,
row/column auto-placement, invalid/huge constraint clamping, over-constrained
shrink stages, RTL mirroring, dynamic child mutation, resize storms, focus
order, accessibility, appearance/density/DPI reflow, callback-triggered
destruction, and an unchanged `XmForm` control fixture under both hardened and
ASan+UBSan builds.
