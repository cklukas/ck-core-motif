# Native accessibility

`<Xm/Accessible.h>` provides a native semantic-provider layer. The optional
AT-SPI D-Bus transport (`--enable-atspi`, `default=auto`) is built automatically
when `dbus-1` development files are present (or explicitly required/disabled via
`--enable-atspi` / `--disable-atspi`); no ATK or GTK dependency is introduced.
Normal widget operation does not depend on a running bus or registry.

## Pointer and keyboard focus

Primary clicks on focusable interactive controls request keyboard traversal to
the clicked control before processing its action. This includes the custom Link,
Calendar, DataGrid, BreadcrumbBar, DatePicker, TimePicker and InfoBar widgets,
and the SearchBox clear target. Their focus handling matches the existing
PushButton, ToggleButton and other native button behavior. A secondary click
or a control with traversal disabled does not request focus. Popup controls may
subsequently move focus into their popup. Tab follows the application’s Motif
tab-group configuration; applications can explicitly set `XmNnavigationType`
where separate tab stops are required. RatingControl and Chip also receive the
standard primitive focus and Tab actions without forwarding their own
arrow and activation keys to the parent. Focus callbacks can destroy a widget;
the handler stops processing if this happens.

`tests/automated/run-click-focus.py --prefix <install> --out <fresh-directory>`
checks 16 widget classes and three button gadgets in four appearance profiles,
secondary clicks, disabled traversal, insensitive controls and a focus callback
that destroys the target, plus handled arrow and Enter keys in the presence of a parent default
button. It passed on Linux/aarch64 with Xft/SVG and core fonts. The tested
libXm SHA-256 values were
`aaf8ac774c9c1cec8e296c933760bd4f24938ed15cdd079da197caf2961a876b` and
`9c8e23fde7088a7644beffc37708c8739a76ff9c361b2c9925631ba3dfbc253e`;
the fixture SHA-256 was
`81a32c132a0889e1a1e24018259c464e60a46e8f1d93ade3310118db43b778f0`.
Existing Link, Calendar, DataGrid, DatePicker, TimePicker, BreadcrumbBar,
Chip, RatingControl and SearchBox interaction/layout checks also passed. Real
gallery Link and PushButton windows were inspected after pointer and Tab input.

## Bridge and shell ownership

Create one application bridge with `XmAccessibilityCreate(root, name)`.
Additional top-level shells in the same Xt application context attach through
`XmAccessibilityAttachShell`. Closing one attached shell does not destroy the
application bridge. Destroy the bridge with `XmAccessibilityDestroy` before
its root widgets and application context are destroyed.

Unmodified Motif applications can also opt into automatic session-wide AT-SPI2
publication without calling `XmAccessibilityCreate` directly: when
`XM_ACCESSIBILITY=1` is set in the environment (or the X resource
`*enableAccessibility: True` is present, unless overridden by
`XM_ACCESSIBILITY=0` or `NO_AT_BRIDGE=1`), realizing a top-level `VendorShell`
(`ApplicationShell`, `TopLevelShell`, or `DialogShell`) automatically creates
and connects one `XmAccessibility` bridge per `XtAppContext`, attaches later
top-level shells in the same `XtAppContext`, tracks dynamically managed child
subtrees, and destroys the auto-created bridge when the last top-level shell in
that `XtAppContext` closes. Applications that create an explicit bridge via
`XmAccessibilityCreate` retain full manual ownership without duplication. Custom
widgets can query `XmAccessibilityGetDefault(widget)` to obtain the active
`XtAppContext` bridge (or `NULL` when session accessibility is disabled) and
attach semantic child providers transparently.

Popup `XmDialogShell` windows attach directly under the application root with
role `XmACCESSIBLE_DIALOG` (`16`, `ATSPI_ROLE_DIALOG`), derive their accessible
name from `XtNtitle` (populated by `XmNdialogTitle` on managed
`XmBulletinBoard` dialogs), expose `STATE_MODAL` when a managed modal
`XmBulletinBoard` child is present, and emit AT-SPI `Window:Activate` /
`Window:Deactivate` notifications alongside top-level frames.

All calls, provider queries, callbacks and event dispatch run on the owning Xt
UI thread. The transport does not make background calls into Xt. Do not free
provider closures while their nodes remain registered.

Native label-name queries release the owned compound-string copy returned by
Label/LabelGadget resource getters after conversion. This also applies to the
Disclosure header and keeps repeated semantic queries from retaining label text.

## Native visibility and clipping

Native `SHOWING` requires a mapped object with a nonempty common intersection
through every native ancestor content rectangle. A managed object can remain
`VISIBLE` while wholly outside a scrolling viewport. Partial intersection counts;
edge contact without area does not. Component extents remain the object's full
native bounds, rather than replacing its geometry with the clipped rectangle.
Native List items use the same ancestor clipping contract.

Popup shells start their own native ancestry; their logical owner's clip or
mapping does not hide an independently mapped popup. Native ancestor move,
resize, map and unmap events notify affected native descendants, including List
items, so the optional transport can publish changed `SHOWING` states. Descendant
IDs are captured before callbacks and re-resolved to tolerate retirement during
notification. Custom semantic providers continue to own their own geometry/state
and change notifications. This does not infer occlusion by unrelated windows or
screen-reader acceptance.

## Semantic nodes

Native widgets receive semantic identities through
`XmAccessibilityWidget`. Add application-supplied semantic children below a
widget or another semantic node using `XmAccessibilityAdd`. IDs are not reused
during a bridge lifetime. Remove nodes with `XmAccessibilityRemove` before
releasing their data.

Lookup tables grow with live objects, not historical IDs. Children retain their
insertion order and exact parent index. Subtree removal invalidates every ID
immediately and tears down descendants iteratively. Provider callbacks may
remove nodes; internal dispatch guards retain retired storage until the active
call finishes. Destroying a bridge from a callback defers final release to the
owning Xt event loop. Provider data must still obey the caller's lifetime
contract; deferred internal storage is not ownership of application payloads.

`XmAccessibleProvider` supplies query, bounded text range, action, action-name,
focus, table-cell and value-setting callbacks. Query results contain role/state, names,
optional screen extents, scalar text length/caret, action count and optional
table dimensions. Provider queries that report negative `text_length`, half-configured
table dimensions (`(rows >= 0) != (columns >= 0)` or dimensions below `-1`), or
that retire their node or destroy the bridge reentrantly fail closed and clear
their output structure. `XmAccessibilityTableCell` validates row and column bounds
against the queried table dimensions, pins dispatch storage across the provider
callback, rejects stale or nonexistent cell IDs by returning `XmACCESSIBLE_NONE`,
and is used by the AT-SPI `Table.GetAccessibleAt` handler. Screen extents are screen-pixel coordinates. Component
`GetExtents` and `GetPosition` convert these to the requested AT-SPI origin:
SCREEN uses the root screen, WINDOW uses the containing native shell through
any number of semantic ancestors, and PARENT uses the immediate accessible
parent. A semantic node attached only to the application has no window origin.
Missing origin geometry, a target removed during the origin query, or relative
coordinates outside the signed 32-bit protocol range return NotSupported;
the transport does not guess a window or wrap coordinates. `GetSize` is
independent of the requested origin.

Value-only ColorPicker and RatingControl nodes advertise no action slots unless
the toolkit also provides a matching dispatcher. Their values remain available
through the accessibility value interface; clients are not offered an action
that would deterministically fail.

Native action counts are dispatch contracts, not hints. Sidebar exposes one
`toggle` action and AutoSuggestBox exposes one `commit-first-suggestion` action
only while a suggestion is present. Toolbar overflow remains represented by
its native child cascade rather than a phantom action on the toolbar panel;
assistive clients therefore discover and activate the same overflow menu as
other descendants.

Owned strings returned in `XmAccessibleInfo` use `XtMalloc`/`XtNewString`; the
query caller releases them with `XmAccessibleInfoClear`. Text callbacks return
owned UTF-8 for an end-exclusive scalar range, rather than copying an entire
large text document for each unrelated property query. `XmAccessibilityText`
returns `NULL` for invalid, stale or unavailable ranges. Callers release a
successful range result with `XtFree`.

Zero-initialize the provider record. Its optional `visual_line` callback uses
scalar offsets, an exclusive end and directions -1/0/+1 for previous/current/
next actual layout lines. Native wrapped Text uses its authoritative line
table; TextField has one line. A hard newline belongs to its preceding line,
and a trailing newline leaves a final empty line. Unknown layout returns
unavailable rather than inventing visual wrapping from logical paragraphs.

Application actions act on their semantic owner. A canvas can expose semantic
children without pretending that pixels themselves are accessible text or
without instantiating thousands of hidden widgets. Register only identities
that remain valid for the displayed state.

Action, focus, scalar value and Selection mutations share native sensitivity,
Xt grab admission and the complete live Motif modal cascade. A primary dialog
blocks its parent branch; independent windows and the dialog remain usable.
An enclosing full-application modal continues to block other branches.
The same admission applies to native list items and custom providers, including
calls received through AT-SPI. Queries and text/selection reads remain available
while a window is blocked. Programmatic widget setters retain their ordinary
semantics; accessibility mutation entry points perform this input admission.

Mutable semantic children must descend from a live native widget identifying
their owning window. A semantic object registered only under the application
root remains readable, but cannot receive mutations: the bridge never guesses
the first window as its owner. Admission resolves current ancestry and is
rechecked after provider queries or selection snapshots, since a callback can
remove an object, destroy its owner or open another modal dialog. Provider
mutation callbacks still own their own atomic domain validation.

## Events and optional services

`XmAccessibilityRefresh` refreshes native structure;
`XmAccessibilityChanged` publishes property/state changes for an identity.
Native Text/TextField value callbacks publish exact `TextChanged:delete` and
`TextChanged:insert` deltas, including programmatic changes to read-only text.
Offsets and lengths count Unicode scalars; event payloads are owned UTF-8 copies
of the removed/inserted range. Replacements delete before inserting at the same
offset. A common scalar prefix/suffix is preserved; the remaining contiguous
range describes the change without inventing keystrokes. Rejected edits,
refreshes, unchanged content and caret-only movement emit no text-edit event.
Caret notifications describe actual caret changes.

The optional transport retains one current text baseline per live text node,
proportional to current exposed content, and reads providers in ranges of at
most 1024 scalars. Initial connection/new-node observation captures a baseline
without announcing existing text as newly inserted. Removal frees the baseline;
no historical text or IDs accumulate. Failed, malformed, unavailable, excessive
allocation-size or reentrant observations invalidate that baseline; the next
successful observation establishes a new baseline without claiming an exact
missed edit. D-Bus events are constructed as a complete ordered batch before queueing.
Construction failures abandon open containers and discard the batch; a failed
queue operation invalidates the baseline, since a client might have observed
only part of a replacement. These failures cannot prove delivery of an edit.
Provider callbacks must supply valid, stable UTF-8 and call
`XmAccessibilityChanged` after each accepted semantic text change.

Providers representing secrets must use `XmACCESSIBLE_PASSWORD_TEXT`; the bridge
neither snapshots nor returns their text and emits no content-bearing deltas.
The suffix comparison is boundary-checked while walking UTF-8 continuation
bytes, so malformed provider strings cannot make the diff scan before the
start of either text buffer.
Native Text/TextField has no password resource: applications that mask secrets
using custom modify-verify logic must expose a password semantic provider rather
than exposing its underlying native storage. A multi-shell
application should test node destruction, focus changes and event ordering
across shell closure/recreation.

The development transport supplies the actual live Cache tree and structural
add/remove references. Native frame ACTIVE follows actual input-focus ownership,
including transient and override popup ownership, rather than treating every
mapped shell as active. Initial state is captured after the registry handshake;
subsequent checked/focused/expanded/name/value notifications describe deltas.

`XmAccessibilityConnect` returns an explicit status. A transport-disabled build
reports `NOT_BUILT`; unavailable services, connecting, connected and disconnected
states are distinct. `CONNECTED` requires the registry Embed handshake, not
merely opening a session bus connection. Applications can inspect status through
`XmAccessibilityGetStatus` and the exported name through
`XmAccessibilityBusName`.

Test with services absent as well as with a real registry and assistive client.
A successful fixture handshake alone does not establish complete screen-reader
usability. See [current validation boundaries](status.md).

## Numeric values and native scroll bars

Native `XmScrollBar` nodes expose the AT-SPI Value interface, orientation,
focus, keyboard actions and value-change events. The reachable upper value is
`maximum - sliderSize`, matching the native control. Read-only or insensitive
controls reject writes. Integral native controls reject fractional, nonfinite
and out-of-range requests; successful writes use the normal widget callback
path. Reversed processing direction is preserved for native keyboard actions.

Native NumberBox and Stepper nodes expose the spin-button role (AT-SPI 52),
committed value, inclusive bounds and the configured step. Their scalar value is
writable through the Value interface. Stepper offers `increment` and `decrement`;
NumberBox additionally offers `page-increment` and `page-decrement`. These actions
use the native stepping functions, preserving clamp/wrap behavior and callback
counts. A write of the current value does not emit a second value-change callback.

NumberBox's native editor separately exposes tentative text and caret information;
the parent numeric Value remains the committed integer. An accepted numeric write
replaces tentative text and clears inline validation, just as its public setter
does. Native spin buttons are named “Increase value” and “Decrease value” for
assistive clients. Disabled controls and controls outside the current modal scope
reject semantic mutations while remaining readable. Callback-driven destruction
of either the widget or bridge is supported.

The toolkit's role constants and canonical transport names follow the
[AT-SPI role enumeration](https://docs.gtk.org/atspi2/enum.Role.html): progress bar
42, tree 65, calendar 5 and spin button 52. This corrects earlier numeric constants
that could announce unrelated roles; rebuild clients comparing those constants.
`run-numeric-accessibility.py` checks native numeric behavior and protocol names;
`run-tree-view-accessibility.py` checks existing tree actions. These native tests
do not establish screen-reader acceptance or an installed D-Bus round trip.

Custom providers describe an available range and current value in
`XmAccessibleInfo`, and implement `set_value` when editable. A provider may
accept continuous values; the bridge does not impose the native ScrollBar's
integral restriction on an unrelated control. Providers own domain validation
and emit changes after a successful update. Rebuild all providers for the
active native ABI cohort before use:
the public info and provider record layouts have changed.

Focused native observer tests cover introspection, properties, writes,
actions, callbacks, focus, orientation, dynamic ranges, service absence and
stale-node/destruction handling. Full installed-cohort verification and actual
screen-reader qualification are separate gates.

## Native menus

Native MenuBar, PulldownMenu and PopupMenu containers expose menu roles.
PushButton and ToggleButton entries, including gadgets, expose menu-item,
check-menu-item or radio-menu-item roles; passive labels retain label semantics.
Cascade buttons expose menu-item actions and native has-popup/expandable/expanded
states. A shared pane expands only its current posting cascade. Expanded follows
actual pane visibility, rather than its managed state.

Menu actions use the native class activation path, which owns posting, callback
delivery, focus and grab cleanup. Logical focus is read from the actual input
shell, including a posted MenuShell; its owning WM frame retains activation.
This prevents menu leaves from losing their focused state merely because the
menu uses an override shell.

`tests/accessibility/menu.c` covers native roles, widget/gadget entries, shared
posting, leaf focus, action delivery, cleanup and invalid/insensitive actions.
Its labels also cover a combining mark, a supplementary-plane character, and
CJK text, so menu names are checked through the same locale-to-UTF-8 path as
other accessible controls.
These additions pass the strict native ARM64 installed feature suite. Actual keyboard/Orca journeys and native List selection remain separate
qualification gates.


## Native keyboard listeners

When the optional transport is connected, registered native widgets forward
actual KeyPress/KeyRelease input to the registry's `NotifyListenersSync` method.
A raw Xt handler at the head of the widget's handler list runs before native
translations/actions, without selecting additional X input or replacing the
application's event dispatcher. A listener's successful `true` reply consumes
the event; otherwise native processing continues. Unavailable services, invalid
replies, send failures and timeouts fail open.

The transport waits at most 500 ms for a reply, while servicing accessibility
D-Bus requests on the owning UI thread. It does not dispatch another X event or
run a nested Xt main loop. A nested native key dispatched by application code
during a provider/action callback continues normally without starting a second
listener wait. Callback execution itself remains subject to the provider's UI
thread contract. Destruction requested by a callback is deferred until active
dispatch finishes; no late listener reply retroactively consumes a delivered key.
Hooks are removed when their node/bridge is destroyed, including attached shells.

Key identity, hardware code, modifiers and X timestamp come from the native
event. Printable Latin-1 and Unicode keysyms use UTF-8 labels; other keysyms use
their X11 names. Lookup does not modify the widget's input-method or compose
context. The notification describes physical input, not committed text: the
ordinary text provider reports accepted edits independently. Toolkit listeners
are distinct from global X11 or compositor monitoring. For example, AT-SPI's
legacy device backend registers non-global listeners and requires toolkit
forwarding even when the application's X input is delivered through Xwayland.

### Registry device-event wire types

The registry-input and listener-output wire contracts differ. The native bridge
sends `(uiiiisb)` to `NotifyListenersSync`: type unsigned32, keysym signed32,
hardware signed32, modifiers signed32, timestamp signed32, label string and
printable boolean. Native X11 hardware codes and the 16-bit modifier mask fit
exactly in those signed input fields. The registry's actual parser accepts them;
its advertised `(uiuuisb)` signature is rejected for this method.

The registry forwards `(uiuuisb)` to listener `NotifyEvent`, with unsigned32
hardware/modifier fields. The listener test preserves that output signature and
checks every field's actual D-Bus type rather than changing its expectations to
match the bridge's input. This asymmetry follows the actual parser and marshaller
in [AT-SPI 2.56.2 registryd/marshal-dbus.c](https://github.com/GNOME/at-spi2-core/blob/2.56.2/registryd/marshal-dbus.c),
SHA-256 `c92dbc7750295ec06733c1ce56cfdce667d457575c412a8bec0cfbf4daaa97c5`.
No alternative signature negotiation or application-specific forwarding is used.

The signed registry-input correction passes the focused installed-prefix ARM64
listener fixture and the complete 16-fixture native suite, including before-edit
queries, consumption, attached shells,
nested input, timeout/disconnect and teardown. An earlier private registry capture
rejected unsigned input with `InvalidArgs` before the native edit continued.
Actual screen-reader input echo, input methods and sanitizer qualification of the
new key path remain separate gates.

## Native lists and Selection (ABI 7)

Native List owns each item's monotonic identity from allocation through deletion.
Insertion moves the same identities; replacement, including identical labels,
retires the old identity. Assigning a new items array creates a new set of
identities, including when the caller reorders equal labels. Labels and row
numbers are never durable identity. Token exhaustion leaves new projection
unavailable rather than reusing an old identity.

The bridge exposes List/ListItem roles, UTF-8 item names, exact selected/focused
states, actual native row bounds, a select action and native cursor focus.
Virtual row actions resolve the owning token immediately before mutation.
Deleted/replaced rows cannot select the new occupant of their former position.
Native List publishes model/selection updates after coherent mutation boundaries;
resource changes and native interaction also refresh the projection. Exact
selected-ID vectors determine selection deltas. Optional projection allocation
failure keeps actions closed until coherent projection can be rebuilt.

AT-SPI Selection supplies NSelectedChildren, GetSelectedChild, SelectChild,
DeselectSelectedChild, IsChildSelected, SelectAll, ClearSelection and DeselectChild.
Child indexes intentionally refer to the current accessible children as defined
by that protocol. Clients needing a durable target use its ListItem ID/action.
SelectAll rejects single/browse policy. Selecting in extended/multiple policy
adds the row without toggling an already-selected row or clearing siblings.
Native selection changes commit before the ordinary widget selection callback;
insensitive, invalid and stale requests reject without mutation.

Custom providers rebuild for ABI7 and set has_selection plus selection_count,
selected_child and child_selected callbacks. Counts and selected IDs must form
a coherent, unique subset of the owner's current direct children. The optional
change_selection callback receives a typed operation and exact child ID, or
zero for all/clear. It must commit only selection state atomically, and reject
without side effects on failure. The bridge checks owner/child lifetimes,
preallocates delta storage before invoking it and publishes accepted selection
deltas. Removal/destruction during callbacks cannot revive stale targets.

The native List private record, item record and public accessibility info/provider
records change layout. Xm/Mrm/Uil advance together to ABI7; rebuild providers,
subclasses and applications coherently. A fresh installed-prefix build and all
21 native ARM64 feature fixtures pass for this cohort. Native list checks cover
exact duplicate-label identities, insert/delete/replacement/reorder, selection
and actions, actual Shift-navigation after semantic selection, disabled and
stale refusal, provider reentrancy/removal, destruction and allocation-failure
recovery. Repeated real IBus/m17n service validation still has an intermittent
Hindi preedit failure under investigation. Nine focused ASan/UBSan fixtures pass, including native List protocol/lifetime
and provider reentrancy; Xt/system libraries and leaks are outside that scope.
Actual-application keyboard/Orca and x86_64 qualification remain pending. Existing ABI6 application evidence
does not qualify the rebuilt ABI7 consumers.


Generic Selection provider reads reject hierarchy or semantic-epoch changes at
every callback boundary. Snapshot buffers are bounded by the admitted child
cohort; selected IDs must be unique live direct children and the final count
must agree. A provider must report its semantic mutations with Changed. Reads
that mutate the hierarchy never reach the selection mutation callback. An
accepted selection callback must preserve the child hierarchy; removal or
replacement fails closed without publishing an accepted delta. These rules
prevent a reentrant count callback from growing a preallocated result buffer or
reviving removed provider data. Native List selection callbacks may destroy the
List or its shell, including through nested selection; post-callback publication
uses a registered destruction sentinel and never dereferences a destroyed widget.
The historical installed ABI7 cohort passed all 21 native ARM64 feature fixtures,
including 12 generic-provider reentrancy cases and eight native callback-
destruction cases. Those lifetime and reentrancy fixtures also pass with the
toolkit and fixture binaries instrumented by ASan/UBSan. List allocation faults
remain in the ordinary native suite because their libc interposer bypasses the
sanitizer allocator; no sanitizer runtime checks or native assertions are relaxed.

The added accessibility-modality fixture passes 272 native ARM64 checks covering
callback-count and exact selection/value preservation under primary, nested and
full modality, independent windows, direct Xt grabs and popdown/destruction.
Reentrant reads that open a modal or retire a target prevent later mutation
callbacks. Native focus callbacks can retire the target or bridge safely.
The pre-fix library fails 87 checks in this expanded fixture; the independent
native pointer/keyboard modality fixture continues to pass 397 assertions.
This proves the generic installed-library input contract. Actual assistive
technology/application journeys and other platforms remain separate gates.

Ten focused native ARM64 fixtures also pass with the toolkit and consumers
instrumented by ASan/UBSan, including the new modal-admission regression.
Xt/system dependencies are uninstrumented, leak checking is disabled, and
allocator-fault interposition remains exclusive to the normal native suite.


Display-hook registration checks its per-display bookkeeping allocation before
linking or registering callbacks. If that allocation fails, the display stays
usable and registration can be retried later.


AT-SPI transport startup also checks its transport-state allocation and closes
the temporary D-Bus session cleanly when memory is unavailable, preserving the
normal unavailable status and allowing a later retry.

## ColorPicker modes

ColorPicker's visible HSV and Lab channels expose slider values in the units
printed by the controls (degrees, percent or Lab coordinates), with 0.1-unit
increments. RGBA remains 0–255 in unit increments. Hidden mode channels reject
semantic writes. Named pencil buttons expose activation, and both visual fields
have descriptive focusable identities with numeric sliders as equivalent inputs.
The selected mode never changes the committed value by itself.
