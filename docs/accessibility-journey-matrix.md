---
nav_exclude: true
---
# Accessibility journey and semantic coverage matrix

This matrix separates protocol-level evidence from user-observable assistive
technology behavior. A provider fixture is not a screen-reader pass by itself.

| Surface | Native/provider evidence | Real-client status | Open boundary |
| --- | --- | --- | --- |
| MenuBar, PulldownMenu, PopupMenu | Roles, names, expansion and activation fixtures pass on AArch64 | Orca announces both the pulldown menu (`fileMenu`) and right-click popup menu (`contextMenu`) and items (`Open document`, `Copy item`, `Rename item`) during open, keyboard navigation, Escape dismissal and Return activation (`run-accessibility-orca-journey.py`). | Broader multi-application popup menus and additional window managers beyond Openbox. |
| List and ListItem | Identity, names, selection, stale-target refusal, actions and reentrancy pass | Orca announces the list and both rows during a native selection change. The selected child matches the native List position. | Additional desktop and application shells. |
| Text and TextField | UTF-8 value, caret, selection, preedit and exact text-event fixtures pass | Every keyboard insertion, selection, replacement and deletion on both `XmTextField` and `XmText` matches exact AT-SPI `TextChanged` and `TextCaretMoved` offsets and payloads under Orca, alongside speech output for the current line, selection and updated title. | Speech echo for every edit command, IMEs and other screen readers. |
| Dialog and modality | `XmDialogShell` exposes `XmACCESSIBLE_DIALOG` (`16`), `XmNdialogTitle` (`XtNtitle`), `STATE_MODAL`, and `Window:Activate`/`Deactivate`; modal admission, focus/value/selection refusal, nested and destruction fixtures pass | Under Orca, activating `"Open dialog"` opens modal `Confirm archive`, emits AT-SPI `Window:Activate` for the dialog shell, exposes `GetRole == 16` and `STATE_MODAL`, announces `"Confirm archive dialog"` and `"Archive the current document?"`, and dismisses cleanly with Return. | Non-standard application dialog shells and WM policies beyond Openbox. |
| Disclosure | Role, expanded state, action and destruction fixtures pass | Orca announces expanded and collapsed transitions in `run-accessibility-orca-journey.py`. | Broad assistive-client interaction. |
| ScrollBar | Value, orientation, range and action fixtures pass | Under Orca, keyboard `Right`, `Ctrl+Right` and `Left` adjustments update AT-SPI `org.a11y.atspi.Value.CurrentValue` (`+1`, `+11`, `+10`) and emit matching `PropertyChange:accessible-value` signals while Orca announces `"Zoom level horizontal scroll bar"`. | Continuous drag adjustment and additional screen readers. |

The current installed ABI 9 cohort runs real D-Bus/AT-SPI observers and
the expanded headless Orca/eSpeak-NG journey through `run-suite.py`
(`tests/automated/run-accessibility-orca-journey.py`), and `.github/workflows/build.yml`
executes the same suite across both `ubuntu-24.04-arm` (`arm64`) and `ubuntu-24.04`
(`x86_64`) CI runners with GCC 14 and Clang 19. In addition to local Debian 13
AArch64 verification below, GitHub Actions `Build` run `50574236537` on commit
`69a7a4e855ebef410f29e1231b02019db2f4b7b4` (`2026-12-20T03:11:20Z`–`03:28:15Z`)
passed all 6/6 jobs — `Build and test (x86_64, GCC)` (`156052886516`),
`Build and test (x86_64, Clang)` (`156052886486`), `Build and test (arm64, GCC)`
(`156052886542`), `Build and test (arm64, Clang)` (`156052886449`), and
`Fuzz corpus replay` on both `x86_64` (`156052886204`) and `arm64`
(`156052886526`) — including `run-accessibility-orca-journey.py` under Orca 46 on
Ubuntu 24.04 `x86_64` and `arm64`. It still does not claim all desktop
screen-readers, candidate panels, full desktop application workflows, or
matrix-wide sanitizer exit ownership. The detailed provider and lifetime
contracts remain in `docs/accessibility.md`; aggregate admission limits remain
in `docs/status.md`.

## ABI 9 keyboard and speech journey

On Debian 13 AArch64 (`ckdev`) and in `.github/workflows/build.yml` (Ubuntu 24.04
`arm64` and `x86_64`), `tests/automated/run-accessibility-orca-journey.py`
compiles `tests/accessibility/native_controls.c` against the installed ABI 9
prefix and drives `tests/accessibility/observe_orca.py` with Orca, Speech
Dispatcher and eSpeak-NG on a private Xvfb display and AT-SPI bus. The test
verifies MenuBar pulldown menus, right-click PopupMenus, modal `XmDialogShell`
role/state/`Window:Activate` announcements, List selection, Disclosure
expansion, ScrollBar `Value` updates and `PropertyChange:accessible-value`
signals, and per-edit `TextChanged`/`TextCaretMoved` notifications on both
`XmTextField` and `XmText`. The receipt records exact library and fixture
fingerprints, keyboard steps, event payloads, speech output and synthesized PCM.

## 2026-12-20 ABI 9 native Orca/eSpeak receipt

The expanded journey ran against the freshly installed ABI 9 prefix on Debian 13
AArch64 (`ckdev`, GCC 14.2.0 `-std=c23 -O2 -g --enable-hardening --enable-xft
--enable-unicode-text --enable-atspi --enable-svg --enable-xlibre-dpi
--enable-cxx-support`), mapping `libXm.so.9.0.0`
(`e3403888f0f4a6c6300460a1b6b2cfd651dd57d68187be7d4f90b6b70901a962`). Both GCC-
and Clang-compiled `native_controls.c` fixtures passed with `orca
48.1-1+deb13u2`, `speech-dispatcher 0.12.0-5`,
`speech-dispatcher-espeak-ng 0.12.0-5`, `espeak-ng 1.52.0+dfsg-5`, and
`libatspi2.0-0t64 2.56.2-1+deb13u2`:

- Clang-compiled fixture
  (`d205cfec410ca66b2e7d241bbadd95d749f1af514512354dd00401b8f6334cc2`): completed
  in 67.74 seconds with 39 AT-SPI cache objects, 18 direct protocol calls, 217
  recorded utterances, 23/23 required speech phrases (including
  `contextMenu menu`, `Copy item`, `Rename item`, `Confirm archive dialog`,
  `Archive the current document`, and `Zoom level horizontal scroll bar`), a
  verified `Window:Activate` event on the `Confirm archive` dialog shell,
  5,277,926 bytes of synthesized PCM
  (`903797f9d92af090a3afdfe2c85ea5d6e9efb99faea2c5bde64a726efa984891`), and zero
  Orca errors.
- GCC-compiled fixture under `run-suite.py`
  (`e4153f8d6b16953f2f44da291f501a2bbdb7275aa2a633804e02d62ff29703ed`): completed
  in 68.98 seconds with 39 AT-SPI cache objects, 18 direct protocol calls, 214
  recorded utterances, 23/23 required speech phrases, a verified `Window:Activate`
  event on the `Confirm archive` dialog shell, 5,218,890 bytes of synthesized
  PCM (`cf7598d2696fbf3dc3e5fce0e8bb082b48d01da861e8cb0c91f4a8a0f14bfbcb`), and
  zero Orca errors.

Alongside it, `check-native-features.py` passed `abi`, `local-compose`,
`accessibility`, `accessibility-modality`, `scrollbar-accessibility`,
`text-events`, `text-event-faults`, `list-accessibility`, and
`menu-accessibility`, and `run-suite.py` passed 166/166 suites including
`accessibility-dialog-regression`, `accessibility-menu-regressions`,
`accessible-protocol-roles`, and `auto-atspi-bridge`.

This qualifies the expanded native-control surfaces (including PopupMenu,
modal Dialog, ScrollBar adjustments, and per-edit Text/TextField signals) on
both Debian 13 AArch64 (Orca 48) and Ubuntu 24.04 `x86_64`/`arm64` (Orca 46,
GitHub Actions run `50574236537` on `69a7a4e855ebef410f29e1231b02019db2f4b7b4`,
jobs `156052886516`, `156052886486`, `156052886542`, and `156052886449`). It
does not claim other screen readers, candidate panels, full desktop
applications, human usability, or matrix-wide sanitizer exit ownership.

## 2026-10-25 native Orca/eSpeak receipt

The bounded native-chrome journey was rerun from a fresh installed prefix on
the AArch64 `uconsole` host with `--enable-atspi --enable-xft
--enable-unicode-text`.  The observer compiled `native_controls.c` against
that prefix and verified the fixture process mapped exactly its
`libXm.so.8.0.0`.  The 37.02-second receipt reports 23 AT-SPI cache objects,
nine direct text/selection protocol calls, 113 recorded utterances, and all
required native utterances
for buttons, toggles, text fields, list/list-items, menu/menu-items,
disclosure and the horizontal scrollbar.  It produced 2,436,594 bytes of
synthesized eSpeak PCM.  Orca, Speech Dispatcher, the fixture and Openbox all
exited cleanly, and the receipt contains the executable and library SHA-256
fingerprints.

This qualifies the selected native-control journey and transport lifetime on
that installed AArch64 configuration, including bounded list-item and menu-item
announcements.  It does not promote complete List/Menu semantics across
desktop/application shells, precise edit-event echo, candidate panels, a
complete application, human usability, x86_64, other screen readers/desktops
or sanitizer ownership to supported scope.

## 2026-10-25 focused semantic rerun

The fresh installed ABI-8 cohort also passed the strict native/provider
fixtures for accessibility, text events, List and Menu (`accessibility`,
`text-events`, `list-accessibility` and `menu-accessibility`) in 19.79 seconds.
The run used the pinned corrected Xt dependency directory recorded by the
native-feature receipt and kept the exact `libXm.so.8` prefix mapping. This
extends regression evidence for the existing semantics; it does not close the
desktop/application-shell or x86_64 boundaries in the matrix above.

When extending this matrix, add a native regression for a toolkit defect first,
then rerun the actual client journey. If a service or screen-reader is absent,
record it as unavailable instead of substituting a direct provider call.
