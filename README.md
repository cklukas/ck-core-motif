# CK Core Motif

A maintained fork of the Motif native Xt widget toolkit (**2.4.0 / native ABI
epoch 9**: `libXm.so.9`, `libMrm.so.9`, `libUil.so.9` on ELF; `libXm.9.dylib`
on macOS). It preserves Motif's widget, resource, and callback model while
adding an optional XWayland-free native Wayland runtime backend, live modern
appearance profiles and DPI scaling, Unicode text and AT-SPI2 accessibility,
lazy/virtual data views, six modern layout managers, and C23 hardening.

Native ABI epoch 9 is a deliberate binary break from `libXm.so.4` and earlier
development epochs: semantic appearance roles and modern control records extend
native widget structures. Rebuild toolkit libraries and all consumers together
against one matched prefix; see the
[ABI policy](https://cklukas.github.io/ck-core-motif/abi.html).

## Key capabilities in ABI 9

- **Native Wayland & X11**: Standard X11/XQuartz transport plus an optional
  XWayland-free [native Wayland runtime backend](docs/wayland-backend.md)
  (`--enable-wayland`, auto-detected on Linux) so unmodified Xt/Motif clients
  connect directly to Wayland compositors.
- **Appearance profiles, density & live DPI**: Switch between `classic`,
  `modern-light`, `modern-dark`, and `high-contrast` profiles, comfortable and
  compact density presets, semantic palette tokens, SVG icons, and live
  per-display DPI scaling via `<Xm/Appearance.h>` and `<Xm/Display.h>`
  ([appearance profiles](docs/appearance-profiles.md)).
- **113-class component gallery & additive controls**: `ckmotif-gallery`
  demonstrates all 113 public classes ([gallery guide](docs/modern-gallery.md)),
  including six new layout managers (`XmStackLayout`, `XmFlexLayout`,
  `XmGridLayout`, `XmOverlayLayout`, `XmSplitLayout`, `XmDockLayout`), lazy
  `XmTreeView`, virtual `XmDataGrid`, `XmHeaderBar`, `XmToolbar`, `XmSidebar`,
  `XmStatusBar`, `XmLabeledScale`, `XmToggleSwitch`, `XmProgressBar`, and
  modern pickers/feedback controls ([reusable components](docs/components.md)).
- **Unicode text & accessibility**: ICU/HarfBuzz/Xft Unicode shaping and
  grapheme/bidi navigation ([Unicode support](docs/unicode.md)) alongside
  native semantic providers and optional D-Bus AT-SPI2 integration
  ([accessibility](docs/accessibility.md)).
- **Modern C23 hardening & sanitizers**: Core libraries, WML/UIL, `mwm`, and
  `ckmotif-gallery` build warning-free under `--enable-hardening` in C23 mode
  with GCC and Clang, backed by ASan+UBSan, TSan, libFuzzer replay, and
  multi-architecture CI ([hardening](docs/hardening.md), [CI matrix](docs/ci.md)).

## Modern C and macOS

The toolkit, WML generators, UIL compiler, `mwm` and modern widget gallery can
be built with current Clang in C23 mode. Native macOS builds use XQuartz's
X11/Xt libraries; Linux remains supported. Use GNU Make 4.3 or newer (`gmake`
on macOS). The port fixes obsolete declarations and callback types rather than
requiring an older C language mode, and supplies real Mach-O function/data
aliases for the existing deprecated widget names.

See the [build guide](docs/build.md#modern-c-and-macos) for dependencies,
configuration commands, typed callback migration and native regression tests.
The Mac gallery test installation includes the standalone demo applications and
their runtime resources. Modern dialog action rows use comfortable minimum
button widths, with compact density and natural-size opt-out support.
Gallery-launched demos inherit its selected theme, density and scale. The
[Airport demo](docs/airport-demo.md) provides two working airports with drag,
click and keyboard flight controls.
The [gallery UI validation guide](docs/gallery-ui-validation.md) and
[modern integration qualification](docs/modern-integration-qualification.md)
cover gallery states, Xft font selection, measured controls, and
theme-transition regressions.
The [Periodic menu guide](docs/periodic-menu-actions.md) describes working
document, clipboard, search, wrapping, direction, calendar and help actions,
including local message preview and draft saving.
Native build/runtime qualification and actual macOS desktop, clipboard,
input-method and accessibility qualification are separate. The
[Markdown changelog](CHANGES.md) describes this update; `CHANGES` retains the
full historical maintenance log.

## What the maintenance work improves

The maintenance work has one consistent aim: make the existing Motif API safer
to use without changing the public programming model. Fixes are small and
reviewable, but their combined effect is visible at three levels:

For people using Motif applications, the practical result is fewer crashes,
less corrupted UI state, and more reliable behavior when dialogs, lists,
selections, drag-and-drop transfers, Unicode text, images, or widgets are
partially initialized or receive malformed input. Valid legacy behavior and
public resource names remain unchanged.

For application programmers, resource and callback boundaries now validate
widget classes, output pointers, child initialization, sizes, positions, and
allocation results before touching toolkit state. Invalid requests fail
deterministically instead of producing undefined memory access, and each fix
has focused source-contract coverage plus a short maintenance note. Resource
updates also commit replacement strings, fonts, and render tables
transactionally, so allocation failure preserves the last usable state. The
result is easier debugging and safer integration across mixed widget cohorts.

For end users, these changes accumulate into a toolkit that remains familiar
while handling multilingual labels and text, high-resolution images, dynamic
selection workflows, accessibility paths, and modern display metrics more
predictably. Small fixes run their focused regression checks before commit;
the complete automated suite is reserved for critical changes and periodic
checkpoint validation. Published maintenance commits are mirrored to both
configured development remotes with matching history.

In short, programmers get deterministic failure handling and transactional
state updates; application users get fewer hangs, corrupt redraws and lost
input; and maintainers get focused regression evidence instead of relying on
manual inspection. Remaining platform and service-specific qualification gates
are called out explicitly in the validation status rather than being implied by
the presence of a successful build.

Recent hardening also covers Container outline and selection traversal: malformed
child, parent, constraint, or node state is rejected or skipped without
disturbing valid trees. This keeps ordinary expand/collapse and selection
callbacks compatible while making partially initialized widget hierarchies
safer for both applications and embedders.

Container drag-and-drop transfers now also stop cleanly when their destination
state has expired or is malformed, preventing a stale transfer from being
dereferenced during item movement.

The historical ABI 8 cohort notes remain archived in
[validation status](docs/status.md); current ABI 9 qualification receipts
(multi-architecture GCC/Clang, ASan+UBSan, TSan, Wayland/SIMD/multihead,
libFuzzer replay, and macOS XQuartz) are tracked in
[CI coverage](docs/ci.md) and [validation status](docs/status.md).

Read the [documentation](https://cklukas.github.io/ck-core-motif/),
[build guide](https://cklukas.github.io/ck-core-motif/build.html),
[ABI policy](https://cklukas.github.io/ck-core-motif/abi.html) and
[validation status](https://cklukas.github.io/ck-core-motif/status.html).
Historical manuals remain under `doc/`. The ckdocs workflows publish the site
to GitHub Pages and the configured self-hosted Pages service.

See `COPYING` for licensing terms, `CHANGES` for earlier fork corrections and
`RELNOTES` for inherited release information.
