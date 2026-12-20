# HeaderBar

`XmHeaderBar` is an additive WP-40 client-area composite widget that arranges
leading controls, a centered or aligned title and subtitle (or a custom title
widget), and trailing controls inside the application's own client area.  It
never modifies window-manager decorations, `_MOTIF_WM_HINTS`, title-bar drag
regions, or shell frames; window-manager title-bar replacement remains
intentionally outside the Xt/X11 toolkit contract.

<!-- gallery-demo-tabs: begin -->
## Component demo

Captured gallery example and its corresponding source excerpt.

::: tabs
== Demo

![xmHeaderBarWidgetClass demo](gallery-screenshots/xm-headerbarwidgetclass.png)

== Source

Actual gallery excerpt: class = xmHeaderBarWidgetClass.
The host supplies parent, name, callback and client_data.
Shared factory locals: Widget example; XmString label = NULL.
The shared factory frees label, attaches callbacks and sizes the preview.
Helpers and the complete factory are in gallery_examples.c.

<<< @/demos/programs/ckmotif-gallery/gallery_examples.c#L839-L875

[Complete demo source](../demos/programs/ckmotif-gallery/gallery_examples.c) · [Public header](../lib/Xm/HeaderBar.h)

:::
<!-- gallery-demo-tabs: end -->

## Layout, slots, and narrow-width overflow

`XmHeaderBar` derives from `XmManager` and defines three constraint resources
for application children:

- `XmNheaderBarSlot`: `XmHEADER_BAR_SLOT_LEADING` (default),
  `XmHEADER_BAR_SLOT_TRAILING`, or `XmHEADER_BAR_SLOT_TITLE`.  Convenience
  helpers `XmHeaderBarPackStart`, `XmHeaderBarPackEnd`, and
  `XmHeaderBarSetTitleWidget` update child placement programmatically.
- `XmNheaderBarOverflowable`: Boolean (default `True`) controlling whether a
  leading or trailing control may move into the overflow menu when the bar is
  narrowed.  Pin primary controls such as navigation buttons by setting
  `XmNheaderBarOverflowable` to `False`.
- `XmNheaderBarPriority`: unsigned byte (default `0`).  Higher-priority
  controls remain visible in the bar longer as width shrinks.

When the allocated width cannot fit all controls plus the minimum reserved
title region, `XmHeaderBar` evicts the lowest-priority overflowable controls
(preferring trailing controls on ties), hides them from the strip (unmapping
windowed widgets and moving gadget controls offscreen), and manages
its owned `overflow` `XmPushButton` (`XmNheaderBarOverflowLabel`, default
`"More"`) backed by a synchronized `XmRowColumn` popup menu (`XmCreatePopupMenu`).
Overflow menu items track dynamic label and sensitivity updates on overflowed
controls automatically.  Activating the overflow button toggles the popup menu
open and closed; widening the bar so overflow clears, making `XmHeaderBar` or an
ancestor insensitive, destroying the overflow button, or tearing down the bar
automatically dismisses an open overflow popup.  Activating an overflow menu
item dispatches the original control's `XmNactivateCallback` (or toggles an
`XmToggleButton`/`XmToggleButtonGadget`) and emits
`XmNheaderBarOverflowCallback` with an `XmHeaderBarCallbackStruct`.  Callers
can also query overflow state and invoke overflowed controls programmatically
via `XmHeaderBarGetVisibleControlCount`, `XmHeaderBarGetOverflowCount`,
`XmHeaderBarIsChildOverflowed`, and `XmHeaderBarInvokeOverflowChild`.

## Title, appearance, RTL, and accessibility

`XmNheaderBarTitle` and `XmNheaderBarSubtitle` accept copied `XmString` values
(with `XtGetValues` returning independent copies via synthetic resources).
`XmNheaderBarTitleAlignment` selects `XmHEADER_BAR_TITLE_CENTER` (default:
centered in the full header bar whenever space between leading and trailing
controls permits, clamping smoothly without overlap),
`XmHEADER_BAR_TITLE_BEGINNING`, or `XmHEADER_BAR_TITLE_END`.  When
`XmNheaderBarShowDivider` is `True` (default), a bottom hairline separates the
header bar from the client content below using the active theme's shadow color.

`XmNspacing`, `XmNmarginWidth`, and `XmNmarginHeight` participate in the modern
density table (comfortable/compact), live appearance-profile switching
(`classic`, `modern-light`, `high-contrast`, `modern-dark`), and live DPI
scaling.  `XmNlayoutDirection = XmRIGHT_TO_LEFT` mirrors leading controls to
the right edge, trailing controls and the overflow button to the left edge, and
beginning/end title alignments accordingly.

The accessibility bridge exposes `XmHeaderBar` as `XmACCESSIBLE_PANEL` named
by its title (falling back to `"Header bar"`) with its subtitle as description,
while visible child controls and the overflow button remain ordinary
focusable/accessible children.

## Testing

`tests/automated/run-header-bar.py` (`tests/automated/check-header-bar.c`) and
`tests/automated/check-header-bar-client-only.py` verify client-area-only
boundaries (no WM decoration mutation), wide and narrow-width overflow
priority/dispatch, custom title widgets, alignment modes, RTL mirroring, all
four appearance profiles, density and live DPI reflow, keyboard focus
traversal, accessibility semantics, and callback-triggered destruction
reentrancy under both standard hardening and ASan+UBSan builds.
