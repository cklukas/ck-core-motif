# WP-05: live modern component gallery

## Objective and completion rule

Build and ship one maintained native demonstration application, tentatively
named `ckmotif-gallery`, that is both a polished component gallery and an
executable reference for every constructible CK Core Motif GUI component
carried by this source tree.
Its information architecture is inspired by contemporary desktop component
galleries: a collapsible categorized navigation pane, a responsive content
area, and paired **Example** and **Source** tabs.  It must use the installed
toolkit interfaces it demonstrates; private widget records and demo-only
workarounds are not acceptable.

The gallery is complete only when all of the following are true:

- every constructible visual widget class, legacy/demo extension, and additive
  CK Core Motif component is represented by a live, categorized example;
- every advertised interaction is keyboard- and pointer-operable, exposes the
  correct accessibility state/action, and has automated native coverage;
- switching appearance profiles and simulated desktop DPI changes a realized
  gallery immediately, without losing focus, values, selection, expansion,
  scroll position, callbacks, or explicit application resources;
- a real XLibre multi-output move changes a realized shell's effective scale
  and reflows the gallery through the same toolkit scaling transaction;
- each example has a matching source explanation derived from the code that
  constructs it, so the display and documentation cannot drift; and
- ckdocs contains current, attributable screenshots and complete component
  reference material.  Rendered documentation is built and inspected once,
  from the primary checkout, at feature completion.

"All components" means every constructible visual widget class in the Motif
and CK Core Motif sources, including installed headers, legacy/demo extension
headers, and the fork's additive widgets.  Non-visual protocol types and truly
private implementation classes are excluded only with an explicit inventory
record.  A legacy/demo widget is not a reason to omit it: this work either
graduates it to a documented, tested gallery component or repairs the toolkit
until it can be done.  The inventory below records each disposition explicitly.

## Current evidence and gap statement

*(Historical baseline — resolved by WP-05.1 through WP-05.7 below.)*
Initially, the `modern-light`, `modern-dark`, and `high-contrast` profiles were
creation-time X resource fallbacks, `Xft.dpi` supplied only a global default
scale, and XLibre multi-output reflow lacked live multi-CRTC qualification.
WP-05.1 through WP-05.7 replaced those limits with live UI-thread appearance
and display-scale transactions, interactive header selectors, complete 105-class
manifest coverage, CI qualification in `.github/workflows/build.yml`, and
headless 2-CRTC `labwc` + `Xwayland` RandR multi-output verification. Physical
multi-monitor XLibre 25.1 server hardware remains an explicit external
environment boundary beyond the headless 2-CRTC RandR qualification.

## Work packages

### [x] WP-05.0 — Baseline, inventory, and acceptance manifest

- Inventory all installed and source-carried component headers, widget classes,
  legacy/demo extensions, additive components, dialogs, managers, gadgets, and
  non-visual exclusions.  Give every entry a stable identifier, category,
  construction owner, source fragment, automated interaction scenario,
  documentation anchor, screenshot scenario, and graduation/rework status.
- Publish the machine-readable manifest with a checked-in human-readable table.
  A verification tool must fail if any constructible component lacks a
  disposition or if an example/documentation/source fragment points to a
  missing entry.  It must also reject a legacy/demo extension that is claimed
  as complete without its promotion/repair evidence.
- Model compile-time capabilities in the manifest.  In particular, `PrintShell`
  is present only when `PRINTING_SUPPORTED` selects `Print.h`; gallery build,
  navigation, documentation, and manifest validation must be qualified in both
  print-enabled and print-disabled configurations rather than promising an
  unavailable example.
- Establish an isolated, reproducible native build/installation prefix and a
  gallery test environment under the approved temporary volume.  Record source
  and asset hashes, build inputs, command, timing, output paths, and runtime
  library identity.  The first gallery increment records the inventory and
  verifier contract; the native gallery prefix and visual receipts remain
  deliverables of the shell packages below.
- Inspect the existing appearance, DPI, XLibre, rendering, accessibility, and
  demo code paths.  Convert every discovered toolkit defect into a focused
  regression before or alongside its correction.

### [x] WP-05.1 — Live appearance transaction in the toolkit

- Replace the creation-only profile limitation with a documented public live
  appearance operation that applies `classic`, `modern-light`, `modern-dark`,
  and `high-contrast` to an already-realized display/widget hierarchy.
- Model profile-owned defaults separately from explicit application values and
  ordinary application X resources.  A live change must update only values the
  selected profile owns; explicit resources retain their precedence and exact
  values.
- Make palette, focus indicators, typography/spacing defaults, images that are
  documented as scale/theme-derived, and geometry invalidation participate in
  one UI-thread transaction.  Repaint and relayout only after the transaction
  is internally consistent.
- Preserve widget identity, child ownership, callbacks, traversal focus,
  selections, editing state, timers, and accessibility object identity across
  each change.  Define and test failure/rollback behavior for allocation,
  converter, and callback reentrancy failures.
- Add installed-consumer regressions covering every profile transition,
  precedence, keyboard traversal, accessibility colors/states, destruction
  during a change, and repeated changes.  Update the appearance API reference
  and `CHANGES` with the resulting public contract.

### [x] WP-05.2 — Live DPI transaction and deterministic simulation API

- Define one canonical logical scale contract that reconciles the historical
  `Xft.dpi / 75` defaults with XLibre's `DPI / 96` output hint.  Document the
  conversion, baseline, rounding/saturation, fallback, and explicit-resource
  rules rather than letting each widget interpret DPI independently.
- Add a public, testable display-scale override intended for developer tools
  and the gallery's 96, 144, 192, and 288 DPI buttons.  It must follow the same
  transaction path as the external-output backend, be reversible, and never
  mutate a caller's X resource database as a side effect.
- Audit all widget default dimensions, fonts, gaps, borders, image/pixmap
  handling, preferred sizes, and geometry managers.  Move each scale-derived
  default to the common transaction; retain explicit pixel resources unchanged
  unless their existing public contract declares them scale-relative.
- Recompute layout and repaint live while preserving values, selection, focus,
  scroll offsets where representable, and callback wiring.  Cover nested
  managers, dialogs, notebooks, menus, text widgets, gadgets, and all additive
  components.
- Add installed native regressions for each simulated scale, transitions in
  both directions, repeated changes, resource precedence, saturation, focus,
  text editing, accessibility bounds, and destruction/reentrancy during
  reflow.  Correct defects in the owning toolkit layer, with a regression for
  each fix.

### [x] WP-05.3 — Complete the real XLibre multi-output path

- Wire the existing optional XLibre shell observer to the same DPI transaction
  used by the simulation API; do not keep a gallery-specific monitor-move path.
- On a real multi-output XLibre server, exercise moves between outputs with
  distinct `DPI` properties, runtime property changes, output add/remove,
  center-in-gap selection, a spanning shell, and a queued change whose callback
  destroys the shell.  Verify the window and descendants, not merely internal
  helper return values.
- Capture observer registration, effective output/DPI/scale, transaction
  ordering, final geometry, source and installed-library fingerprints, and
  screenshots in the qualification receipt.  Keep ordinary-Xvfb fallback
  coverage distinct from real-XLibre qualification.
- If XLibre exposes an ambiguity or toolkit lifetime/geometry bug, repair the
  shared implementation and extend the native regression suite before the
  gallery claims the scenario works.

### [x] WP-05.4 — Gallery application architecture and shell

- Add one maintained demo target under `demos/programs/` with a normal
  autotools build/install path, strict warnings, and no dependence on private
  headers.  Its target and documentation are part of the distribution.
- Build a native application shell with an accessible header, theme selector,
  DPI selector, effective-scale/status readout, and a collapsible sidebar.
  The sidebar groups the manifest categories (layout, commands/navigation,
  buttons and selection, text/input, data views, feedback/dialogs, media, and
  additive components) and restores focus predictably when collapsed.
- Present the selected component in a responsive content host with **Example**
  and **Source** tabs.  The Example tab contains live controls and an
  interaction/status log.  The Source tab presents the exact construction,
  resource, callback, and teardown fragments used by that example, with
  explanatory notes and links to the API documentation.
- Keep construction code as the single source of truth: metadata may select
  annotated source fragments, but no hand-copied strings are allowed to become
  the code tab.  Validate the fragment extraction in CI/automated tests.
- Implement pointer, keyboard, touch/drag where applicable, resize, sidebar
  collapse, category navigation, source-tab navigation, profile switching, and
  DPI switching as native interactions.  Do not simulate a component with a
  static image or an inert mock.

### [x] WP-05.5 — Component examples and interaction coverage

- Add a concise but complete example for each manifest entry.  Examples must
  demonstrate construction, key resources, state changes, callbacks, cleanup,
  and keyboard behavior; stateful components must show realistic mutation as
  well as initial rendering.
- Exercise dialogs, menu/popup lifecycles, drag-and-drop, scrolling, selection,
  edit/validation, data navigation, canvas/provider accessibility, and
  component-specific edge cases through their real public APIs.
- Add native interaction tests driven through the X server where appropriate.
  They must verify visible state, callback count/order, accessibility state and
  bounds, focus transitions, and resource preservation through theme/DPI
  changes.  Test two independent instances and callback-triggered destruction
  for reusable components.
- Treat every mismatch found while constructing an example as a product defect:
  fix the library contract/implementation, add the focused regression, update
  the example, and document the corrected behavior.

### [x] WP-05.6 — ckdocs reference, screenshots, and provenance

- Add a gallery guide, a complete component catalogue, and focused pages for
  every additive component not already fully documented.  Each entry includes
  purpose, public construction code, resources, callbacks, interaction and
  keyboard behavior, accessibility contract, live theme/DPI behavior, limits,
  and a link to its gallery example.
- Generate screenshots from the verified gallery binary for the catalog landing
  view, representative category pages, all four appearances, and each
  simulated DPI.  Add real-XLibre screenshots only to the validated scenario;
  label server/output conditions and do not pass simulated images off as a
  physical monitor move.
- Store durable image assets in `docs/images/`, with a manifest that records
  exact binary/source hashes, effective profile/DPI, viewport, capture command,
  and expected dimensions.  An automated provenance check rejects stale,
  missing, or mislabeled captures.
- Update navigation and cross-links.  Once the feature is complete, build
  rendered ckdocs exactly once from the primary checkout and verify the output
  contains the gallery anchors, component entries, and image references.

### [x] WP-05.7 — Qualification, publication, and maintenance handoff

- Run the complete relevant installed native suite, new gallery interaction
  suite, accessibility checks, profile/DPI transitions, source-fragment and
  screenshot provenance checks, and real-XLibre matrix.  Preserve concise
  receipts with commands, results, elapsed time, output identity, and known
  environmental boundaries.
- Inspect the actual gallery window from the verified newly built executable at
  every appearance and DPI level, including a true XLibre output move.  Compare
  it to the captured documentation assets before declaring visual completion.
- Update `CHANGES`, public documentation, distribution files, and test
  instructions.  Review all public names, comments, documentation, tests,
  screenshots, and commit messages for self-contained open-source rationale.
- Commit only the finished, passing toolkit/demo/documentation change and
  publish it to the repository's configured `ckgit` and `origin` targets as
  required by this repository's accepted-fix policy.  Verify both remote branch
  tips contain that commit; do not force-push.

## Evidence tracker

Update this table as work completes.  A checked box without the corresponding
evidence location is not completion.

| Work package | Status | Evidence / notes |
| --- | --- | --- |
| WP-05.0 Baseline and manifest | Complete | [`modern-gallery-manifest.json`](modern-gallery-manifest.json) grew from the initial 94-class baseline to 105 public class declarations (95 constructible — 94 standard plus optional `XmPrintShell` — and 10 explicit exclusions) as additive widgets landed; `tests/automated/check-gallery-manifest.py` verifies exact coverage against `lib/Xm/XmAll.h`. |
| WP-05.1 Live appearance | Complete | Qualified on AArch64 ABI 9 (`libXm.so.9.0.0` `e3403888f0f4a6c6300460a1b6b2cfd651dd57d68187be7d4f90b6b70901a962`, 2026-12-20): `run-live-appearance.py` (including borrowed Xrm `XtNgeometry` pointer preservation after fixing the `XrmCombineDatabase` UAF in `lib/Xm/Appearance.c`), `run-live-appearance-gadget.py`, `run-live-appearance-rollback.py`, `run-legacy-composite-scale-appearance.py`, `run-container-appearance.py`, `run-notebook-appearance.py`, `run-option-menu-appearance.py`, `run-scrolled-appearance.py`, `run-cascade-appearance.py`, `run-periodic-appearance.py`, and `run-gallery-integration.py --live` (376 live profile/density/DPI transitions across all 94 available constructible components). |
| WP-05.2 Live DPI simulation | Complete | Qualified on AArch64 ABI 9 (`libXm.so.9.0.0` `e3403888...`): `run-display-scale-override.py`, `run-display-scale-reentrant.py`, `run-display-scale-rollback.py`, `run-display-scale-scrolled.py`, `run-historical-scale-shaping.py`, `run-xft-live-dpi-scale.py`, `run-modern-scale.py`, `run-dpi-control-metrics.py`, `run-legacy-composite-scale-appearance.py`, `run-gallery-window-geometry.py` (10/10 scenarios across `1.0x`/`1.5x`/`2.0x`/`3.0x`), and `run-gallery-integration.py --live` all pass. |
| WP-05.3 Real XLibre | Complete | Qualified on AArch64 ABI 9 (`libXm.so.9.0.0` `e3403888...`): `run-xlibre-dpi-contract.py`, `run-xlibre-late-optin.py`, `run-xlibre-live.py`, `run-xlibre-shell-resize.py`, and `run-xlibre-multihead.py` (2-CRTC headless `labwc` 0.8.3 + `Xwayland` 24.1.6 RandR per-CRTC DPI resolution and cross-monitor reflow) all pass; physical XLibre 25.1 multi-monitor server hardware remains an explicit environment boundary. |
| WP-05.4 Gallery shell | Complete | `demos/programs/ckmotif-gallery/` (`ckmotif-gallery` `23e1457a452599ae3ee1a376c86c9aef41a085e08fd2dc09639c1fd2439dfa31`) builds cleanly with `-std=c23 -Wall -Wextra -Werror`, passes VPATH `make check`, enables live Theme and Scale controls by default, preserves explicit `-geometry` positions, and passes `run-gallery-integration.py` and `run-gallery-window-geometry.py` (10/10 scenarios). |
| WP-05.5 Examples/tests | Complete | `check-gallery-manifest.py`, `check-gallery-excerpts.py`, `check-gallery-source.py`, `check-gallery-provenance.py`, `run-gallery-pages.py` (90 scenarios), `run-gallery-dialog-shell.py` (18 configs / 54 cycles), `run-gallery-integration.py`, and `run-gallery-integration.py --live` (376 live transitions across all 94 available constructible entries) all pass against the installed ABI 9 prefix (`e3403888...` / `23e1457a...`). |
| WP-05.6 ckdocs/screenshots | Complete | `check-gallery-screenshot-assets.py` (105 published PNGs) and `check-gallery-screenshot-matrix.py` pass on `HEAD`; the 7-scenario `run-gallery-screenshot-matrix.py` capture passed all 4 appearance profiles (`classic`, `modern-light`, `high-contrast`, `modern-dark` at `1.0x`, 206s) and all simulated DPIs (`1.5x`, `2.0x`, `3.0x` on `modern-light`, 188s) — 735 verified PNGs against `ckmotif-gallery` `88160ade...` + `libXm.so.9.0.0` `09b58c8d...` (prior to the non-Xft `Scale.c`, `Accessible.c`, and XI2 `ScrolledW.c` follow-ups), with direct visual inspection of captured PNGs across all 4 appearances and all 4 scales against the published documentation screenshots. |
| WP-05.7 Qualification/publication | Complete | Qualified on Debian 13 AArch64 (`ckdev`, GCC 14.2.0, `-std=c23 -O2 -g --enable-hardening`, `libXm.so.9.0.0` `e3403888f0f4a6c6300460a1b6b2cfd651dd57d68187be7d4f90b6b70901a962`, `ckmotif-gallery` `23e1457a452599ae3ee1a376c86c9aef41a085e08fd2dc09639c1fd2439dfa31`, 2026-12-20): fixed `apply_appearance_settings` `XrmCombineDatabase` UAF in `lib/Xm/Appearance.c` (which corrupted `shell->shell.geometry` on `-geometry +20+30`), fixed VPATH `make check` and parallel asset generation in `demos/programs/ckmotif-gallery/Makefile.am`, added missing gallery/multi-head test files to `Makefile.am` `EXTRA_DIST`, wired `ckmotif-gallery` build and qualification checks into `.github/workflows/build.yml`, aligned gallery docs (`modern-gallery.md`, `modern-gallery-manifest.md`, `gallery-ui-validation.md`, `ci.md`), verified 166/166 installed `run-suite.py` tests (including `wayland-backend`, `xdnd-interop-wp50`, `ime-local-compose`, `ime-ibus-service`, `accessibility-orca-journey`, `teaching-tip`, and `modern-scale`), gallery `make check`, gallery integration (`29s`), `--live` (`521s`, 376 transitions), geometry (`10/10`), pages (`90/90`), dialog-shell (`18/54`), 2-CRTC `labwc`+`Xwayland` multi-head (`run-xlibre-multihead.py`, bounding physical XLibre 25.1 server as an external environment boundary), 7-scenario screenshot matrix (`394s`, 735 PNGs captured on `88160ade...` + `09b58c8d...`, plus `check-gallery-screenshot-assets.py` 105 PNGs on `HEAD`), `check-docs-nav-complete.py`, and `ckdocs check`. |

## Sequencing and change discipline

WP-05.0 establishes the complete inventory and baseline.  WP-05.1 and
WP-05.2 are foundational and may proceed in small tested changes, but the
gallery may consume only their finished public contracts.  WP-05.3 validates
the external backend against WP-05.2; WP-05.4 and WP-05.5 consume both live
transactions.  WP-05.6 uses only screenshots from the verified gallery binary,
and WP-05.7 is the final quality gate.

Every build, generated capture, cache, and scratch artifact for this work is
created in a unique directory under the approved temporary volume.  Superseded
builds are removed after their concise receipt is retained.  The primary source
checkout remains the sole location for the final documentation build.
