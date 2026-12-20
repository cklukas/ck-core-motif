# Modern gallery component manifest

This document describes the component inventory for the shipped
`ckmotif-gallery` reference application.
The machine-readable source is
[`modern-gallery-manifest.json`](modern-gallery-manifest.json). It is not a
second widget API; it records every public class exposed by `lib/Xm/XmAll.h`
together with the explicit exclusions that are not constructible visual
components.

## Inventory contract

The inventory source is `lib/Xm/XmAll.h`, the public aggregate header shipped
by this tree. `tests/automated/check-gallery-manifest.py` parses its public
header includes and class declarations and checks that the JSON contains
exactly one record for every declaration. A missing header, stale class
symbol, duplicate identifier, invalid category, or incomplete record fails
the check. This makes adding a public widget a deliberate gallery maintenance
event rather than an easy-to-miss documentation omission.

Each record has:

- a stable `id`, header, and class symbol;
- the class kind and whether it is constructible;
- one of the gallery navigation categories;
- owners for construction, source-fragment extraction, interaction testing,
  documentation, and screenshots; and
- a disposition (`planned-example` for constructible classes wired into
  `demos/programs/ckmotif-gallery/gallery_examples.c`, or an explicit
  non-constructible exclusion).

Each `gallery.*` identifier binds the manifest entry to its generated source
fragment in `gallery_examples.c`, its automated native interaction scenario,
its anchor in [`modern-gallery-components.md`](modern-gallery-components.md),
and its provenance-checked capture in
[`gallery-screenshots/manifest.json`](gallery-screenshots/manifest.json).

## Current inventory

The inventory contains **113 public class declarations**: **103 constructible**
widgets or gadgets (102 standard classes plus optional `XmPrintShell` when
`PRINTING_SUPPORTED` is enabled) and **10 explicit** base/protocol/object
exclusions. The excluded records cover Xt/Motif infrastructure whose class
records are not standalone visual examples, such as the display, screen,
manager, primitive, and hierarchy bases, drag/slide contexts, and Motif object
classes.

Run the inventory and provenance checks from the repository root:

```sh
python3 tests/automated/check-gallery-manifest.py
python3 tests/automated/check-gallery-source.py
python3 tests/automated/check-gallery-screenshot-assets.py
```

When building out-of-tree or in-tree, `make -C demos/programs/ckmotif-gallery check`
verifies the manifest, source excerpts, source contract, and generated
`gallery_provenance.json` against `docs/modern-gallery-components.md`.
