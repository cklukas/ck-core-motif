---
layout: home
hero:
  name: CK Core Motif
  text: The maintained native Xt widget toolkit
  tagline: >
    CK Core Motif is a maintained fork of the Motif native Xt widget toolkit
    (native ABI epoch 9). It preserves Motif's widget, resource, and callback
    model while adding a native Wayland runtime backend, live modern appearance
    profiles and DPI scaling, Unicode text and AT-SPI accessibility, lazy and
    virtual data views, six modern layout managers, and a 113-class component
    gallery.
  image:
    src: images/sun-workstation-hero.png
    alt: Pixel-art Sun workstation displaying a classic CDE and Motif desktop.
  actions:
    - text: Build the toolkit
      link: build.md
      theme: brand
    - text: Explore components
      link: components.md
    - text: Component gallery
      link: modern-gallery.md
    - text: View CK Core CDE
      link: https://cklukas.github.io/ck-core-cde/
    - text: View CK Core Apps
      link: https://cklukas.github.io/ck-core-apps/
features:
  - icon: ":toolbox:"
    title: Native Xt widgets & layouts
    details: 113 catalogued widget classes, including additive controls, lazy/virtual views, and six modern layout managers (Stack, Flex, Grid, Overlay, Split, Dock).
    link: components.md
  - icon: ":art:"
    title: Appearance profiles & HiDPI
    details: Live classic, modern-light, modern-dark, and high-contrast profiles with density presets, semantic palette tokens, SVG icons, and live DPI scaling.
    link: appearance-profiles.md
  - icon: ":window:"
    title: Native Wayland & X11
    details: Standard X11/XQuartz transport plus an optional XWayland-free native Wayland runtime backend built into libXm.
    link: wayland-backend.md
  - icon: ":capital_abcd:"
    title: Unicode text
    details: Explicit byte, scalar, grapheme, and visual-position behavior throughout the ICU/HarfBuzz/Xft text stack.
    link: unicode.md
  - icon: "♿"
    title: Native accessibility
    details: Semantic providers and optional AT-SPI2 D-Bus integration without replacing the Xt model.
    link: accessibility.md
  - icon: ":white_check_mark:"
    title: Hardened & validated
    details: C23 hardening, ASan/UBSan/TSan and libFuzzer suites, cross-architecture CI, and documented qualification evidence.
    link: status.md
  - icon: ":desktop_computer:"
    title: CK Core CDE
    details: See the maintained Common Desktop Environment built and tested with CK Core Motif.
    link: https://cklukas.github.io/ck-core-cde/
  - icon: ":desktop_computer:"
    title: CK Core Apps
    details: See the native desktop applications built on CK Core Motif and integrated with CK Core CDE.
    link: https://cklukas.github.io/ck-core-apps/
  - icon: ":file_folder:"
    title: ck-core-fs-lib
    details: See the headless, cross-platform filesystem engine and stable C ABI available to native CK Core clients.
    link: https://cklukas.github.io/ck-core-fs-lib/
---

The development **2.4.0 / native ABI epoch 9** cohort (`libXm.so.9`,
`libMrm.so.9`, `libUil.so.9` on ELF; `libXm.9.dylib` on macOS) is a deliberate
binary break. Its headers and libraries must be installed together, and every
native consumer must be rebuilt. It is not a drop-in replacement for
`libXm.so.4` or earlier ABI epochs. Read the [ABI policy](abi.md) before
selecting a development prefix.

These pages describe this fork's APIs, architecture, and maintenance work. The
historical manuals and demos remain in the repository's `doc/` and `demos/`
directories; this site does not regenerate or import that entire historical
collection.

- [Build and install](build.md) into an isolated prefix (Linux and macOS/XQuartz, C23 hardening, and sanitizers).
- [Native Wayland backend](wayland-backend.md) runs Motif clients directly on Wayland compositors without XWayland.
- [Appearance profiles](appearance-profiles.md) and [live display scaling](display-scale-override.md) switch themes, density, and DPI live.
- [Component gallery](modern-gallery.md) (`ckmotif-gallery`, 113 classes) and [reusable components](components.md) cover additive controls, lazy/virtual [TreeView](tree-view.md) and [DataGrid](data-grid.md), and the six layout managers ([Stack](stack-layout.md), [Flex](flex-layout.md), [Grid](grid-layout.md), [Overlay](overlay-layout.md), [Split](split-layout.md), [Dock](dock-layout.md)).
- [Unicode text](unicode.md) distinguishes bytes, scalars, graphemes, and visual positions.
- [Accessibility](accessibility.md) describes native semantic providers and optional AT-SPI2.
- [Validation status](status.md) and [CI matrix](ci.md) distinguish implemented source from verified platforms and sanitizers.
- [Reference by topic](reference-overview.md), [maintenance overview](maintenance-overview.md), [MWM overview](mwm-overview.md), and [fork history](history.md) index detailed notes.

The toolkit follows the licensing terms in the repository's `COPYING` file.

See the [simple drag and drop demo](simpledrop.md) and
[DNDDemo drawing and color transfers](dnd-demo.md) for mouse gestures and validation.
