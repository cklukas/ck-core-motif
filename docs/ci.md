# Continuous integration

The workflow `.github/workflows/build.yml` runs on every push to `master`, on
pull requests and on request (`workflow_dispatch`). Pushes that change only the
documentation inputs do not start it; the [documentation
workflow](build.md#hosted-documentation-workflow) handles those. The rpi4
(`ckgit`) pipeline in `.ckgit/ci.yml` runs the fuzz corpus replay too.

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
   headers and pkg-config metadata) into a private prefix, with at most six
   parallel jobs;
3. runs `tests/automated/run-suite.py` against that prefix, including headless
   `WP-06` IME qualification (`run-ime-local-compose.py`,
   `run-ime-ibus-service.py`), `WP-07` AT-SPI/Orca+eSpeak-NG native journeys
   (`run-accessibility-orca-journey.py`), and `WP-09` C++ lifecycle checks
   (`run-cpp-support-prototype.py`);
4. runs `tests/automated/run-cpp-support-prototype.py --cxx <compiler>
   --sanitize` (`WP-09` AddressSanitizer and UndefinedBehaviorSanitizer with
   leak detection enabled);
5. runs the component gallery qualification checks (`make check` in
   `demos/programs/ckmotif-gallery`, screenshot asset/matrix contract checks,
   `run-gallery-integration.py`, `run-gallery-integration.py --live`,
   `run-gallery-window-geometry.py`, `run-gallery-pages.py` and
   `run-gallery-dialog-shell.py`).

The driver runs the `run-*.py` scripts of `tests/automated` one at a time. The
scripts compile and link against the installed headers and libraries, so they
test what `make install` produces and not a build tree. A script is run when it
takes only the prefix and a results directory; scripts that need other inputs
(a build tree, a binary, a display) are listed as skipped, and the driver prints
how many there were. Each script starts its own X server with `xvfb-run`.
The exit status is 1 when any script that ran fails or exceeds its timeout
(900 seconds by default). Run it locally the same way:

```sh
python3 tests/automated/run-suite.py PREFIX RESULTS --only action-icons
```

`--only` limits the run to the named tests and `--resume` continues a run that
stopped. `RESULTS/summary.tsv` has one line per script (name, status, seconds)
and `RESULTS/NAME.log` holds its output. A failed job uploads these files and the
configure and build logs as the artifact `logs-<arch>-<compiler>`.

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
