# Continuous integration

The workflow `.github/workflows/build.yml` runs on every push to `master`, on
pull requests and on request (`workflow_dispatch`). Pushes that change only the
documentation inputs do not start it; the [documentation
workflow](build.md#hosted-documentation-workflow) handles those. The rpi4
(`ckgit`) pipeline in `.ckgit/ci.yml` pins `ckdocs` `v0.11.0`
(`fbe21b49d6c5d5afebffa3d3de745351e07c6b5e`, matching `.github/workflows/pages.yml`
and `scripts/build-docs.py`), runs the 13-target fuzz corpus replay, and triggers
a `release-packages` (`source-dist` artifact) tarball packaging step on `v*`
version tags matching `CKMOTIF_VERSION` in `configure.ac`.

## Source-contract guards

The `source-checks` job runs `python3 scripts/run-source-checks.py` on
`ubuntu-24.04` to sweep every zero-argument `tests/automated/check-*.py`
source-contract and packaging guard (including `check-extra-dist.py`,
`check-docs-nav-complete.py`, `check-gallery-manifest.py`, and all C/MWM/UIL/WML
source guards) without requiring a full toolkit build. Five parameterized
`check-*.py` scripts that require build/runtime inputs
(`check-docs-provenance.py`, `check-modern-c-generator.py`,
`check-native-features.py`, `check-prompt-geometry.py`, and
`check-symbol-aliases.py`) are exercised by their dedicated harnesses.

## Build and test

The `build-test` job runs a four-leg matrix combining `arm64`
(`ubuntu-24.04-arm`) and `x86_64` (`ubuntu-24.04`) Ubuntu 24.04 runners with
GCC 14 and Clang 19. Each run

1. configures an out-of-tree build with `--enable-hardening` at `-O2` and
   `-std=c23` (the [hardening baseline](hardening.md) describes the switch),
   with Xft, Unicode text, AT-SPI, SVG, XLibre DPI, and optional C++ support
   (`--enable-cxx-support`) and without the demos;
2. builds and installs the components `bindings`, `bitmaps`, `config`,
   `localized`, `lib`, `include`, `tools/wml`, `clients/xmbind`, `clients/uil`,
   `clients/mwm` and `demos/programs/ckmotif-gallery` (plus the `ckmotif++`
   headers and pkg-config metadata) into a private prefix, and builds
   `demos/programs/periodic` (`periodic.uid`) for the Periodic UIL tests, with
   at most six parallel jobs;
3. runs `tests/automated/run-suite.py --build-dir ...` against that prefix and
   build tree, exercising installed-prefix suites, standalone additive-widget
   and unit runners, build-tree widget/appearance tests, Periodic appearance
   and menu-action tests, headless `WP-06` IME qualification
   (`run-ime-local-compose.py`, `run-ime-ibus-service.py`), `WP-07`
   AT-SPI/Orca+eSpeak-NG native journeys (`run-accessibility-orca-journey.py`),
   and `WP-09` C++ lifecycle checks (`run-cpp-support-prototype.py`);
4. runs `tests/automated/run-cpp-support-prototype.py --cxx <compiler>
   --sanitize` (`WP-09` AddressSanitizer and UndefinedBehaviorSanitizer with
   leak detection enabled);
5. runs the component gallery qualification checks (`make check` in
   `demos/programs/ckmotif-gallery`, screenshot asset/matrix contract checks,
   `run-gallery-integration.py`, `run-gallery-integration.py --live`,
   `run-gallery-window-geometry.py`, `run-gallery-pages.py` and
   `run-gallery-dialog-shell.py`).

The driver runs the `run-*.py` scripts of `tests/automated` one at a time. The
scripts compile and link against the installed headers and libraries (and, when
`--build-dir` is passed, build-tree objects, `periodic.uid`, buffered-paint
probes wrapped in `xvfb-run`, and UIL zero-topmost compilation). Scripts that
require separate inputs (gallery binaries already tested in step 5, screenshot
capture tools, optional host fonts such as Adobe Utopia, macOS-only audits, or
standalone sanitized source harnesses run by the sanitized leg) are listed as
skipped, and the driver prints how many there were. Each script starts its own
X server or is wrapped with `xvfb-run`.
The exit status is 1 when any script that ran fails or exceeds its timeout
(900 seconds by default). Run it locally the same way:

```sh
python3 tests/automated/run-suite.py PREFIX RESULTS --build-dir BUILD --only action-icons
```

`--only` limits the run to the named tests and `--resume` continues a run that
stopped. `RESULTS/summary.tsv` has one line per script (name, status, seconds)
and `RESULTS/NAME.log` holds its output. A failed job uploads these files and the
configure and build logs as the artifact `logs-<arch>-<compiler>`.

## Core-font / non-SVG matrix

The `corefont-non-svg` job runs on `arm64` (`ubuntu-24.04-arm`) and `x86_64`
(`ubuntu-24.04`) with GCC 14 and `--disable-xft --disable-svg
--disable-unicode-text --enable-atspi --enable-xlibre-dpi --enable-hardening`.
It builds and installs the toolkit plus `demos/programs/periodic`, then runs
`run-periodic-appearance.py` (all 28 appearance/scale/DPI steps),
`run-periodic-menu-actions.py` (light, dark, scaled, and classic menu
profiles), `run-modern-scale.py` (including `XmFONT_IS_FONTSET` readouts),
`run-dialog-icons.py --expect-unavailable` (bitmap dialog fallback), and a
`-DNO_MULTIBYTE` hardened compile check on `lib/Xm/XmString.c` and
`lib/Xm/TextF.c`.

## Sanitized installed-prefix matrix

The `sanitized-prefix` job runs on `arm64` (`ubuntu-24.04-arm`) and `x86_64`
(`ubuntu-24.04`) with GCC 14 and `--enable-hardening
--enable-sanitizers=address,undefined` (`-std=c23 -O1 -g`). It installs an
isolated sanitized prefix and exercises the 5 Clang ASan+UBSan parser-bounds
suites (`run-xmstring-stream-bounds.py`, `run-resconvert-list-bounds.py`,
`run-mrm-literal-bounds.py`, `run-mrm-icon-bounds.py`,
`run-mrm-value-bounds.py`), `run-wsm-wire-validation.py`, and 44 installed
ASan+UBSan suites covering accessibility, DnD/clipboard, dialog icon precedence,
`XmToolbar`, `XmHeaderBar`, additive widgets/models, modern layout managers,
WML/UIL additive instantiation, WP-14 `<Xm/Completion.h>`, and core widget
regressions (`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`,
`ASAN_OPTIONS=halt_on_error=1:detect_leaks=0` for X11/Fontconfig/Xt external
exit allocations).

## Native Wayland, SIMD renderer, and 2-CRTC multihead matrix

The `wayland-simd-multihead` job runs inside a `debian:trixie` (Debian 13)
container on both `arm64` (`ubuntu-24.04-arm`) and `x86_64` (`ubuntu-24.04`)
where `libxcb >= 1.16`, `wayland-protocols >= 1.44`, and `labwc >= 0.8` are
available (eliminating the skips seen on Ubuntu 24.04). It builds CK Core Motif
with `--enable-wayland --enable-hardening` and executes:

- `tests/automated/run-wayland-render-simd.py` (A8 glyph-atlas and NEON/SSE2
  SIMD parity);
- `tests/automated/run-xlibre-multihead.py` (2-CRTC headless `labwc` +
  `Xwayland` RandR output-DPI qualification);
- `tests/automated/run-wayland-backend.py` (XWayland-free Wayland runtime
  backend, clipboard, DnD, IME, and scale reflow).

## ThreadSanitizer installed-prefix matrix

The `tsan-prefix` job runs inside a `debian:trixie` container on `arm64` and
`x86_64` with GCC and `--enable-wayland --enable-hardening
--enable-sanitizers=thread` (`-std=c23 -O1 -g`). It exercises
`tests/automated/run-wayland-backend.py --sanitizers thread` together with
TSan-instrumented installed-prefix runs of `toolbar`, `labeled-scale`,
`header-bar`, `tree-view-lazy`, `data-grid-virtual`, `stack-layout`,
`flex-layout`, `grid-layout`, `overlay-layout`, `split-layout`, `dock-layout`,
`uil-additive-widgets`, `ui-completion`, and `widget-regressions` (with
`halt_on_error=1:second_deadlock_stack=1` and a targeted
`deadlock:libdbus-1.so` suppression for upstream `libdbus-1` internal teardown
mutex order).

## macOS / XQuartz build and test

The `macos-xquartz` job runs on `macos-15` (Apple Silicon `arm64`, Apple Clang)
with XQuartz and Homebrew dependencies plus a matched `libXft-2.3.9` built
against Homebrew FreeType/Fontconfig and XQuartz XRender/X11. It compiles CK
Core Motif with `--enable-xft --enable-unicode-text --enable-svg
--disable-atspi --disable-printing --enable-hardening` (`-std=c23`) and runs
`tests/automated/run-modern-c-portability.py` alongside the installed-prefix
Xvfb suites (`toolbar`, `header-bar`, `labeled-scale`, `tree-view-lazy`,
`data-grid-virtual`, `stack-layout`, `flex-layout`, `grid-layout`,
`overlay-layout`, `split-layout`, `dock-layout`, `uil-additive-widgets`, and
`ui-completion`).

## Source distribution (`make distcheck`)

The `distcheck` job runs on `ubuntu-24.04` with GCC 14 and configures an
out-of-tree build with `--disable-static --enable-demos --enable-xft
--enable-unicode-text --enable-atspi --enable-svg --enable-xlibre-dpi
--enable-cxx-support --enable-hardening` (`-std=c23 -O2 -g0`), then runs
`make -j6 distcheck` with matching `DISTCHECK_CONFIGURE_FLAGS`. This gates both
source tarball packaging (`motif-2.4.0.tar.gz`, VPATH build, install/uninstall,
and distclean completeness) and strict C23 hardening of the full optional
`demos/` tree on every push.

## Fuzz corpus replay

The `fuzz-replay` job runs on both `arm64` (`ubuntu-24.04-arm`) and `x86_64`
(`ubuntu-24.04`), installing Clang 19 with libFuzzer and running

```sh
python3 tests/fuzz/run-fuzz.py --all --replay
```

Each target runs once over every file of its corpus directory without mutation
(libFuzzer `-runs=0`), built with AddressSanitizer and UndefinedBehaviorSanitizer
that stop at the first report. The corpora hold the regression input of every
fixed defect, so a failure means that a fixed defect has returned. The command
prints one line per target and exits 1 on a crash or a build failure. The runner
reads the compiler from `CLANG` and takes the X11 headers from `pkg-config` on
Linux; see `tests/fuzz/README` for the requirements and for fuzzing runs of
longer duration.
