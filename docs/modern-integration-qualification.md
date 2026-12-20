# Modern appearance integration qualification

This cohort integrates toolkit-owned modern styling, natural control geometry,
connected Notebook tabs, symmetric rounded drawing, refined scrollbars, SVG
dialog glyphs, and the gallery and Periodic demonstrations. ColorPicker provides
RGB, HSV, Lab D50 and pencil modes with shared alpha, preview, apply and revert.
Classic rendering remains available. Native consumers must rebuild for ABI 9.

The integration preserves the maintenance branch’s bounds, allocation and
callback-lifetime fixes. Native compilation also corrected invalid error returns
in UIL, missing conversion declarations, helper declaration order and duplicated
merge helpers. Redesigned controls retain teardown guards and owned label cleanup.

The full-gallery acceptance test exposed a text gap-buffer regression: after
capacity growth, replacement used the pre-growth gap size when deleting the old
range. Subsequent shorter values could leave the previous text visible. Deletion
now expands the relocated gap by the removed range. A dedicated native test
alternates empty, short and long values through growth and compaction; it
reproduced the failure before the correction.

Acceptance also covers focused-descendant Sidebar shortcuts, mandatory TabBox
scroll-arrow creation, and Column label teardown. Column constraint callbacks
and getters validate the parent Column rather than the child field. TabStack
selection initializes its child iterator after assigning the validated parent.
Scaled XYBitmap images retain their one-bit depth so XPutImage applies the GC
foreground/background mapping when drawing into a color pixmap. A native pixel
regression reproduced the previous failure and covers four scale factors.

Button focus uses concentric rounded inner and outer boundaries, maintaining
stroke thickness through all corners while preserving the button face. Native
pixel checks compare every corner at multiple scales. Variable ScrolledWindow
layout remains valid without an internal clip child, including MainWindow;
Periodic now verifies that its overview fills the available work width.

## Validation

Native qualification ran on Linux/aarch64 with Xvfb in two configurations:
Xft plus SVG, and core fonts without SVG. Xm, Mrm, UIL, the gallery and Periodic
were rebuilt together. The final incremental builds took 14.67 and 12.10 seconds;
logs identify the rebuilt inputs and relinked targets. Content fingerprints,
build start/end times and test results are retained in the
[validation record](modern-integration-validation.json).

- **80 native test groups passed**, 40 in each configuration. These cover
  control geometry, live appearance, input and destructive callbacks; ColorPicker
  modes; symmetric rounding; arrow bounds; tree connections; Notebook flaps;
  Sidebar shortcuts; Column teardown; text replacement; bitmap pixel scaling; and tab scrolling/repaint.
- Notebook coverage includes **768 configurations per font build**. Periodic
  covers eight appearance/startup variants plus invalid options and missing UID.
- ABI checks passed for native compilation, header tracking, ELF linkage and
  runtime loading of ABI 9 libXm in both configurations. Periodic additionally
  exercises the rebuilt Mrm library and UIL assets.
- **3,890 of 3,910 source-contract checks passed.** The remaining 20 failures
  were also reproduced on the pre-integration maintenance branch. Their names
  are retained in the validation record; they are not counted as passing.

- Full-gallery smoke and live appearance runs passed in both builds: **94
  available component demos and 376 live transactions per configuration**.
  The runner supports an explicit bounded watchdog. The final live runs used
  600 seconds after a 240-second attempt timed out during concurrent host
  compilation; all interaction and geometry assertions remained enabled.
- Actual verified application processes produced 12 gallery captures across
  light/dark and scaled variants, plus light/dark Periodic captures. Executable
  paths, loaded library hashes and window ownership were checked before capture.
  Visual inspection confirmed the rounded focus band and full Periodic viewport.

All 105 component documentation screenshots were refreshed from the verified
final gallery build. ColorPicker and FileSelectionBox use taller capture windows
to show their complete examples. The screenshot manifest records every image hash
and its dimensions.

## 2026-12-19 Periodic cross-application automated matrix

`tests/automated/check-periodic-appearance.c` and
`tests/automated/run-periodic-appearance.py` were extended to exercise the full
Periodic surface on both Xft/SVG and core-font/non-SVG ABI 9 builds on Debian 13
AArch64 (`ckdev`, GCC 14.2.0 `-std=c23 -O2 -g --enable-hardening`), running 28
steps per build (compile, link, 21 interactive runtime modes, and 5 CLI
error/help cases):

- **Coverage per mode:** all 11 `XmNotebook` pages (spatial dialog container,
  detail widget hierarchy, all 8 `layout*Form` pages, and the page-11
  ToggleButton editor across scales), all 16 reachable dialogs (10 UIL sample
  dialogs plus 6 `PeriodicActions` dialogs with surface-color, symbol-pixmap,
  and non-overlapping action-button checks), all 5 `menuBar` pulldown menus
  posted and dismissed via real `XTest` events plus 4 nested/dialog submenus
  and right-click `popupMenu`, `XmScale` value-readout pixel visibility above
  the slider, built-in Small/Medium/Large font menu round trips, explicit
  Xrm `large-font` overrides (16 pt Xft `renderTable` and 22 px core XLFD
  `fontList`), `1.0x`/`1.5x`/`2.0x`/`3.0x` scales (`Xft.dpi` 96/144/192/288)
  combined with `comfortable` and `compact` densities, `modern-light` /
  `modern-dark` / `high-contrast` / `classic` / `historical` modes, explicit
  color/geometry overrides, and declarative `ckCoreMotif` Xrm inheritance.
- **Defects exposed and fixed:**
  - `lib/Xm/Scale.c` (`ShowValue()`): in core-font (`!USE_XFT`) builds when
    `font_list != NULL`, `XmStringDraw()` received baseline `(x, y)` instead
    of top-left `(show_value_x, show_value_y)`, rendering `"101.7"` behind the
    scrollbar child; also guarded `tmp_str` with `#if USE_XFT` for
    `--disable-xft --enable-hardening`.
  - `lib/Xm/I18List.c` (`SetVisibleSize()`): guarded `height` with `#if USE_XFT`
    for `--disable-xft --enable-hardening`.
  - `demos/programs/periodic/periodic_layout.c`: `PeriodicSetOverviewFontFactor()`
    now re-enforces frame title, RadioBox, and header preferred widths on
    non-unit font choices so discrete core-bitmap jumps never clip headings
    (`listFrame: 134 < 135`).
  - `demos/programs/periodic/periodic_font.c`: raised the core-font pixel-size
    search ceiling from `48` to `256` so `Large` (`1.25x`) scales `18pt` titles
    at `1.5x`, `2.0x`, and `3.0x`.
  - `tests/automated/check-periodic-menu-actions.c`: fixed GCC 14
    `-Werror=misleading-indentation`; `run-periodic-menu-actions.py` passed all
    4 modes (`light`, `dark`, `scaled`, `classic`) in both builds.
- **Verified fingerprints (re-verified 2026-12-20 on final `HEAD` libraries):**
  - Xft/SVG build (`56.77 s`, `base_font_height=17`): `libXm.so.9.0.0`
    `e3403888f0f4a6c6300460a1b6b2cfd651dd57d68187be7d4f90b6b70901a962`,
    `libMrm.so.9.0.0`
    `a6d16a1672bbab9f2433d1abf2b3cd270e2fd481fff67397f50f6c4c60818110`
    (installed prefix
    `2c36c02c2afbb01822258eaf29bf3c60bb8b30b7a3e03cc3753d99b97ed8163a`),
    `periodic.uid`
    `cde8879deca4da70023966e599aa5675d781e0d08706812c13a221df513d69cd`;
    `run-periodic-menu-actions.py` (4/4 modes) and `run-modern-scale.py` also
    passed against this build.
  - Core-font/non-SVG build (`36.99 s`, `base_font_height=18`): `libXm.so.9.0.0`
    `e40718a5cd02bac5dccf8c8f004c7cdbf5b6f2eec5545e10630e1b0044331d5a`,
    `libMrm.so.9.0.0`
    `29e5286e7c8225507f42162e54bfef3c7bbce4a33cdbb954c1ca50ad807d1353`
    (installed prefix
    `63f22a1400ce1f9c74b66a59f7ba4ef50dda6f2cf007801e99392c1a468a5ced`),
    `periodic.uid`
    `1b31ef63c973f0ceebc320cedfeece08714fd166046f735b1478963e6590873c`;
    `run-periodic-menu-actions.py` (4/4 modes) and `run-modern-scale.py`
    (including `XmFONT_IS_FONTSET` value readouts) also passed against this
    build.
- **Actual-window visual inspection:** verified Periodic process captures
  (`xft-light-1x`, `xft-dark-1x`, `xft-light-2x`, and `core-light-1x` before
  and after the `Scale.c` fix) confirmed the `Scale` `"101.7"` value readout,
  connected Notebook tabs, SVG vs bitmap dialog glyphs, and clean overview
  framing.

## Scope

This is acceptance of the implemented ABI 9 appearance cohort across both
`ckmotif-gallery` and `Periodic`. Automated `x86_64` CI coverage, headless
WP-06 IME suites, WP-07 Orca/AT-SPI journeys, and sanitized WP-09 C++ support
checks are tracked in [status](status.md) and [CI](ci.md). Physical XLibre 25.1
hardware and broader non-IBus/non-Orca desktop environments remain explicit
external boundaries. Historical development checkpoints are retained in the
[overhaul plan](modern-visual-overhaul.md).
