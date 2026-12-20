# LabeledScale

`XmLabeledScale` is an additive WP-18 companion widget that presents visible
title, minimum, maximum, and current-value labels around a native `XmScale`
child.  It interacts with `XmScale` exclusively through public headers,
resources, and callbacks (`XmCreateScale`, `XmScaleGetValue`,
`XmNminimum`, `XmNmaximum`, `XmNvalue`, `XmNdecimalPoints`,
`XmNscaleMultiple`, `XmNorientation`, `XmNprocessingDirection`,
`XmNvalueChangedCallback`, and `XmNdragCallback`) and never accesses private
`XmScale` records or reinterprets `XmScale` resources.

<!-- gallery-demo-tabs: begin -->
## Component demo

Captured gallery example and its corresponding source excerpt.

::: tabs
== Demo

![xmLabeledScaleWidgetClass demo](gallery-screenshots/xm-labeledscalewidgetclass.png)

== Source

Actual gallery excerpt: class = xmLabeledScaleWidgetClass.
The host supplies parent, name, callback and client_data.
Shared factory locals: Widget example; XmString label = NULL.
The shared factory frees label, attaches callbacks and sizes the preview.
Helpers and the complete factory are in gallery_examples.c.

<<< @/demos/programs/ckmotif-gallery/gallery_examples.c#L537-L544

[Complete demo source](../demos/programs/ckmotif-gallery/gallery_examples.c) · [Public header](../lib/Xm/LabeledScale.h)

:::
<!-- gallery-demo-tabs: end -->

## Public contract and synchronization

`XmLabeledScale` derives from `XmManager` and owns five public children:
`title` (`XmLabel`), `value` (`XmLabel`), `scale` (`XmScale`, with
`XmNshowValue` set to `XmNONE`), `minimum` (`XmLabel`), and `maximum`
(`XmLabel`).  Applications can inspect borrowed child handles with
`XmLabeledScaleGetScale`, `XmLabeledScaleGetTitleLabel`,
`XmLabeledScaleGetValueLabel`, `XmLabeledScaleGetMinimumLabel`, and
`XmLabeledScaleGetMaximumLabel`.

Interactive slider drags and keyboard changes on the owned `XmScale` update
the visible value label immediately and emit
`XmNlabeledScaleDragCallback` or `XmNlabeledScaleValueChangedCallback` with
an `XmLabeledScaleCallbackStruct` containing the committed numeric value,
bounds, decimal precision, and formatted text (valid for the duration of the
callback).  Programmatic updates through `XmLabeledScaleSetValue`,
`XmLabeledScaleSetRange`, or `XtSetValues` push synchronized bounds and
values to the owned `XmScale` atomically.  Applications that update the
borrowed `XmScale` directly via `XmScaleSetValue` can resynchronize the
companion labels through `XmLabeledScaleSyncFromScale`; direct
`XtSetValues` calls on the owned `XmScale` also resynchronize automatically.

## Formatting, layout, and appearance

Value and endpoint formatting uses exact 64-bit integer arithmetic with
`XmNdecimalPoints` (`0..6`), the active locale's decimal point (falling back
to `.`), and an optional copied suffix in `XmNlabeledScaleUnit` (for example
`"%"` or `" dB"`).  `XmLabeledScaleFormatValue` exposes the exact same
formatter to callers.  Preferred width reserves space for the widest
formatted value across `[minimum, maximum]` so dragging never causes
horizontal label jitter.

Both `XmHORIZONTAL` and `XmVERTICAL` orientations are supported, along with
`XmNlabeledScaleShowEndpoints`, `XmNlabeledScaleShowValue`, and
`XmNlayoutDirection` right-to-left mirroring (automatically flipping default
horizontal processing direction to `XmMAX_ON_LEFT` and mirroring title,
value, and endpoint labels).  `XmNspacing` participates in the modern
density table (comfortable/compact), live appearance-profile switching
(`classic`, `modern-light`, `high-contrast`, `modern-dark`), and live DPI
scaling without overlapping labels at constrained widths.

## Accessibility and testing

The accessibility bridge projects `XmLabeledScale` as `XmACCESSIBLE_SLIDER`
with writable scalar value semantics, formatted `value_text`, orientation
states, four stepping actions (`increment`, `decrement`, `page-increment`,
`page-decrement`), and focus forwarding to the owned `XmScale`.

`tests/automated/run-labeled-scale.py` (`tests/automated/check-labeled-scale.c`)
verifies installed-prefix creation, public-child synchronization, range
normalization, decimal/unit/locale formatting, horizontal and vertical
layouts, all four appearance profiles, density and live DPI reflow, RTL
mirroring, constrained allocations, keyboard interaction, accessibility
value/action/focus semantics, and callback-triggered destruction reentrancy
under both standard hardening and ASan+UBSan builds.
