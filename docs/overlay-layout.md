# OverlayLayout

`XmOverlayLayout` is an additive WP-33 z-ordered composition manager built on
`XmManager` and Xt `Constraint`.  It places base content and floating overlays
(such as badges, tool pills, or canvas controls) within shared bounds with
explicit z-order stacking, alignment and edge insets, deterministic
back-to-front resize order, visibility control, and explicit pass-through
hit-testing semantics.

<!-- gallery-demo-tabs: begin -->
## Component demo

Captured gallery example and its corresponding source excerpt.

::: tabs
== Demo

![xmOverlayLayoutWidgetClass demo](gallery-screenshots/xm-overlaylayoutwidgetclass.png)

== Source

Actual gallery excerpt: class = xmOverlayLayoutWidgetClass.
The host supplies parent, name, callback and client_data.
Shared factory locals: Widget example; XmString label = NULL.
The shared factory frees label, attaches callbacks and sizes the preview.
Helpers and the complete factory are in gallery_examples.c.

<<< @/demos/programs/ckmotif-gallery/gallery_examples.c#L1017-L1054

[Complete demo source](../demos/programs/ckmotif-gallery/gallery_examples.c) · [Public header](../lib/Xm/OverlayLayout.h)

:::
<!-- gallery-demo-tabs: end -->

## Z-order, resize order, alignment, and hit-testing

Manager resources:

- `XmNmarginWidth`, `XmNmarginHeight`: outer horizontal and vertical padding
  (default `0` so full-bleed base content fills the overlay cleanly).

Per-child constraint resources:

- `XmNoverlayZOrder` (`int`, default `0`): lower tiers sit behind higher tiers;
  equal tiers preserve composite child creation order deterministically.
- `XmNoverlayHorizontalAlignment`, `XmNoverlayVerticalAlignment`:
  `XmOVERLAY_ALIGN_FILL` (default), `START`, `CENTER`, or `END`.
- `XmNoverlayMarginLeft`, `XmNoverlayMarginRight`, `XmNoverlayMarginTop`,
  `XmNoverlayMarginBottom`: edge insets in pixels (`Left`/`Right` mirror as
  logical start/end in RTL).
- `XmNoverlayVisible` (`Boolean`, default `True`): hidden layers are unmapped
  (widgets) or positioned offscreen (gadgets) and excluded from hit-testing.
- `XmNoverlayPassThrough` (`Boolean`, default `False`): when `True`, the layer
  remains visible but does not intercept hit-testing (`XmOverlayLayoutHitTest`
  skips it, and on X11 servers supporting `ShapeInput` an empty input shape is
  applied to realized windowed layers so pointer events pass through to layers
  beneath).
- `XmNoverlayIncludeInSize` (`Boolean`, default `True`): controls whether the
  layer contributes to the overlay's natural preferred size.

Deterministic ordering contract:

- **Resize order:** visible children are configured strictly back-to-front
  (lowest `XmNoverlayZOrder` first, highest last).
- **X11 stacking & gadget painting:** `XRestackWindows` synchronizes realized
  window stacking top-to-bottom on realize, resize, manage, and constraint
  updates, while `Redisplay` paints managed visible gadgets back-to-front in
  the same order.
- **Hit-testing & gadget dispatch:** `XmOverlayLayoutHitTest(overlay, x, y)`
  walks visible non-pass-through children from highest z-order to lowest and
  returns the top-most child containing `(x, y)`.  `XmOverlayLayout` also
  overrides `XmManagerClassExt.object_at_point` (`XmObjectAtPoint` /
  `_XmInputInGadget`) using the same z-order, visibility, and pass-through
  rules so overlapping interactive `XmGadget` children receive pointer events
  in visual stacking order rather than composite insertion order.

## RTL, accessibility, and testing

- Under `XmNlayoutDirection = XmRIGHT_TO_LEFT`, `START` aligns to the right
  edge, `END` aligns to the left edge, and `XmNoverlayMarginLeft` /
  `XmNoverlayMarginRight` mirror logically.
- `Accessible.c` exposes `XmOverlayLayout` as `XmACCESSIBLE_PANEL` (`"Overlay
  layout"`).
- `tests/automated/run-overlay-layout.py`
  (`tests/automated/check-overlay-layout.c`) verifies z-order restacking,
  alignment/fill and insets, visibility and pass-through hit-testing,
  z-order/pass-through interactive `XmGadget` pointer dispatch, back-to-front
  resize ordering, gadget overlays, RTL mirroring, Xt geometry negotiation,
  accessibility, appearance/DPI reflow, and callback-triggered destruction
  under both hardened and ASan+UBSan builds.
