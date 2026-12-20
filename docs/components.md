# Reusable native components

Reusable widgets belong in the toolkit when their interaction, geometry,
keyboard behavior and semantic contract are useful across independent Xt
applications. An application-specific document rule or workflow belongs with
its model or application owner.

## Component requirements

A native component needs a public resource/callback contract, explicit child
ownership, geometry negotiation, keyboard and focus behavior, lifecycle cleanup
and an accessibility projection. Its tests should exercise actual widget
behavior, multiple instances, resizing and destruction; a screenshot or an
unused API declaration is insufficient.

Unicode paragraph/capture facilities and accessibility providers are examples
of generic reusable services already implemented in the development source.
They separate immutable values and lifetime rules from application behavior.

## Current widgets and layout managers

All 113 public widget classes (historical Motif classes plus the additive ABI 9
controls and layout managers) are catalogued and demonstrated live in the
[component gallery](modern-gallery.md) (`ckmotif-gallery`) and
[component catalogue](modern-gallery-components.md). All 46 additive widgets and
layout managers (plus the `XmFlowLayout` convenience alias) are registered in
WML/UIL (`tools/wml/motif.wml`) and `MrmInitialize()` (`lib/Mrm/Mrminit.c`) so
`.uil` interfaces can instantiate them directly and set their resources, enums,
callbacks, and layout constraints.

### Layout managers

| Need | Toolkit facility | Reuse boundary |
| --- | --- | --- |
| Linear horizontal/vertical stacks | [`XmStackLayout`](stack-layout.md) | Toolkit owns linear sizing, spacing, alignment, and stretch factors; applications own child widgets and content semantics. |
| Wrapping flex / flow layouts | [`XmFlexLayout`](flex-layout.md) | Toolkit owns wrapping rows/columns, gaps, alignment, and `XmCreateFlowLayout` alias; applications own child widgets. |
| Explicit row/column grids | [`XmGridLayout`](grid-layout.md) | Toolkit owns fixed/proportional/auto track definitions, row/column spans, and alignment; applications own cell children. |
| Layered overlays & floating badges | [`XmOverlayLayout`](overlay-layout.md) | Toolkit owns base-child stacking, corner/edge alignment, margins, and pass-through hit testing; applications own overlay visibility and state. |
| Resizable two-pane splits | [`XmSplitLayout`](split-layout.md) | Toolkit owns divider drag, keyboard adjustment, proportional/fixed clamping, and accessible Value semantics; applications own pane contents. |
| Edge-docked application shells | [`XmDockLayout`](dock-layout.md) | Toolkit owns top/bottom/leading/trailing docked regions, optional collapse, and center workspace fill; applications own panel contents and persistence. |

### Additive controls and data views

| Need | Toolkit facility | Reuse boundary |
| --- | --- | --- |
| Client-area header bars | [`XmHeaderBar`](header-bar.md) | Toolkit owns leading/title/trailing slots, custom title widget, and priority overflow popup inside the client area; never alters WM decorations. |
| Toolbar actions | [`XmToolbar`](toolbar.md) | Toolkit owns copied action presentation and an ordinary overflow popup menu; applications own action meaning, shortcuts, dispatch, and navigation policy. |
| Collapsible sidebars | [`XmSidebar`](sidebar.md) | Toolkit owns the bounded toggle/content presentation and focus restoration; applications own content, navigation, and selection policy. |
| Status presentation | [`XmStatusBar`](status-bar.md) | Toolkit owns copied item presentation and bounded priority overflow; applications own status meaning, updates, and any overflow menu policy. |
| Hierarchical data & lazy trees | [`XmTreeView`](tree-view.md) | Toolkit owns expandable row presentation, lazy child-load callbacks, selection, and tree accessibility; applications own hierarchical model data. |
| Tabular & virtualized data | [`XmDataGrid`](data-grid.md) | Toolkit owns virtual row/column rendering, sorting cues, selection, and keyboard navigation; applications own backing table models. |
| Switch & slider controls | `XmToggleSwitch`, [`XmLabeledScale`](labeled-scale.md), `XmNumberBox`, `XmRatingControl` | Toolkit owns native interaction, formatting/ticks, appearance scaling, and accessible state/value semantics; applications own domain values. |
| Progress & loading states | [`XmProgressBar`](progress-bar.md), [`XmProgressRing`](progress-ring.md), [`XmSpinner`](spinner.md), [`XmSkeleton`](skeleton.md), [`XmStepper`](stepper.md) | Toolkit owns bounded progress/step/placeholder drawing and timers; applications own task state and transitions. |
| Date, time & color pickers | [`XmCalendar`](calendar.md), [`XmDatePicker`](date-picker.md), [`XmTimePicker`](time-picker.md), `XmColorPicker` | Toolkit owns locale-aware calendar/time/color UI and validation; applications own domain dates/colors and persistence. |
| Collapsible inspector/settings sections | [`XmDisclosure`](disclosure.md) | Stable child ownership, focus transfer, and expansion state; application owns the section contents. |
| Labelled form sections | [`XmFormSection`](form-section.md) | Toolkit owns header/footer presentation and the content host; applications own content children and form/data semantics. |
| Search, suggestions & navigation | `XmSearchBox`, `XmAutoSuggestBox`, `XmSegmentedControl`, `XmBreadcrumbBar`, [`XmCommandPalette`](command-palette.md) | Toolkit owns copied labels, filtering, selection, and popup/focus lifecycle; applications own providers, I/O, IDs, and command dispatch. |
| Notifications, banners & anchored tips | [`XmToast`](toast.md), [`XmInfoBar`](info-bar.md), [`XmFlyout`](flyout.md), [`XmTeachingTip`](teaching-tip.md), [`XmPrompt`](prompt.md), `XmEmptyState` | Toolkit owns bounded presentation, placement/anchoring, and timers; applications own queue policy, predicates, and action behavior. |
| Compact identity, badges & row actions | [`XmBadge`](badge.md), [`XmChip`](chip.md), [`XmAvatar`](avatar.md), [`XmIconLabel`](icon-label-divider.md), [`XmDivider`](icon-label-divider.md), [`XmLink`](link.md), `XmRowActions`, `XmDropHighlight` | Toolkit owns copied labels/initials, bounded drawing, and direction-aware layout; applications own pixmap lifetimes, row identity, DnD admission, and link handling. |
| Numeric navigation | Native ScrollBar with accessible Value/actions | Application maps its model range to the native control; toolkit owns native interaction and semantics. |
| Unicode fields and editors | Text/TextField plus bounded text contexts | Toolkit owns input, shaping, and widget projection; application owns document operations and undo. |
| Custom canvases | Accessibility provider API | Application supplies semantic objects; transport and native lifetime remain shared toolkit services. |

Each new component should be added only with a concrete reusable contract and
meaningful native tests; prefer composition with the layout managers above over
copying application-specific panels into the toolkit.

## Window-owned modal dialogs

Use `XmDIALOG_PRIMARY_APPLICATION_MODAL` for a dialog that blocks its ancestor
windows while independent top-level windows remain usable. The scope is enforced
by the client toolkit and does not require a particular window manager. Nested
primary dialogs block their parent dialogs too. Parallel primary dialogs each
retain their own ancestor restrictions.

Use `XmDIALOG_FULL_APPLICATION_MODAL` when unrelated windows in the same
application must also be blocked. New top-level windows and unrelated modal
popups remain blocked until that enclosing modal scope is released. A primary
dialog nested inside a full modal does not reopen independent branches.

An application still owns dialog intent, target identity and workflow decisions.
Destroying or popping down a dialog must release its input restriction; it must
not approve or redirect an application operation. See the [native fixture
instructions](build.md) and [current validation scope](status.md).

## Adding a component

Start from a repeated interaction that existing widgets cannot express cleanly.
Check the inherited widget set before adding a new class. Keep reusable geometry,
input, presentation and accessibility behavior in the fork; keep file formats,
document rules and business operations in consumers.

Deliver the public header/resources/callbacks, implementation, installed-library
fixture, a minimal construction example and a documentation page together. Test
two independent instances, keyboard-only operation, resizing, focus transfer,
callback-triggered destruction and accessible state/action delivery. Qualify
the exact installed header/library cohort before adoption. Record changes in
[fork history](history.md) and distinguish source availability from verified
platforms in [status](status.md).
