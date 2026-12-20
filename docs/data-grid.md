---
nav_exclude: true
---
# XmDataGrid

`XmDataGrid` is the released bounded table control from WP-27.  It copies a
model snapshot supplied through `XmDataGridSetModel`; application-owned row
and column IDs remain opaque and stable, while titles and cell text are copied
into toolkit-owned storage.  The model is limited to 4096 rows and 256
columns.  Invalid models (null IDs, duplicate IDs, missing values, or counts
above those limits) are rejected without replacing the previous snapshot.

The control realizes only the finite visible viewport.  Header and row metrics,
top-row scrolling, and RTL column presentation are resources; wheel events,
keyboard traversal, and `XmDataGridSetTopRow` all clamp to the bounded model.
Home selects the first model row even when the grid has no current selection;
End selects the final model row rather than merely the first row of the final
viewport. The first arrow-key command from an empty selection selects the
first cell instead of skipping past it in the command's direction.
Arrow and paging keysyms work even when the X input event produces no text.
Sorting is request-only: `XmDataGridRequestSort` and header activation emit a
sort callback, but never reorder application data.
Keyboard, wheel, and header input is inactive while the DataGrid or an
ancestor is insensitive; programmatic model, selection, and viewport APIs are
unchanged.

Selection identifies a row and column by their stable IDs; repeated requests
for the already-selected cell do not emit duplicate selection callbacks.
Editing is an
explicit begin/set/commit/cancel sequence.  Applications can report a
validation error with `XmDataGridSetEditError`; commit then fails and emits the
edit-failed callback without changing the copied model value.  A successful
commit replaces the copied value and emits the edit-committed callback.  The
callbacks are last actions in their mutation paths and may destroy the widget.

The accessibility bridge reports table role, row/column counts, selection
availability, and the current bounded value summary.  Variable-height rows,
frozen panes, merged cells, formulas, charts, arbitrary data binding, and
background-thread callbacks remain outside the public contract.

## Virtualized dataset provider (WP-28)

For large tables that exceed the copied snapshot cap (`XmDATA_GRID_MAX_ROWS`,
4096), `XmDataGrid` provides an additive synchronous virtualized dataset API
that preserves `XmDataGridRec` (ABI 9) via internal per-widget side-table state
and allocates zero row storage inside the toolkit:

- `XmDataGridSetVirtualModel(widget, columns, column_count, row_count, &provider)`
  copies the column definitions (up to `XmDATA_GRID_MAX_COLUMNS`, 256) and binds
  an `XmDataGridVirtualProvider` covering up to `XmDATA_GRID_MAX_VIRTUAL_ROWS`
  (10,000,000) rows.  Required callbacks are `get_row_id` and `get_cell_text`
  (both invoked synchronously on the Xt application thread); optional hooks are
  `find_row_index` (O(1) ID-to-row lookup for `XmDataGridSetSelectedCell`),
  `commit_cell` (synchronous edit acceptance/rejection), and
  `destroy_client_data` (cleanup on model replacement or widget destruction).
- During painting, `XmDataGrid` queries `get_cell_text` only for cells inside
  the active viewport (`top_row .. top_row + visible_rows`), and samples at most
  the first 16 rows during unconstrained natural-size calculation.
- `XmDataGridIsVirtual(widget)` reports whether a virtual provider is attached.
- `XmDataGridSetVirtualRowCount(widget, row_count)` resizes the virtual row
  count dynamically, clamping `top_row`, clearing out-of-range selection, and
  canceling any out-of-range active edit.
- `XmDataGridInvalidateRows(widget, first_row, row_count)` schedules a repaint
  only when `[first_row, first_row + row_count)` overlaps the visible viewport.
- `XmDataGridSetSelectedIndices` and `XmDataGridGetSelectedIndices` provide
  direct index-based selection without requiring an ID scan (scrolling the
  selected row into view); `XmDataGridSetSelectedCell` uses `find_row_index`
  when supplied or falls back to the current selection and visible viewport.
- Virtual editing uses `XmDataGridBeginEdit` (seeded from `get_cell_text`),
  `XmDataGridSetEditText`, and `XmDataGridCommitEdit`: when `commit_cell` is
  supplied, returning `False` rejects the commit and emits
  `XmNdataGridEditFailedCallback` (preserving any custom error set via
  `XmDataGridSetEditError` or supplying a default message); when `commit_cell`
  is `NULL`, commit emits `XmNdataGridEditCommittedCallback` directly.
- Reentrant model mutations from inside provider callbacks are refused, and
  destroying the widget from any provider or edit/selection callback is safe
  (including during buffered repaints).
- Switching back to `XmDataGridSetModel` detaches virtual mode cleanly and
  invokes `destroy_client_data`.
- `tests/automated/run-data-grid-virtual.py --prefix <install> --out <fresh-dir>`
  qualifies 1,000,000-row virtual datasets, viewport-only cell query counts,
  keyboard/wheel/RTL navigation, sorting/invalidation, dynamic row-count
  resizing, virtual editing, accessibility, reentrancy, and synchronous
  teardown under hardening and ASan/UBSan builds.

<!-- gallery-demo-tabs: begin -->
## Component demo

Captured gallery example and its corresponding source excerpt.

::: tabs
== Demo

![xmDataGridWidgetClass demo](gallery-screenshots/xm-datagridwidgetclass.png)

== Source

Actual gallery excerpt: class = xmDataGridWidgetClass.
The host supplies parent, name, callback and client_data.
Shared factory locals: Widget example; XmString label = NULL.
The shared factory frees label, attaches callbacks and sizes the preview.
Helpers and the complete factory are in gallery_examples.c.

<<< @/demos/programs/ckmotif-gallery/gallery_examples.c#L690-L708

[Complete demo source](../demos/programs/ckmotif-gallery/gallery_examples.c) · [Public header](../lib/Xm/DataGrid.h)

:::
<!-- gallery-demo-tabs: end -->
