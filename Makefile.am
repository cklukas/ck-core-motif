datadir = ${prefix}/share/Xm/doc

#data_DATA = BUGREPORT COPYRIGHT.MOTIF COPYING \
#            README RELEASE RELNOTES

EXTRA_DIST = scripts/macos-font-libs.sh scripts/macos-pkg-libdirs.sh \
 tests/automated/check-macos-font-cohort.py tests/automated/check-macos-pkg-libdirs.py \
 tests/automated/native_macos_fonts.py \
 tests/automated/check-periodic-menu-actions.c tests/automated/run-periodic-menu-actions.py \
 docs/periodic-menu-actions.md docs/validation/periodic-menu-actions-20261102.json \
 tests/accessibility/scrollbar.c tests/accessibility/observe_scrollbar.py \
              tests/accessibility/modality.c tests/accessibility/selection_reentrancy.c \
              tests/accessibility/provider.c tests/accessibility/observe.py tests/accessibility/README.md \
              tests/accessibility/native_controls.c tests/accessibility/observe_orca.py \
              tests/accessibility/lifecycle.c tests/accessibility/native_geometry.c \
              tests/accessibility/tree_bus.c tests/accessibility/observe_tree.py \
             BUGREPORT \
             COPYING \
             README RELEASE RELNOTES \
             INSTALL.configure Makefile.imake-pure

MAINTAINERCLEANFILES = Makefile.in \
             configure libtool \
             config.guess \
             config.sub \
             config.log \
             ltconfig ltmain.sh \
             aclocal.m4 \
             config.h.in \
             install-sh \
             missing mkinstalldirs \
             compile

SUBDIRS	= bindings bitmaps \
             config \
             localized \
             lib \
             include \
             tools \
             clients \
             doc \
             demos
AUTOMAKE_OPTIONS = 1.4
ACLOCAL_AMFLAGS = -I .

# Focused fork manual; historical reference sources remain in doc/.
EXTRA_DIST += README.md ABI.md ckdocs.yml scripts/build-docs.py \
              scripts/build-xt-dependency.py patches/libXt-incr-lifetime.patch \
              tests/automated/check-docs-workflow-scope.py \
              tests/automated/check-docs-nav-complete.py \
	      tests/automated/check-xmstring-charset-null.py \
	      tests/automated/check-xmstring-clone-allocation.py \
	      tests/automated/check-xmstring-new-line-allocation.py \
	      tests/automated/check-parse-mapping-args.py \
	      tests/automated/check-parse-table-free-null.py \
	      tests/automated/check-next-character-inputs.py \
	      tests/automated/check-scrollframe-nav-growth.py \
	      tests/automated/check-scrollframe-nav-remove.py \
	      tests/automated/check-scrollframe-remove-callback.py \
	      tests/automated/check-protocol-manager-removal.py \
	      tests/automated/check-protocol-callback-allocation.py \
	      tests/automated/check-protocol-null-slots.py \
	      tests/automated/check-protocol-lookup-null-slots.py \
	      tests/automated/check-protocol-publication-null-slots.py \
	      tests/automated/check-label-baseline-outputs.py \
	      tests/automated/check-widget-geometry-inputs.py \
	      tests/automated/check-icong-geometry-traits.py \
	      tests/automated/check-mwm-function-index-bounds.py \
	      tests/automated/check-mwm-function-input-pointers.py \
	      tests/automated/check-mwm-client-metadata-inputs.py \
	      tests/automated/check-mwm-draw-string-length.py \
	      tests/automated/check-mwm-startup-icon-inputs.py \
	      tests/automated/check-mwm-session-save-inputs.py \
	      tests/automated/check-mwm-event-parser-inputs.py \
	      tests/automated/check-mrm-per-display-open-parameters.py \
	      tests/automated/check-mrm-widget-fetch-parameters.py \
	      tests/automated/check-mrm-fetch-set-values-icon-arguments.py \
	      tests/automated/check-mrm-fetch-set-values-argument-count.py \
	      tests/automated/check-mrm-fetch-set-values-failure-cleanup.py \
	      tests/automated/check-mrm-deferred-bitmap-arguments.py \
	      tests/automated/check-mwm-help-argument-bounds.py \
	      tests/automated/check-mwm-exec-multibyte-delimiter.py \
	      tests/automated/check-mwm-panelist-function-arguments.py \
	      tests/automated/check-label-display-rect-outputs.py \
	      tests/automated/check-label-margins-inputs.py \
	      tests/automated/check-label-drag-icon-input.py \
	      tests/automated/check-geo-kid-allocation.py \
	      tests/automated/check-geo-set-kid-input.py \
	      tests/automated/check-geo-equal-inputs.py \
	      tests/automated/check-geo-clear-areas-input.py \
	      tests/automated/check-geo-load-values-input.py \
	      tests/automated/check-geo-count-kids-input.py \
	      tests/automated/check-geo-reply-yes-inputs.py \
	      tests/automated/check-geo-request-input.py \
	      tests/automated/check-geo-setup-kid-input.py \
	      tests/automated/check-screen-cursor-cache-input.py \
	      tests/automated/check-screen-delete-child-input.py \
	      tests/automated/check-screen-insert-child-input.py \
	      tests/automated/check-screen-icon-inputs.py \
	      tests/automated/check-screen-pixmap-cache-input.py \
	      tests/automated/check-screen-null-cursor-input.py \
	      tests/automated/check-screen-menu-cursor-input.py \
	      tests/automated/check-screen-unpost-behavior-input.py \
	      tests/automated/check-screen-font-unit-input.py \
	      tests/automated/check-screen-per-screen-getters.py \
	      tests/automated/check-screen-default-glyph-input.py \
	      tests/automated/check-screen-getxm-null.py \
	      tests/automated/check-icon-control-info-outputs.py \
	      tests/automated/check-desktop-color-cells-capacity.py \
	      tests/automated/check-hash-index-width.py \
	      tests/automated/check-trait-hash-portability.py \
	      tests/automated/check-trait-replacement.py \
	      tests/automated/check-reptype-getid-null.py \
	      tests/automated/check-reptype-converter-inputs.py \
	      tests/automated/check-traversal-focus-inputs.py \
	      tests/automated/check-traversal-widget-inputs.py \
	      tests/automated/check-traversal-focus-entry-inputs.py \
	      tests/automated/check-traversal-active-item-shell.py \
	      tests/automated/check-traversal-query-inputs.py \
	      tests/automated/check-traversal-geometry-inputs.py \
	      tests/automated/check-traversal-public-inputs.py \
	      tests/automated/check-tab-group-mutators.py \
	      tests/automated/check-visibility-region-allocation.py \
	      tests/automated/check-name-compare-inputs.py \
	      tests/automated/check-string-entity-inputs.py \
	      tests/automated/check-primitive-converter-inputs.py \
	      tests/automated/check-xmstring-converter-inputs.py \
	      tests/automated/check-fontlist-converter-inputs.py \
	      tests/automated/check-numeric-converter-inputs.py \
	      tests/automated/check-table-converter-inputs.py \
	      tests/automated/check-atom-list-converter-inputs.py \
	      tests/automated/check-unit-converter-inputs.py \
	      tests/automated/check-pixel-converter-inputs.py \
	      tests/automated/check-resconvert-portability.py \
	      tests/automated/check-select-color-converter-inputs.py \
	      tests/automated/check-tablist-converter-inputs.py \
	      tests/automated/check-render-table-converter-inputs.py \
	      tests/automated/check-converter-destructors.py \
	      tests/automated/check-integer-parser-overflow.py \
	      tests/automated/check-named-table-converter-inputs.py \
              tests/automated/check-docs-provenance.py tests/automated/check-makestrs-comments.py \
              tests/automated/check-native-features.py \
              tests/Toolkit/ABI/cohort.c tests/Toolkit/Im/preedit_ranges.c \
              tests/Toolkit/Im/service.c tests/Toolkit/Im/service.py \
              tests/Toolkit/CutPaste/clipboard_unicode.c tests/Toolkit/CutPaste/clipboard_unicode.py \
              tests/Toolkit/CutPaste/clipboard_lifetime.py \
              tests/Toolkit/Unicode/layout.c tests/Toolkit/Unicode/line_context.c \
              tests/Toolkit/Unicode/incremental_map.c tests/Toolkit/Unicode/incremental_widgets.c \
              tests/Toolkit/Im/preedit_state.c \
              tests/Toolkit/Unicode/incremental_layout.c \
              tests/Toolkit/Unicode/text_unicode.c tests/Toolkit/Unicode/large_text.c \
              tests/disclosure/widget.c tests/disclosure/observe.py \
              WIDGET_REVIEW.md tests/headers/cxx20.cpp \
              tests/automated/check-dpi.c tests/automated/check-list-unicode.c \
              tests/automated/check-spinbox.c tests/automated/run-widget-regressions.py \
              tests/automated/check-wmd.py \
              docs/index.md docs/history.md docs/status.md docs/build.md \
              docs/abi.md docs/unicode.md docs/accessibility.md \
              docs/components.md docs/disclosure.md docs/documentation.md \
              docs/maintenance-overview.md docs/mwm-overview.md \
              docs/modern-gallery-work-plan.md docs/modern-gallery-manifest.md \
              docs/modern-gallery-manifest.json docs/modern-gallery.md \
              docs/modern-gallery-components.md docs/gallery-ui-validation.md \
              tests/automated/generate-gallery-catalogue.py \
              tests/automated/check-gallery-manifest.py \
              tests/automated/check-gallery-source.py \
              tests/automated/check-gallery-excerpts.py \
              tests/automated/check-gallery-provenance.py \
              tests/automated/check-gallery-disclosure-state.py \
              tests/automated/check-gallery-live-examples.py \
              tests/automated/check-gallery-narrowing-guards.py \
              tests/automated/check-gallery-page-padding.py \
              tests/automated/check-gallery-real-examples.py \
              tests/automated/check-gallery-startup-profile.py \
              tests/automated/check-flyout-gallery.c \
              tests/automated/run-flyout-gallery.py \
              tests/automated/run-gallery-integration.py \
              tests/automated/run-gallery-screenshots.py \
              docs/display-scale-override.md \
              .gitattributes .ckgit/build-commit .ckgit/ci.yml .github/workflows/pages.yml

EXTRA_DIST += tests/automated/check-doc-overviews.py
EXTRA_DIST += tests/automated/check-desktop-color-cells-allocation.py \
              docs/desktop-color-cells-allocation.md
EXTRA_DIST += tests/automated/check-mwm-db-name-allocation.py \
              docs/mwm-db-name-allocation.md
EXTRA_DIST += tests/automated/check-mwm-action-arg-realloc.py \
              docs/mwm-action-arg-reallocation.md
EXTRA_DIST += tests/automated/check-mwm-session-command-rollback.py \
              docs/mwm-session-command-rollback.md
EXTRA_DIST += tests/automated/check-mwm-bindings-path-size.py \
              docs/mwm-bindings-path-size.md
EXTRA_DIST += tests/automated/check-mwm-session-string-size.py \
              docs/mwm-session-string-size.md
EXTRA_DIST += tests/automated/check-mwm-iconbox-duplication.py \
              docs/mwm-iconbox-geometry-ownership.md
EXTRA_DIST += tests/automated/check-mwm-preprocess-command-bounds.py \
              docs/mwm-preprocess-command-bounds.md
EXTRA_DIST += tests/automated/check-mwm-network-path-size.py \
              docs/mwm-network-path-size.md
EXTRA_DIST += tests/automated/check-mwm-display-string-bounds.py \
              docs/mwm-display-string-bounds.md
EXTRA_DIST += tests/automated/check-mwm-identity-basename.py \
              docs/mwm-identity-basename.md
EXTRA_DIST += tests/automated/check-mwm-binding-buffer-size.py \
              docs/mwm-binding-buffer-size.md
EXTRA_DIST += tests/automated/check-mwm-menu-array-bounds.py \
              docs/mwm-menu-array-bounds.md

# Keyboard activation lifetime regression.
EXTRA_DIST += tests/automated/check-button-timers.c docs/button-timers.md

# WP-16 additive binary switch widget and installed consumer contract.
EXTRA_DIST += tests/automated/check-toggle-switch.c tests/automated/run-toggle-switch.py
EXTRA_DIST += tests/automated/check-progress-bar.c tests/automated/run-progress-bar.py \
              docs/progress-bar.md
EXTRA_DIST += tests/automated/check-spinner.c tests/automated/run-spinner.py \
              docs/spinner.md
EXTRA_DIST += tests/automated/check-number-box.c tests/automated/run-number-box.py
EXTRA_DIST += tests/automated/check-stepper.c tests/automated/run-stepper.py \
              docs/stepper.md
EXTRA_DIST += tests/automated/check-flyout.c tests/automated/run-flyout.py \
              docs/flyout.md
EXTRA_DIST += tests/automated/check-color-picker.c tests/automated/run-color-picker.py
EXTRA_DIST += tests/automated/check-rating-control.c tests/automated/run-rating-control.py

EXTRA_DIST += tests/automated/check-info-bar.c tests/automated/run-info-bar.py \
              docs/info-bar.md
EXTRA_DIST += tests/automated/check-breadcrumb-bar.c tests/automated/run-breadcrumb-bar.py
EXTRA_DIST += tests/automated/check-tree-view.c tests/automated/run-tree-view.py \
              docs/tree-view.md
EXTRA_DIST += tests/automated/check-calendar.c tests/automated/run-calendar.py \
              docs/calendar.md
EXTRA_DIST += docs/date-picker.md tests/automated/check-date-picker.c \
              tests/automated/run-date-picker.py
EXTRA_DIST += docs/time-picker.md tests/automated/check-time-picker.c \
              tests/automated/run-time-picker.py
EXTRA_DIST += tests/automated/check-segmented-control.c \
              tests/automated/run-segmented-control.py
EXTRA_DIST += docs/data-grid.md tests/automated/check-data-grid.c \
              tests/automated/run-data-grid.py

EXTRA_DIST += tests/automated/check-paned-keyboard.c docs/paned-keyboard.md
EXTRA_DIST += tests/automated/check-auto-atspi-bridge.c tests/automated/run-auto-atspi-bridge.py
EXTRA_DIST += tests/automated/check-live-appearance-sync.py

EXTRA_DIST += tests/automated/check-combo-delete.c docs/combo-deletion.md

EXTRA_DIST += tests/automated/check-datafield-wcs.c docs/datafield-wide-text.md

# UIL debug listing regression.
EXTRA_DIST += tests/automated/check-uil-listing.py docs/uil-listing.md
EXTRA_DIST += tests/automated/run-uil-debug-runtime.py
EXTRA_DIST += tests/automated/check-uil-source-path-copy.py \
              tests/automated/run-uil-source-path-copy-unit.py
EXTRA_DIST += tests/automated/check-uil-machine-code-inputs.py \
              tests/automated/run-uil-machine-code-inputs-unit.py \
              docs/uil-machine-code-inputs.md
EXTRA_DIST += tests/automated/check-uil-machine-word-format.py
EXTRA_DIST += tests/automated/check-uil-source-cache-copy.py
EXTRA_DIST += tests/automated/check-wml-keyword-buffer-bounds.py
EXTRA_DIST += tests/automated/check-wml-grammar-token-bounds.py
EXTRA_DIST += tests/automated/check-wml-string-allocation.py
EXTRA_DIST += tests/automated/check-wml-diagnostic-bounds.py
EXTRA_DIST += tests/automated/check-wml-class-mask-bounds.py
EXTRA_DIST += tests/automated/check-wml-charset-name-bounds.py
EXTRA_DIST += tests/automated/check-wml-lexer-copy-failure.py
EXTRA_DIST += tests/automated/check-wml-handle-list-allocation.py
EXTRA_DIST += tests/automated/check-wmldb-length-allocation.py
EXTRA_DIST += tests/automated/check-wml-syntax-builder-allocation.py
EXTRA_DIST += tests/automated/check-wml-handle-list-name-copy.py
EXTRA_DIST += tests/automated/check-wml-resolver-allocation.py
EXTRA_DIST += tests/automated/check-wml-symbol-code-width.py
EXTRA_DIST += tests/automated/check-wml-token-id-bounds.py
EXTRA_DIST += tests/automated/check-wml-output-format-safety.py
EXTRA_DIST += tests/automated/run-tabbed-stack-copy-unit.py
EXTRA_DIST += tests/automated/run-container-tab-pool-unit.py
EXTRA_DIST += tests/automated/run-list-unicode-regressions.py
EXTRA_DIST += tests/automated/run-text-property-ownership-unit.py
EXTRA_DIST += tests/automated/run-xmstring-stream-length-unit.py
EXTRA_DIST += tests/automated/run-scrolled-list-constructor-unit.py
EXTRA_DIST += tests/automated/check-uil-diagnostic-location-bounds.py
EXTRA_DIST += tests/automated/check-uil-output-bounds.py
EXTRA_DIST += tests/automated/check-mwm-image-path-bounds.py
EXTRA_DIST += tests/automated/check-mwm-image-path-allocation.py
EXTRA_DIST += tests/automated/check-filesb-qualified-mask-allocation.py docs/motif-filesb-qualified-mask.md
EXTRA_DIST += tests/automated/check-filesb-value-buffer-allocation.py docs/motif-filesb-value-buffer.md
EXTRA_DIST += tests/automated/check-filesb-filter-mask-update.py docs/motif-filesb-filter-mask-update.md
EXTRA_DIST += tests/automated/check-filesb-resource-filter-mask.py docs/motif-filesb-resource-filter-mask.md
EXTRA_DIST += tests/automated/check-filesb-item-filter-allocation.py docs/motif-filesb-item-filter.md
EXTRA_DIST += tests/automated/check-dialog-name-bounds.py docs/dialogshell-name-allocation-width.md
EXTRA_DIST += tests/automated/check-mwm-exclusion-allocation.py
EXTRA_DIST += tests/automated/check-mwm-menu-name-allocation.py
EXTRA_DIST += tests/automated/check-mwm-menu-spec-allocation.py
EXTRA_DIST += tests/automated/check-mwm-exclusion-copy-allocation.py
EXTRA_DIST += tests/automated/check-mwm-menu-spec-copy-allocation.py
EXTRA_DIST += tests/automated/check-mwm-menu-item-copy-allocation.py
EXTRA_DIST += tests/automated/check-mwm-menu-spec-copy-failure.py docs/mwm-menu-spec-copy-failure.md
EXTRA_DIST += tests/automated/check-mwm-menu-item-allocation.py docs/mwm-menu-item-allocation.md
EXTRA_DIST += tests/automated/check-mwm-match-insertion-allocation.py
EXTRA_DIST += tests/automated/check-mwm-menu-button-array-bounds.py
EXTRA_DIST += tests/automated/check-mwm-insert-tree-allocation.py
EXTRA_DIST += tests/automated/check-mwm-save-pbinfo-growth.py docs/mwm-save-pbinfo-growth.md
EXTRA_DIST += tests/automated/check-mwm-rename-allocation.py
EXTRA_DIST += tests/automated/check-mwm-client-command-label-allocation.py docs/mwm-client-command-label-allocation.md
EXTRA_DIST += tests/automated/check-mwm-cci-argument-allocation.py
EXTRA_DIST += tests/automated/check-mwm-cci-label-prefix.py
EXTRA_DIST += tests/automated/check-mwm-default-menu-allocation.py docs/mwm-default-menu-allocation.md
EXTRA_DIST += tests/automated/check-mwm-workspace-restore-allocation.py
EXTRA_DIST += tests/automated/check-mwm-restart-command-allocation.py docs/mwm-restart-command-allocation.md
EXTRA_DIST += tests/automated/check-mwm-client-list-growth.py
EXTRA_DIST += tests/automated/check-mwm-db-home-allocation.py
EXTRA_DIST += tests/automated/check-mwm-workspace-list-serialization.py docs/mwm-workspace-list-serialization.md
EXTRA_DIST += tests/automated/check-mwm-workspace-hints-empty.py
EXTRA_DIST += tests/automated/check-mwm-label-parse-allocation.py
EXTRA_DIST += tests/automated/check-mwm-graphics-list-allocation.py docs/mwm-graphics-list-allocation.md
EXTRA_DIST += tests/automated/check-mwm-client-workspace-list-allocation.py docs/mwm-client-workspace-list-allocation.md
EXTRA_DIST += tests/automated/check-mwm-argv-allocation.py docs/mwm-argv-allocation.md
EXTRA_DIST += tests/automated/check-mwm-virtual-key-replacement-allocation.py docs/mwm-virtual-key-replacement-allocation.md
EXTRA_DIST += tests/automated/check-mwm-separator-template-allocation.py
EXTRA_DIST += tests/automated/check-container-cell-info-allocation.py
EXTRA_DIST += tests/automated/check-container-transfer-allocation.py
EXTRA_DIST += tests/automated/check-xmstring-cache-allocation.py
EXTRA_DIST += tests/automated/check-unique-event-allocation.py
EXTRA_DIST += tests/automated/check-xmstring-charset-allocation.py
EXTRA_DIST += tests/automated/check-scrolled-window-drag-allocation.py
EXTRA_DIST += tests/automated/check-real-xlations-allocation.py
EXTRA_DIST += tests/automated/check-print-allocation.py
EXTRA_DIST += tests/automated/check-filesb-filter-allocation.py
EXTRA_DIST += tests/automated/check-picture-subgraph-allocation.py
EXTRA_DIST += tests/automated/check-render-token-allocation.py
EXTRA_DIST += tests/automated/check-xim-callback-index.py
EXTRA_DIST += tests/automated/check-display-info-allocation.py
EXTRA_DIST += tests/automated/check-xmheap-allocation.py
EXTRA_DIST += tests/automated/check-dir-cache-state.py
EXTRA_DIST += tests/automated/check-dir-cache-reset-bounds.py
EXTRA_DIST += tests/automated/check-fixed-match-allocation.py
EXTRA_DIST += tests/automated/check-mwm-command-window-allocation.py
EXTRA_DIST += tests/automated/check-xmstring-mb-allocation.py
EXTRA_DIST += tests/automated/check-paned-sash-list-allocation.py
EXTRA_DIST += tests/automated/check-part-offset-allocation.py
EXTRA_DIST += tests/automated/check-dir-entries-initial-allocation.py
EXTRA_DIST += tests/automated/check-xmos-init-path-allocation.py
EXTRA_DIST += tests/automated/check-obsolete-resource-allocation.py
EXTRA_DIST += tests/automated/check-xmstring-tag-allocation.py
EXTRA_DIST += tests/automated/check-xmos-filename-allocation.py
EXTRA_DIST += tests/automated/check-virtkeys-fallback-allocation.py
EXTRA_DIST += tests/automated/check-virtkeys-vendor-allocation.py
EXTRA_DIST += tests/automated/check-scale-convert-allocation.py
EXTRA_DIST += tests/automated/check-float-units-outputs.py
EXTRA_DIST += tests/automated/check-unit-overflow-nan.py
EXTRA_DIST += tests/automated/check-table-destructor-pointers.py
EXTRA_DIST += tests/automated/check-xmstring-table-size-failure.py
EXTRA_DIST += tests/automated/check-image-scaling-x11-inputs.py
EXTRA_DIST += tests/automated/check-scrolled-list-name-allocation.py
EXTRA_DIST += tests/automated/check-list-delete-copy-allocation.py
EXTRA_DIST += tests/automated/check-scrolled-list-arg-merge.py
EXTRA_DIST += tests/automated/check-list-delete-inputs.py
EXTRA_DIST += tests/automated/check-list-add-inputs.py
EXTRA_DIST += tests/automated/check-list-delete-item-inputs.py
EXTRA_DIST += tests/automated/check-list-position-delete-inputs.py
EXTRA_DIST += tests/automated/check-list-replace-inputs.py
EXTRA_DIST += tests/automated/check-list-replace-positions-inputs.py
EXTRA_DIST += tests/automated/check-list-delete-all-input.py
EXTRA_DIST += tests/automated/check-list-selection-inputs.py
EXTRA_DIST += tests/automated/check-list-navigation-inputs.py
EXTRA_DIST += tests/automated/check-list-item-navigation-inputs.py
EXTRA_DIST += tests/automated/check-list-query-inputs.py
EXTRA_DIST += tests/automated/check-mwm-root-menu-fallback.py
EXTRA_DIST += tests/automated/check-color-object-name-array.py
EXTRA_DIST += tests/automated/check-color-object-screen-index.py
EXTRA_DIST += tests/automated/check-color-cache-property-inputs.py
EXTRA_DIST += tests/automated/check-color-selection-inputs.py
EXTRA_DIST += tests/automated/check-xm-screen-inputs.py
EXTRA_DIST += tests/automated/check-color-read-storage.py
EXTRA_DIST += tests/automated/check-accessibility-name-allocation.py
EXTRA_DIST += tests/automated/check-font-selector-buffer-allocation.py
EXTRA_DIST += tests/automated/check-font-selector-current-font-allocation.py
EXTRA_DIST += tests/automated/check-font-selector-encoding-list-allocation.py
EXTRA_DIST += tests/automated/check-font-selector-encoding-string-allocation.py
EXTRA_DIST += tests/automated/check-font-selector-encoding-update.py
EXTRA_DIST += tests/automated/check-rowcolumn-resource-allocation.py
EXTRA_DIST += tests/automated/check-rowcolumn-accelerator-rollback.py
EXTRA_DIST += tests/automated/check-rowcolumn-popup-name-allocation.py
EXTRA_DIST += tests/automated/check-rowcolumn-postfrom-prepare.py
EXTRA_DIST += tests/automated/check-xmrender-rendition-allocation.py
EXTRA_DIST += tests/automated/check-xmrender-shared-handle-allocation.py
EXTRA_DIST += tests/automated/check-xmrender-copy-propagation.py
EXTRA_DIST += tests/automated/check-xmrender-tag-copy-allocation.py
EXTRA_DIST += tests/automated/check-menustate-allocation.py
EXTRA_DIST += tests/automated/check-editres-event-allocation.py
EXTRA_DIST += tests/automated/check-editres-widget-array-allocation.py
EXTRA_DIST += tests/automated/check-clipboard-lock-allocation.py
EXTRA_DIST += tests/automated/check-drop-transfer-initialization.py
EXTRA_DIST += tests/automated/check-callback-allocation-failure.py
EXTRA_DIST += tests/automated/check-editres-payload-allocation.py
EXTRA_DIST += tests/automated/check-charset-canonicalize-allocation.py
EXTRA_DIST += tests/automated/check-draw-shadow-allocation.py
EXTRA_DIST += tests/automated/check-filter-resources-bounds.py
EXTRA_DIST += tests/automated/check-transform-subresources-bounds.py
EXTRA_DIST += tests/automated/check-default-colors-allocation.py
EXTRA_DIST += tests/automated/check-arrow-geometry-allocation.py
EXTRA_DIST += tests/automated/check-heap-alloc-alignment.py
EXTRA_DIST += tests/automated/check-xmstring-segment-allocation.py
EXTRA_DIST += tests/automated/check-xim-info-allocation.py
EXTRA_DIST += tests/automated/check-xim-recreate-allocation.py
EXTRA_DIST += tests/automated/check-dialog-name-bounds.py
EXTRA_DIST += tests/automated/check-editres-error-bounds.py
EXTRA_DIST += tests/automated/check-spinbox-name-bounds.py
EXTRA_DIST += tests/automated/check-column-label-name-bounds.py
EXTRA_DIST += tests/automated/check-xmos-init-path-bounds.py
EXTRA_DIST += tests/automated/check-xmos-cache-bounds.py
EXTRA_DIST += tests/automated/check-label-wcs-bounds.py
EXTRA_DIST += tests/automated/check-font-pattern-bounds.py
EXTRA_DIST += tests/automated/check-menu-stream-bounds.py
EXTRA_DIST += tests/automated/check-mwm-protocol-oom.py docs/mwm-protocol-oom.md
EXTRA_DIST += tests/automated/check-mwm-virtual-key-atom-allocation.py
EXTRA_DIST += tests/automated/check-mwm-invoke-message-allocation.py
EXTRA_DIST += tests/automated/check-mwm-multiscreen-selection.py
EXTRA_DIST += tests/automated/check-mwm-fscreen-default.py
EXTRA_DIST += tests/automated/check-mwm-icon-resource-bounds.py
EXTRA_DIST += tests/automated/check-mwm-resource-key-bounds.py docs/mwm-resource-key-bounds.md
EXTRA_DIST += tests/automated/check-mwm-menutree-bounds.py
EXTRA_DIST += tests/automated/check-screen-lookup-bounds.py
EXTRA_DIST += tests/automated/check-wmcmd-label-bounds.py
EXTRA_DIST += tests/automated/check-tablist-debug-bounds.py
EXTRA_DIST += tests/automated/check-charset-canonicalize-bounds.py
EXTRA_DIST += tests/automated/check-tabstack-atom-name.py
EXTRA_DIST += tests/automated/check-geoutils-debug-bounds.py
EXTRA_DIST += tests/automated/check-colors-selector-format-bounds.py
EXTRA_DIST += tests/automated/check-mwm-system-menu-bounds.py
EXTRA_DIST += tests/automated/check-mwm-bitmap-path-failure.py
EXTRA_DIST += tests/automated/check-mwm-action-argument-allocation.py
EXTRA_DIST += tests/automated/check-mwm-icon-bevel-gc-release.py
EXTRA_DIST += tests/automated/check-mwm-icon-dimension-types.py
EXTRA_DIST += tests/automated/check-mwm-continuation-buffer-bounds.py
EXTRA_DIST += tests/automated/check-mwm-invalid-multibyte-line.py docs/mwm-invalid-multibyte-line.md
EXTRA_DIST += tests/automated/check-mwm-command-wildcard-growth.py docs/mwm-command-wildcard-growth.md
EXTRA_DIST += tests/automated/check-mwm-parser-token-bounds.py
EXTRA_DIST += tests/automated/check-mwm-feedback-geometry.py
EXTRA_DIST += tests/automated/check-mwm-command-wire-format.py
EXTRA_DIST += tests/automated/check-mwm-icon-list-allocation.py
EXTRA_DIST += tests/automated/check-mwm-icon-event-handlers.py
EXTRA_DIST += tests/automated/check-mwm-icon-gc-mask.py
EXTRA_DIST += tests/automated/check-rowcolumn-argument-list-bounds.py
EXTRA_DIST += tests/automated/check-tabstack-argument-merge.py
EXTRA_DIST += tests/automated/check-multilist-argument-merge.py
EXTRA_DIST += tests/automated/check-dropdown-argument-merge.py
EXTRA_DIST += tests/automated/check-gadget-default-dimensions.py
EXTRA_DIST += tests/automated/check-color-selector-preferred-size.py
EXTRA_DIST += tests/automated/check-colors-loader-allocation.py
EXTRA_DIST += tests/automated/check-color-selector-channel-bounds.py
EXTRA_DIST += tests/automated/check-fontselector-argument-merge.py
EXTRA_DIST += tests/automated/check-fontselector-font-count-bounds.py
EXTRA_DIST += tests/automated/check-fontselector-toggle-state.py
EXTRA_DIST += tests/automated/check-fontselector-portability.py
EXTRA_DIST += tests/automated/check-fontselector-encoding-list.py

# Image scaling and malformed-image regression.
EXTRA_DIST += tests/automated/check-image-scaling.c tests/automated/run-image-regressions.py docs/image-scaling.md

# Text source range-boundary regression.
EXTRA_DIST += tests/automated/check-text-source-bounds.c tests/automated/run-text-source-regressions.py docs/text-source-bounds.md
EXTRA_DIST += tests/automated/check-container-tabs.c tests/automated/run-container-regressions.py docs/container-tabs.md
EXTRA_DIST += tests/automated/check-nontext-unicode.c tests/automated/run-nontext-unicode-regressions.py docs/nontext-unicode.md
EXTRA_DIST += tests/automated/check-notebook-order.c tests/automated/run-notebook-regressions.py docs/notebook-order.md
EXTRA_DIST += tests/automated/check-theme-option.sh docs/theme-configuration.md

# WP-00 modernization baseline: installed native hierarchy/geometry/focus/image fixture.
EXTRA_DIST += tests/modernization/baseline.c tests/automated/run-modernization-baseline.py \
              docs/modernization-baseline.md modernization_plan.md
EXTRA_DIST += tests/automated/check-appearance-profile.c tests/automated/run-appearance-profile.py docs/appearance-profiles.md
EXTRA_DIST += tests/automated/check-live-appearance.c tests/automated/run-live-appearance.py
EXTRA_DIST += tests/automated/check-appearance-parity.c \
              tests/automated/run-appearance-parity.py docs/modern-visual-overhaul.md
EXTRA_DIST += tests/automated/check-dnd-source-cancel-source.py
EXTRA_DIST += tests/automated/check-button-type-conversion.c tests/automated/run-button-type-regressions.py docs/button-type-conversion.md
EXTRA_DIST += tests/automated/check-charset-table-conversion.c tests/automated/run-charset-table-regressions.py docs/charset-table-conversion.md
EXTRA_DIST += tests/automated/check-keysym-table-conversion.c tests/automated/run-keysym-table-regressions.py docs/keysym-table-conversion.md
EXTRA_DIST += tests/automated/check-default-font-cache-bounds.py
EXTRA_DIST += tests/automated/check-atom-list-bounds.py
EXTRA_DIST += tests/automated/check-keysym-table-bounds.py
EXTRA_DIST += tests/automated/check-string-table-conversion.c tests/automated/run-string-table-regressions.py docs/string-table-conversion.md
EXTRA_DIST += tests/automated/check-cardinal-list-conversion.c tests/automated/run-cardinal-list-regressions.py docs/cardinal-list-conversion.md
EXTRA_DIST += tests/automated/check-xmstring-table-conversion.c tests/automated/run-xmstring-table-regressions.py docs/xmstring-table-conversion.md
EXTRA_DIST += tests/automated/check-text-property-concat-bounds.py
EXTRA_DIST += tests/automated/check-cascade-resource-bounds.py
EXTRA_DIST += tests/automated/check-obsolete-rectangle-bounds.py
EXTRA_DIST += tests/automated/check-reptype-bounds.py
EXTRA_DIST += tests/automated/check-picture-copy-bounds.py
EXTRA_DIST += tests/automated/check-accessible-utf8-bounds.py
EXTRA_DIST += tests/automated/check-xmstring-rendition-bounds.py
EXTRA_DIST += tests/automated/check-xmstring-table-growth.py
EXTRA_DIST += tests/automated/check-picture-buffer.c tests/automated/run-picture-regressions.py docs/picture-buffer.md
EXTRA_DIST += tests/automated/check-standard-targets-bounds.c tests/automated/run-standard-targets-regressions.py
EXTRA_DIST += tests/automated/check-external-selection.c tests/automated/run-external-selection-regressions.py
EXTRA_DIST += tests/automated/check-unicode-clipboard.c tests/automated/run-unicode-clipboard-regressions.py docs/unicode-clipboard.md
EXTRA_DIST += tests/automated/check-modern-light-profile.c tests/automated/run-modern-light-profile.py
EXTRA_DIST += tests/automated/check-high-contrast-profile.c tests/automated/run-high-contrast-profile.py
EXTRA_DIST += tests/automated/check-xlibre-dpi-contract.c tests/automated/check-xlibre-output-selection.c tests/automated/check-xlibre-shell-observer.c tests/automated/check-xlibre-lifetime.py tests/automated/run-xlibre-dpi-contract.py
EXTRA_DIST += tests/automated/check-xlibre-live.c tests/automated/run-xlibre-live.py tests/automated/check-xlibre-live-source.py
EXTRA_DIST += tests/automated/check-xlibre-late-optin.c tests/automated/run-xlibre-late-optin.py
EXTRA_DIST += tests/automated/check-xft-live-dpi-scale.c tests/automated/run-xft-live-dpi-scale.py
EXTRA_DIST += tests/automated/check-xlibre-shell-resize.c tests/automated/run-xlibre-shell-resize.py
EXTRA_DIST += tests/automated/check-xlibre-multihead.c tests/automated/run-xlibre-multihead.py
EXTRA_DIST += tests/automated/check-xmstring-opt-xft-fallback.c tests/automated/run-xmstring-opt-xft-fallback.py
EXTRA_DIST += tests/automated/check-panedw-geometry-loop.c tests/automated/run-panedw-geometry-loop.py
EXTRA_DIST += tests/automated/check-textdest-location-lifetime.py
EXTRA_DIST += tests/automated/check-textsel-timestamp-allocation.py
EXTRA_DIST += tests/automated/check-textdrop-record-allocation.py
EXTRA_DIST += tests/automated/check-textsel-string-value-allocation.py
EXTRA_DIST += tests/automated/check-textsel-compound-value-allocation.py
EXTRA_DIST += tests/automated/check-textsel-utf8-value-allocation.py
EXTRA_DIST += tests/automated/check-textsel-targets-allocation.py docs/motif-textsel-targets.md
EXTRA_DIST += tests/automated/check-textsel-text-value.py
EXTRA_DIST += tests/automated/check-filesb-value-buffer-allocation.py docs/motif-filesb-value-buffer.md
EXTRA_DIST += tests/automated/check-filesb-item-filter-allocation.py docs/motif-filesb-item-filter.md
EXTRA_DIST += tests/automated/check-filesb-resource-filter-mask.py docs/motif-filesb-resource-filter-mask.md
EXTRA_DIST += tests/automated/check-filesb-filter-mask-update.py docs/motif-filesb-filter-mask-update.md
EXTRA_DIST += tests/automated/check-filesb-qualified-mask-allocation.py docs/motif-filesb-qualified-mask.md
EXTRA_DIST += tests/automated/check-filesb-directory-list-allocation.py
EXTRA_DIST += tests/automated/check-filesb-list-allocation.py
EXTRA_DIST += tests/automated/check-filesb-empty-text.py
EXTRA_DIST += tests/automated/check-filesb-convert-allocation.py
EXTRA_DIST += tests/automated/check-textsel-primary-state-allocation.py
EXTRA_DIST += tests/automated/check-list-drag-target-allocation.py
EXTRA_DIST += tests/automated/check-list-translation-allocation.py
EXTRA_DIST += tests/automated/check-list-element-allocation.py
EXTRA_DIST += tests/automated/check-xmstring-table-parse-allocation.py
EXTRA_DIST += tests/automated/check-xmstring-table-unparse-allocation.py
EXTRA_DIST += tests/automated/check-iconfile-hash-fallback.py
EXTRA_DIST += tests/automated/check-iconfile-cache-copies.py
EXTRA_DIST += tests/automated/check-iconfile-leaf-allocation.py
EXTRA_DIST += tests/automated/check-iconfile-dir-allocation.py
EXTRA_DIST += tests/automated/check-iconfile-key-allocation.py
EXTRA_DIST += tests/automated/check-iconfile-entry-allocation.py
EXTRA_DIST += tests/automated/check-iconbutton-stipple-allocation.py
EXTRA_DIST += tests/automated/check-xmstring-table-concat-input.py
EXTRA_DIST += tests/automated/check-xmstring-rendition-input.py
EXTRA_DIST += tests/automated/check-xmstring-table-split.py
EXTRA_DIST += tests/automated/check-xmstring-tablist-create.py
EXTRA_DIST += tests/automated/check-xmstring-tab-growth-allocation.py
EXTRA_DIST += tests/automated/check-scrollframe-nav-growth.py
EXTRA_DIST += tests/automated/check-scrollframe-add-input.py
EXTRA_DIST += tests/automated/check-scrollframe-remove-input.py
EXTRA_DIST += tests/automated/check-scrollframe-update-guards.py
EXTRA_DIST += tests/automated/check-resconvert-token-allocation.py
EXTRA_DIST += tests/automated/check-txtpropcv-generated-strings.py
EXTRA_DIST += tests/automated/check-txtpropcv-plain-table.py
EXTRA_DIST += tests/automated/check-txtpropcv-empty-plain-table.py
EXTRA_DIST += tests/automated/check-txtpropcv-asn1-table.py
EXTRA_DIST += tests/automated/check-txtpropcv-empty-asn1-table.py
EXTRA_DIST += tests/automated/check-txtpropcv-segment-copy.py
EXTRA_DIST += tests/automated/check-txtpropcv-empty-segment.py
EXTRA_DIST += tests/automated/check-txtpropcv-segment-allocation.py
EXTRA_DIST += tests/automated/check-txtpropcv-growth-allocation.py
EXTRA_DIST += tests/automated/check-txtpropcv-value-allocation.py
EXTRA_DIST += tests/automated/check-txtpropcv-concat-allocation.py
EXTRA_DIST += tests/automated/check-txtpropcv-useable-table.py
EXTRA_DIST += tests/automated/check-txtpropcv-final-allocation.py
EXTRA_DIST += tests/automated/check-txtpropcv-asn1-allocation.py
EXTRA_DIST += tests/automated/check-txtpropcv-compound-table.py
EXTRA_DIST += tests/automated/check-txtpropcv-string-table-allocation.py
EXTRA_DIST += tests/automated/check-iconv-output-allocation.py
EXTRA_DIST += tests/automated/check-resencod-prefix-allocation.py
EXTRA_DIST += tests/automated/check-resencod-octet-allocation.py
EXTRA_DIST += tests/automated/check-resencod-registry-allocation.py
EXTRA_DIST += tests/automated/check-resencod-context-allocation.py
EXTRA_DIST += tests/automated/check-resencod-direction-stack.py
EXTRA_DIST += tests/automated/check-resencod-segment-allocation.py
EXTRA_DIST += tests/automated/check-icon-cache-growth-allocation.py
EXTRA_DIST += tests/automated/check-traversal-node-allocation.py
EXTRA_DIST += tests/automated/check-traversal-row-allocation.py
EXTRA_DIST += tests/automated/check-traversal-shrink-allocation.py
EXTRA_DIST += tests/automated/check-traversal-tablist-allocation.py
EXTRA_DIST += tests/automated/check-clip-window-translation-allocation.py
EXTRA_DIST += tests/automated/check-hierarchy-growth-allocation.py
EXTRA_DIST += tests/automated/check-scrollframe-callbacks.py
EXTRA_DIST += tests/automated/check-container-trait-callbacks.py
EXTRA_DIST += tests/automated/check-text-source-progress.py
EXTRA_DIST += tests/automated/check-navigator-slider-callbacks.py
EXTRA_DIST += tests/automated/check-combobox-text-trait.py
EXTRA_DIST += tests/automated/check-icong-container-trait.py
EXTRA_DIST += tests/automated/check-spinb-text-trait.py
EXTRA_DIST += tests/automated/check-textout-navigator-trait.py
EXTRA_DIST += tests/automated/check-text-textual-trait.py
EXTRA_DIST += tests/automated/check-selectionbox-compound-text.py docs/motif-selectionbox-compound-text.md
EXTRA_DIST += tests/automated/check-xmstring-segment-tags.py
EXTRA_DIST += tests/automated/check-colors-loader-allocation.py
EXTRA_DIST += tests/automated/check-fonts-family-allocation.py
EXTRA_DIST += tests/automated/check-fonts-size-list-allocation.py
EXTRA_DIST += tests/automated/check-combobox-child-args.py
EXTRA_DIST += tests/automated/check-fonts-metadata-allocation.py
EXTRA_DIST += tests/automated/check-fonts-list-growth.py
EXTRA_DIST += tests/automated/check-text-source-read-allocation.py
EXTRA_DIST += tests/automated/check-list-growth.py
EXTRA_DIST += tests/automated/check-rowcolumn-key-buffer.py
EXTRA_DIST += tests/automated/check-txtpropcv-single-allocation.py
EXTRA_DIST += tests/automated/check-mwm-session-db-path.py
EXTRA_DIST += tests/automated/check-mwm-display-env-bounds.py
EXTRA_DIST += tests/automated/check-mwm-screen-display-bounds.py
EXTRA_DIST += tests/automated/check-mwm-property-warning-bounds.py
EXTRA_DIST += tests/automated/check-mwm-feedback-fallback.py
EXTRA_DIST += tests/automated/check-mwm-error-bounds.py
EXTRA_DIST += tests/automated/check-mwm-screen-conflict-warning.py
EXTRA_DIST += tests/automated/check-mwm-screen-warp-warning.py
EXTRA_DIST += tests/automated/check-mwm-font-warning-bounds.py
EXTRA_DIST += tests/automated/check-mwm-binding-buffer-lifetime.py
EXTRA_DIST += tests/automated/check-mwm-session-resource-bounds.py
EXTRA_DIST += tests/automated/check-mwm-command-tree-bounds.py
EXTRA_DIST += tests/automated/check-mwm-config-reopen-warning.py
EXTRA_DIST += tests/automated/check-mwm-temp-cleanup.py
EXTRA_DIST += tests/automated/check-mwm-parser-warning-bounds.py
EXTRA_DIST += tests/automated/check-mwm-config-allocation-warning.py
EXTRA_DIST += tests/automated/check-svg-image.c tests/automated/run-svg-image.py docs/svg-images.md
EXTRA_DIST += tests/automated/check-mwm-bindings-path.py
EXTRA_DIST += docs/accessibility-journey-matrix.md
EXTRA_DIST += tests/automated/check-mwm-menu-label-termination.py
EXTRA_DIST += tests/automated/check-mwm-session-command-growth.py
EXTRA_DIST += tests/automated/check-form-layout-corpus.c tests/automated/run-form-layout-corpus.py docs/form-layout-corpus.md
EXTRA_DIST += tests/automated/check-mwm-function-arg-bounds.py
EXTRA_DIST += tests/automated/check-form-layout-corpus.c tests/automated/run-form-layout-corpus.py docs/form-layout-corpus.md
EXTRA_DIST += tests/automated/check-png-pixel-layout.py
EXTRA_DIST += tests/automated/check-png-signature-read.py
EXTRA_DIST += tests/automated/check-png-allocation-cleanup.py
EXTRA_DIST += tests/automated/check-jpeg-pixel-layout.py
EXTRA_DIST += tests/automated/check-jpeg-error-cleanup.py
EXTRA_DIST += tests/automated/check-png-error-cleanup.py
EXTRA_DIST += tests/automated/check-ui-completion-prototype.c tests/automated/run-ui-completion-prototype.py
EXTRA_DIST += tests/automated/check-image-scaling-allocations.py docs/image-scaling-allocations.md
EXTRA_DIST += tests/automated/check-image-scaling-depth1.py
EXTRA_DIST += tests/automated/check-image-rejection-cleanup.py
EXTRA_DIST += tests/automated/check-image-screen-fallback.py
EXTRA_DIST += tests/automated/check-image-conversion-cleanup.py
EXTRA_DIST += tests/automated/check-dpi-control-metrics.c tests/automated/run-dpi-control-metrics.py docs/dpi-control-metrics.md \
              tests/automated/check-display-scale-override.c tests/automated/run-display-scale-override.py
EXTRA_DIST += tests/automated/check-configure-atomic.py
EXTRA_DIST += tests/automated/check-cache-pixmap-input.py
EXTRA_DIST += tests/automated/check-pixmap-create-failure.py
EXTRA_DIST += tests/automated/check-cache-geometry-status.py
EXTRA_DIST += tests/automated/check-mask-name-allocation.py
EXTRA_DIST += tests/automated/check-embedded-mask-ownership.py
EXTRA_DIST += tests/automated/check-icon-mask-name-allocation.py \
              tests/automated/check-icon-suffix-bounds.py \
              tests/automated/check-iconfile-dir-allocation.py
EXTRA_DIST += tests/automated/check-scale-value-bounds.py

EXTRA_DIST += tests/automated/check-drop-site-warning-bounds.py

EXTRA_DIST += tests/automated/check-simple-widget-name-bounds.py

EXTRA_DIST += tests/automated/check-compound-segment-bounds.py

EXTRA_DIST += tests/automated/check-font-size-name-bounds.py

EXTRA_DIST += tests/automated/check-font-encoding-callback-types.py

EXTRA_DIST += tests/automated/check-screen-index-scan.py

EXTRA_DIST += tests/automated/check-datafield-multibyte-scratch.py

EXTRA_DIST += tests/automated/check-datafield-mblen-progress.py

EXTRA_DIST += tests/automated/check-xmstring-wide-conversion-bounds.py
EXTRA_DIST += tests/automated/check-xmstring-draw-length-bounds.py
EXTRA_DIST += tests/automated/check-xmstring-concat-line-copy-failure.py
EXTRA_DIST += tests/automated/check-mwm-config-stack-allocation.py
EXTRA_DIST += tests/automated/check-xmim-registration-owned-value-cleanup.py

EXTRA_DIST += tests/automated/check-modern-dark-profile.c tests/automated/run-modern-dark-profile.py docs/modern-dark-profile.md

EXTRA_DIST += tests/automated/check-xmstring-copy-width.py

EXTRA_DIST += tests/automated/check-utf8-conversion-bounds.py

EXTRA_DIST += tests/automated/check-region-size-bounds.py

EXTRA_DIST += tests/automated/check-region-shadow-counts.py

EXTRA_DIST += tests/automated/check-region-export-bounds.py

EXTRA_DIST += tests/automated/check-region-operation-capacity.py

EXTRA_DIST += tests/automated/check-string-table-capacity.py
EXTRA_DIST += tests/automated/check-list-selection-internals.py
EXTRA_DIST += tests/automated/check-rcmenu-bounds.py
EXTRA_DIST += tests/automated/check-mrm-icon-bounds.py
EXTRA_DIST += tests/automated/check-mrm-icon-gc-cleanup.py
EXTRA_DIST += tests/automated/check-mrm-arg-bounds.py
EXTRA_DIST += tests/automated/check-mrm-zero-counts.py
EXTRA_DIST += tests/automated/check-mrm-fontlist-bounds.py
EXTRA_DIST += tests/automated/check-mrm-string-bounds.py
EXTRA_DIST += tests/automated/check-mrm-resource-bounds.py
EXTRA_DIST += tests/automated/check-mrm-vector-bounds.py
EXTRA_DIST += tests/automated/check-mrm-pointerlist-bounds.py
EXTRA_DIST += tests/automated/check-mrm-register-counts.py
EXTRA_DIST += tests/automated/check-mrm-widechar-bounds.py
EXTRA_DIST += tests/automated/check-mrm-callback-bounds.py
EXTRA_DIST += tests/automated/check-mrm-callback-copy-bounds.py
EXTRA_DIST += tests/automated/check-mrm-text-vector-bounds.py
EXTRA_DIST += tests/automated/check-mrm-hierarchy-counts.py
EXTRA_DIST += tests/automated/check-mrm-children-bounds.py
EXTRA_DIST += tests/automated/check-mrm-callback-descriptor-bounds.py
EXTRA_DIST += tests/automated/check-mrm-arg-descriptor-bounds.py
EXTRA_DIST += tests/automated/check-mrm-extra-args.py
EXTRA_DIST += tests/automated/check-mrm-icon-record-bounds.py
EXTRA_DIST += tests/automated/check-mrm-guarantee-space.py
EXTRA_DIST += tests/automated/check-mrm-wchar-append-bounds.py
EXTRA_DIST += tests/automated/check-mrm-string-append-bounds.py
EXTRA_DIST += tests/automated/check-mrm-cstring-append-bounds.py
EXTRA_DIST += tests/automated/check-mrm-resource-index.py
EXTRA_DIST += tests/automated/check-mrm-fetch-fontlist-bounds.py
EXTRA_DIST += tests/automated/check-mrm-setvalues-input.py
EXTRA_DIST += tests/automated/check-mrm-filename-suffix.py
EXTRA_DIST += tests/automated/check-mrm-error-format-bounds.py
EXTRA_DIST += tests/automated/check-mrm-icon-error-bounds.py

EXTRA_DIST += docs/maintenance-review.md \
    docs/storage-and-images.md \
    tests/automated/check-transfer-storage.c \
    tests/automated/check-xpm-input.c \
    tests/automated/check-xt-callback-lifetime.c \
    tests/automated/run-storage-regressions.py
EXTRA_DIST += tests/automated/check-mrm-conversion-error-bounds.py
EXTRA_DIST += tests/automated/check-mrm-file-open-input.py
EXTRA_DIST += tests/automated/check-mrm-header-string-bounds.py

EXTRA_DIST += tests/automated/check-additive-widget-contract.c \
    tests/automated/run-additive-widget-contract.py
EXTRA_DIST += tests/automated/check-mrm-header-write-input.py
EXTRA_DIST += tests/automated/check-mrm-header-error-bounds.py
EXTRA_DIST += tests/automated/check-mrm-index-writer-input.py
EXTRA_DIST += tests/automated/check-mrm-wref-input.py
EXTRA_DIST += tests/automated/check-mrm-pointer-list-input.py
EXTRA_DIST += tests/automated/check-mrm-wci-lookup-input.py
EXTRA_DIST += tests/automated/check-mrm-index-entry-input.py
EXTRA_DIST += tests/automated/check-mrm-buffer-input.py
EXTRA_DIST += tests/automated/check-mrm-file-io-input.py
EXTRA_DIST += tests/automated/check-mrm-file-io-input.py
EXTRA_DIST += tests/automated/check-mrm-literal-error-bounds.py
EXTRA_DIST += tests/automated/check-mrm-swap-error-bounds.py
EXTRA_DIST += tests/automated/check-mrm-wref-error-bounds.py
EXTRA_DIST += tests/automated/check-mrm-widget-name-bounds.py
EXTRA_DIST += tests/automated/check-mrm-display-string-bounds.py
EXTRA_DIST += tests/automated/check-mrm-wci-registration-bounds.py
EXTRA_DIST += tests/automated/check-mrm-alloc-string-bounds.py
EXTRA_DIST += tests/automated/check-mrm-pointer-list-string-bounds.py
EXTRA_DIST += tests/automated/check-mrm-wref-storage-bounds.py
EXTRA_DIST += tests/automated/check-mrm-fetch-index-bounds.py
EXTRA_DIST += tests/automated/check-mrm-time-output.py
EXTRA_DIST += tests/automated/check-mrm-wref-tagname-input.py
EXTRA_DIST += tests/automated/check-mrm-wref-tagname-input.py
EXTRA_DIST += tests/automated/check-mrm-wref-list-input.py
EXTRA_DIST += tests/automated/check-mrm-conversion-allocation.py docs/mrm-wide-character-fixup-cleanup.md
EXTRA_DIST += tests/automated/check-mrm-wci-hash-allocation.py
EXTRA_DIST += tests/automated/check-mrm-wci-hash-callers.py
EXTRA_DIST += tests/automated/check-mrm-wci-hash-helpers.py
EXTRA_DIST += tests/automated/check-mrm-wci-hash-init.py
EXTRA_DIST += tests/automated/check-mrm-module-size-bounds.py
EXTRA_DIST += tests/automated/check-mrm-fontlist-allocation.py docs/mrm-fontlist-replacement-cleanup.md
EXTRA_DIST += tests/automated/check-mrm-hierarchy-name-registration.py
EXTRA_DIST += tests/automated/check-mrm-hierarchy-open-input.py
EXTRA_DIST += tests/automated/check-mrm-wref-growth.py
EXTRA_DIST += tests/automated/check-mrm-wcr-output-pointers.py
EXTRA_DIST += tests/automated/check-mrm-context-output-pointer.py
EXTRA_DIST += tests/automated/check-mrm-idb-open-output-pointers.py
EXTRA_DIST += tests/automated/check-mrm-idb-buffer-cleanup.py
EXTRA_DIST += tests/automated/check-mrm-idb-open-cleanup.py
EXTRA_DIST += tests/automated/check-mrm-idb-close-status.py
EXTRA_DIST += tests/automated/check-mrm-idb-write-conflict-cleanup.py
EXTRA_DIST += tests/automated/check-mrm-idb-block-io.py
EXTRA_DIST += tests/automated/check-mrm-idb-record-bounds.py
EXTRA_DIST += tests/automated/check-mrm-idb-empty-decommit.py
EXTRA_DIST += tests/automated/check-mrm-idb-close-delete-mode.py
EXTRA_DIST += tests/automated/check-mrm-idb-close-keep.py
EXTRA_DIST += tests/automated/check-mrm-idb-decommit-cleanup.py
EXTRA_DIST += tests/automated/check-mrm-index-inputs.py
EXTRA_DIST += tests/automated/check-mrm-index-return-inputs.py
EXTRA_DIST += tests/automated/check-mrm-index-mutation-inputs.py
EXTRA_DIST += tests/automated/check-mrm-index-record-copies.py
EXTRA_DIST += tests/automated/check-mrm-index-collapse-bounds.py
EXTRA_DIST += tests/automated/check-mrm-index-buffer-validation.py
EXTRA_DIST += tests/automated/check-mrm-index-entry-bounds.py
EXTRA_DIST += tests/automated/check-mrm-index-split-bounds.py
EXTRA_DIST += tests/automated/check-mrm-root-allocation.py
EXTRA_DIST += tests/automated/check-mrm-child-repair-bounds.py
EXTRA_DIST += tests/automated/check-mrm-index-read-bounds.py
EXTRA_DIST += tests/automated/check-mrm-btree-record-bounds.py
EXTRA_DIST += tests/automated/check-mrm-rid-inputs.py
EXTRA_DIST += tests/automated/check-mrm-header-inputs.py
EXTRA_DIST += tests/automated/check-mrm-header-data-bounds.py
EXTRA_DIST += tests/automated/check-mrm-header-filter-lifetime.py
EXTRA_DIST += tests/automated/check-mrm-buffer-postconditions.py
EXTRA_DIST += tests/automated/check-mrm-buffer-valid-macro.py
EXTRA_DIST += tests/automated/check-mrm-decommit-state.py
EXTRA_DIST += tests/automated/check-mrm-decommit-all-input.py

EXTRA_DIST += tests/automated/check-mrm-cache-hit-record.py

EXTRA_DIST += tests/automated/check-mrm-record-type.py

EXTRA_DIST += tests/automated/check-mrm-buffer-pool-size.py

EXTRA_DIST += tests/automated/check-mrm-match-filter-lifetime.py

EXTRA_DIST += tests/automated/check-mrm-data-offset.py

EXTRA_DIST += tests/automated/check-mrm-data-payload.py

EXTRA_DIST += tests/automated/check-mrm-put-entry-inputs.py

EXTRA_DIST += tests/automated/check-mrm-entry-read-inputs.py

EXTRA_DIST += tests/automated/check-mrm-get-entry-postconditions.py

EXTRA_DIST += tests/automated/check-mrm-put-entry-capacity.py

EXTRA_DIST += tests/automated/check-mrm-header-byte-swap-order.py

EXTRA_DIST += tests/automated/check-mrm-index-list-failure.py

EXTRA_DIST += tests/automated/check-mrm-index-string-bounds.py

EXTRA_DIST += tests/automated/check-mrm-rid-handle-bounds.py

EXTRA_DIST += tests/automated/check-mrm-pointer-list-cleanup.py

EXTRA_DIST += tests/automated/check-mrm-pointer-list-init-cleanup.py

EXTRA_DIST += tests/automated/check-mrm-pointer-list-free.py

EXTRA_DIST += tests/automated/check-mrm-pointer-list-search.py

EXTRA_DIST += tests/automated/check-mrm-pointer-list-resize.py

EXTRA_DIST += tests/automated/check-mrm-pointer-list-shrink.py

EXTRA_DIST += tests/automated/check-mrm-open-recovery.py

EXTRA_DIST += tests/automated/check-mrm-close-delete.py

EXTRA_DIST += tests/automated/check-mrm-clobber-close.py

EXTRA_DIST += tests/automated/check-mrm-no-clobber-close.py

EXTRA_DIST += tests/automated/check-mrm-pointer-list-append-state.py

EXTRA_DIST += tests/automated/check-mrm-pointer-list-content-state.py
EXTRA_DIST += tests/automated/check-mrm-index-parent-errors.py
EXTRA_DIST += tests/automated/check-mrm-index-preflight.py
EXTRA_DIST += tests/automated/check-mrm-index-collapse-copy-bounds.py
EXTRA_DIST += tests/automated/check-mrm-confirm-node-space.py
EXTRA_DIST += tests/automated/check-mrm-index-collapse-status.py
EXTRA_DIST += tests/automated/check-mrm-index-pivot-scan.py
EXTRA_DIST += tests/automated/check-mrm-resource-reload-bounds.py
EXTRA_DIST += tests/automated/check-mrm-resource-parent-rebind.py
EXTRA_DIST += tests/automated/check-mrm-fetch-setvalues-allocation.py
EXTRA_DIST += tests/automated/check-mrm-wref-allocation.py
EXTRA_DIST += tests/automated/check-mrm-register-names-allocation.py
EXTRA_DIST += tests/automated/check-mrm-widget-instance-allocation.py
EXTRA_DIST += tests/automated/check-mrm-widget-instance-input.py
EXTRA_DIST += tests/automated/check-mrm-widget-override-counts.py
EXTRA_DIST += tests/automated/check-mrm-pixmap-defer-bounds.py
EXTRA_DIST += tests/automated/check-mrm-widechar-allocation.py
EXTRA_DIST += tests/automated/check-mrm-header-version-allocation.py
EXTRA_DIST += tests/automated/check-mrm-safe-copy-allocation.py
EXTRA_DIST += tests/automated/check-mrm-hierarchy-cleanup.py
EXTRA_DIST += tests/automated/check-mrm-resolved-path-output.py
EXTRA_DIST += tests/automated/check-mrm-context-realloc.py
EXTRA_DIST += tests/automated/check-mrm-context-resize-bounds.py
EXTRA_DIST += tests/automated/check-mrm-error-allocation.py
EXTRA_DIST += tests/automated/check-mrm-buffer-pool-size.py
EXTRA_DIST += tests/automated/check-mrm-writer-vector-input.py
EXTRA_DIST += tests/automated/check-mrm-writer-scalar-input.py
EXTRA_DIST += tests/automated/check-mrm-topmost-index.py
EXTRA_DIST += tests/automated/check-mrm-cstring-stream-cleanup.py
EXTRA_DIST += tests/automated/check-mrm-callback-context-init.py
EXTRA_DIST += tests/automated/check-mrm-callback-name-allocation.py
EXTRA_DIST += tests/automated/check-mrm-literal-context-init.py
EXTRA_DIST += tests/automated/check-mrm-child-context-init.py
EXTRA_DIST += tests/automated/check-mrm-widget-context-init.py
EXTRA_DIST += tests/automated/check-mrm-literal-context-retain.py
EXTRA_DIST += tests/automated/check-mrm-callback-cleanup-bounds.py
EXTRA_DIST += tests/automated/check-mrm-callback-cleanup-bounds.py
EXTRA_DIST += tests/automated/check-mrm-writer-comment-input.py
EXTRA_DIST += tests/automated/check-mrm-writer-class-input.py
EXTRA_DIST += tests/automated/check-mrm-writer-callback-routine.py
EXTRA_DIST += tests/automated/check-mrm-writer-resource-callback-routine.py
EXTRA_DIST += tests/automated/check-mrm-writer-child-index.py
EXTRA_DIST += tests/automated/check-mrm-writer-extra-args-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-creation-callback-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-arglist-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-compressed-tag-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-uncompressed-tag-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-arg-value-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-resource-ref-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-char8-vector-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-cstring-vector-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-callback-arg-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-child-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-children-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-arg-value-rebind.py
EXTRA_DIST += tests/automated/check-mrm-writer-cstring-vector-rebind.py
EXTRA_DIST += tests/automated/check-mrm-callback-item-binding.py
EXTRA_DIST += tests/automated/check-mrm-class-comment-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-char8-vector-rebind.py
EXTRA_DIST += tests/automated/check-mrm-widget-name-allocation.py
EXTRA_DIST += tests/automated/check-mrm-reader-text-vector-validation.py
EXTRA_DIST += tests/automated/check-mrm-safe-copy-null-sources.py
EXTRA_DIST += tests/automated/check-mrm-convert-vector-validation.py
EXTRA_DIST += tests/automated/check-mrm-convert-font-validation.py
EXTRA_DIST += tests/automated/check-mrm-convert-char8-null.py
EXTRA_DIST += tests/automated/check-mrm-convert-pointer-null.py
EXTRA_DIST += tests/automated/check-mrm-convert-primitive-pointer-validation.py
EXTRA_DIST += tests/automated/check-mrm-callback-fixup-validation.py
EXTRA_DIST += tests/automated/check-mrm-callback-routine-offset.py
EXTRA_DIST += tests/automated/check-mrm-fixup-widechar-null.py
EXTRA_DIST += tests/automated/check-mrm-createarg-color-fontfixup.py
EXTRA_DIST += tests/automated/check-mrm-createarg-resource-null.py
EXTRA_DIST += tests/automated/check-mrm-fixup-fontlist-validation.py
EXTRA_DIST += tests/automated/check-mrm-arglist-reader-counts.py
EXTRA_DIST += tests/automated/check-mrm-arglist-offset-bounds.py
EXTRA_DIST += tests/automated/check-mrm-widget-offset-bounds.py
EXTRA_DIST += tests/automated/check-mrm-create-tree-children-bounds.py
EXTRA_DIST += tests/automated/check-mrm-create-tree-child-index-bounds.py
EXTRA_DIST += tests/automated/check-mrm-arglist-record-bounds.py
EXTRA_DIST += tests/automated/check-mrm-widget-name-record-bounds.py
EXTRA_DIST += tests/automated/check-mrm-callback-record-bounds.py
EXTRA_DIST += tests/automated/check-mrm-set-widget-class-bounds.py
EXTRA_DIST += tests/automated/check-mrm-callback-routine-string-bounds.py
EXTRA_DIST += tests/automated/check-mrm-arg-value-offset-bounds.py
EXTRA_DIST += tests/automated/check-mrm-arg-callback-record-bounds.py
EXTRA_DIST += tests/automated/check-mrm-arg-tag-string-bounds.py
EXTRA_DIST += tests/automated/check-mrm-callback-value-offset-bounds.py
EXTRA_DIST += tests/automated/check-mrm-resource-record-bounds.py
EXTRA_DIST += tests/automated/check-mrm-resource-tag-lookup-failure.py
EXTRA_DIST += tests/automated/check-mrm-related-tag-lookup-failure.py
EXTRA_DIST += tests/automated/check-mrm-related-tag-diagnostic.py
EXTRA_DIST += tests/automated/check-mrm-icon-pixargs-bounds.py
EXTRA_DIST += tests/automated/check-mrm-pixmap-tag-failure.py
EXTRA_DIST += tests/automated/check-mrm-related-count-type.py
EXTRA_DIST += tests/automated/check-mrm-compression-inputs.py
EXTRA_DIST += tests/automated/check-mrm-table-fixup-inputs.py
EXTRA_DIST += tests/automated/check-mrm-table-offset-bounds.py
EXTRA_DIST += tests/automated/check-mrm-openhierarchy-os-input.py
EXTRA_DIST += tests/automated/check-mrm-hierarchy-name-inputs.py
EXTRA_DIST += tests/automated/check-mrm-hget-output-pointer.py
EXTRA_DIST += tests/automated/check-mrm-idb-indexed-inputs.py
EXTRA_DIST += tests/automated/check-mrm-find-indexed-output.py
EXTRA_DIST += tests/automated/check-mrm-rid-context.py
EXTRA_DIST += tests/automated/check-mrm-resource-id-output.py
EXTRA_DIST += tests/automated/check-mrm-open-name-input.py
EXTRA_DIST += tests/automated/check-mrm-memory-close.py
EXTRA_DIST += tests/automated/check-mrm-open-output-init.py
EXTRA_DIST += tests/automated/check-mrm-buffer-null-source.py
EXTRA_DIST += tests/automated/check-mrm-decommit-record.py
EXTRA_DIST += tests/automated/check-mrm-decommit-all-failure.py
EXTRA_DIST += tests/automated/check-mrm-close-decommit-failure.py
EXTRA_DIST += tests/automated/check-mrm-buffer-output-init.py
EXTRA_DIST += tests/automated/check-mrm-resource-id-output-init.py
EXTRA_DIST += tests/automated/check-mrm-open-write-output.py
EXTRA_DIST += tests/automated/check-mrm-writer-context-validation.py
EXTRA_DIST += tests/automated/check-mrm-writer-lookup-errors.py
EXTRA_DIST += tests/automated/check-mrm-data-context-null.py
EXTRA_DIST += tests/automated/check-mrm-context-valid-macro.py
EXTRA_DIST += tests/automated/check-mrm-validation-macros.py
EXTRA_DIST += tests/automated/check-mrm-widget-read-null.py
EXTRA_DIST += tests/automated/check-mrm-interface-module-null.py

EXTRA_DIST += tests/automated/check-mrm-fetch-literal-output.py

EXTRA_DIST += tests/automated/check-mrm-literal-convenience-outputs.py

EXTRA_DIST += tests/automated/check-mrm-icon-converter-inputs.py

EXTRA_DIST += tests/automated/check-mrm-icon-colortable-validation.py

EXTRA_DIST += tests/automated/check-mrm-icon-colortable-count.py

EXTRA_DIST += tests/automated/check-mrm-icon-loader-inputs.py

EXTRA_DIST += tests/automated/check-xm-pixmap-hotspot-output.py

EXTRA_DIST += tests/automated/check-xm-get-image-output.py

EXTRA_DIST += tests/automated/check-xm-get-image-screen.py

EXTRA_DIST += tests/automated/check-xme-pixmap-data-screen.py

EXTRA_DIST += tests/automated/check-xm-cache-allocation-failure.py

EXTRA_DIST += tests/automated/check-xm-image-cache-init-failure.py

EXTRA_DIST += tests/automated/check-xm-pixmap-table-initialization.py

EXTRA_DIST += tests/automated/check-xm-image-table-initialization.py

EXTRA_DIST += tests/automated/check-xm-scaled-pixmap-entry.py

EXTRA_DIST += tests/automated/check-xm-get-pixmap-data-validation.py

EXTRA_DIST += tests/automated/check-xm-pixmap-set-initialization.py

EXTRA_DIST += tests/automated/check-xm-gc-cache-failure.py

EXTRA_DIST += tests/automated/check-xm-gc-callsite-rollback.py

EXTRA_DIST += tests/automated/check-xm-install-image-failure.py

EXTRA_DIST += tests/automated/check-xm-create-image-null.py

EXTRA_DIST += tests/automated/check-xm-image-file-open-cleanup.py

EXTRA_DIST += tests/automated/check-xm-clean-pixmap-cache-null.py

EXTRA_DIST += tests/automated/check-xm-scaled-pixmap-table-null.py

EXTRA_DIST += tests/automated/check-xm-pixmap-compare-null.py

EXTRA_DIST += tests/automated/check-xm-image-cache-string-null.py

EXTRA_DIST += tests/automated/check-xm-scratch-pixmap-failure.py

EXTRA_DIST += tests/automated/check-xm-stippled-pixmap-failure.py

EXTRA_DIST += tests/automated/check-xm-stippled-pixmap-race.py

EXTRA_DIST += tests/automated/check-xm-geometry-compare.py

EXTRA_DIST += tests/automated/check-xm-pixmap-data-optional-outputs.py

EXTRA_DIST += tests/automated/check-xm-screen-lifecycle-failure.py

EXTRA_DIST += tests/automated/check-xm-null-cursor-failure.py

EXTRA_DIST += tests/automated/check-xm-query-cursor-size-null.py

EXTRA_DIST += tests/automated/check-xm-extutil-null.py

EXTRA_DIST += tests/automated/check-xm-extutil-widget-null.py

EXTRA_DIST += tests/automated/check-xm-extutil-geometry-null.py

EXTRA_DIST += tests/automated/check-xm-setvalues-args-null.py

EXTRA_DIST += tests/automated/check-xm-list-query-null.py

EXTRA_DIST += tests/automated/check-xm-list-readonly-null.py

EXTRA_DIST += tests/automated/check-xm-list-posbounds-null.py

EXTRA_DIST += tests/automated/check-xm-list-selection-null.py

EXTRA_DIST += tests/automated/check-xm-list-mutator-null.py

EXTRA_DIST += tests/automated/check-xm-scrollbar-api-null.py

EXTRA_DIST += tests/automated/check-xm-scale-api-null.py

EXTRA_DIST += tests/automated/check-xm-toggle-api-null.py

EXTRA_DIST += tests/automated/check-xm-command-api-null.py

EXTRA_DIST += tests/automated/check-xm-combobox-api-null.py

EXTRA_DIST += tests/automated/check-xm-messagebox-child-null.py

EXTRA_DIST += tests/automated/check-xm-selectionbox-child-null.py

EXTRA_DIST += tests/automated/check-xm-filesb-api-null.py

EXTRA_DIST += tests/automated/check-xm-color-api-null.py

EXTRA_DIST += tests/automated/check-xm-mainw-api-null.py

EXTRA_DIST += tests/automated/check-xm-notebook-page-null.py

EXTRA_DIST += tests/automated/check-xm-protocols-shell-null.py

EXTRA_DIST += tests/automated/check-xm-rcmenu-api-null.py

EXTRA_DIST += tests/automated/check-xm-display-api-null.py

EXTRA_DIST += tests/automated/check-xm-dropdown-api-null.py

EXTRA_DIST += tests/automated/check-xm-gadgetutil-null.py

EXTRA_DIST += tests/automated/check-xm-gmutils-query-null.py

EXTRA_DIST += tests/automated/check-xm-chcolor-null.py

EXTRA_DIST += tests/automated/check-xm-paned-getpanes-null.py

EXTRA_DIST += tests/automated/check-xm-hierarchy-api-null.py

EXTRA_DIST += tests/automated/check-xm-resind-null.py

EXTRA_DIST += tests/automated/check-xm-default-render-null.py

EXTRA_DIST += tests/automated/check-notebook-geometry-init.py

EXTRA_DIST += tests/automated/check-fast-subclass-sequencing.py docs/fast-subclass.md

EXTRA_DIST += tests/automated/check-rowcolumn-menupost.py

EXTRA_DIST += tests/automated/check-xcontext-zero.py

EXTRA_DIST += tests/automated/check-mwm-bitmap-path-bounds.py

EXTRA_DIST += tests/automated/check-mwm-automation-size.py docs/mwm-automation-reply-size.md

EXTRA_DIST += tests/automated/check-mwm-window-list-overflow.py docs/mwm-window-list-overflow.md

EXTRA_DIST += tests/automated/check-wsm-unpack-string-oom.py docs/wsm-unpack-string-oom.md

EXTRA_DIST += tests/automated/check-wsm-config-string-oom.py docs/wsm-config-string-oom.md

EXTRA_DIST += tests/automated/check-wsm-win-entry-oom.py docs/wsm-win-entry-oom.md

EXTRA_DIST += tests/automated/check-wsm-windows-rollback.py docs/wsm-windows-rollback.md

EXTRA_DIST += tests/automated/check-wsm-windata-alignment.py docs/wsm-windata-alignment.md

EXTRA_DIST += tests/automated/check-wsm-pack-oom.py docs/wsm-pack-oom.md

EXTRA_DIST += tests/automated/check-wsm-win-entry-size.py docs/wsm-win-entry-size.md

EXTRA_DIST += tests/automated/check-wsm-windows-owned.py docs/wsm-windows-owned.md

EXTRA_DIST += tests/automated/check-wsm-windows-nested-ownership.py docs/wsm-windows-nested-ownership.md

EXTRA_DIST += tests/automated/check-wsm-free-idempotent.py docs/wsm-free-idempotent.md

EXTRA_DIST += tests/automated/check-wsm-reply-callback-lifecycle.py docs/wsm-reply-callback-lifecycle.md

EXTRA_DIST += tests/automated/check-wsm-reply-null-data.py docs/wsm-reply-null-data.md

EXTRA_DIST += tests/automated/check-wsm-reply-null-context.py docs/wsm-reply-null-context.md

EXTRA_DIST += tests/automated/check-wsm-config-clear-pointers.py docs/wsm-config-clear-pointers.md

EXTRA_DIST += tests/automated/check-wsm-config-pointer-lifecycle.py docs/wsm-config-pointer-lifecycle.md

EXTRA_DIST += tests/automated/check-wsm-target-conversion-null.py docs/wsm-target-conversion-null.md

EXTRA_DIST += tests/automated/check-wsm-packer-config-null.py docs/wsm-packer-config-null.md

EXTRA_DIST += tests/automated/check-wsm-wm-target-mapping.py docs/wsm-wm-target-mapping.md

EXTRA_DIST += tests/automated/check-wsm-win-data-lookup-null.py docs/wsm-win-data-lookup-null.md
EXTRA_DIST += tests/automated/check-wsm-win-data-allocation-width.py docs/wsm-win-data-allocation-width.md
EXTRA_DIST += tests/automated/check-wsm-list-payload-allocation-width.py docs/wsm-list-payload-allocation-width.md
EXTRA_DIST += tests/automated/check-wsm-config-reply-allocation-width.py docs/wsm-config-reply-allocation-width.md
EXTRA_DIST += tests/automated/wsm-config-replacement.c tests/automated/run-wsm-config-replacement.py
EXTRA_DIST += tests/automated/check-wsm-card16-list-limit.py
EXTRA_DIST += tests/automated/check-wsm-display-inputs.py

EXTRA_DIST += tests/automated/check-wsm-atom-init-rollback.py docs/wsm-atom-init-rollback.md

EXTRA_DIST += tests/automated/check-wsm-quark-string-null.py docs/wsm-quark-string-null.md

EXTRA_DIST += tests/automated/check-wsm-pack-string-null.py docs/wsm-pack-string-null.md

EXTRA_DIST += tests/automated/check-wsm-extension-size-null.py docs/wsm-extension-size-null.md

EXTRA_DIST += tests/automated/check-wsm-config-reply-arrays.py docs/wsm-config-reply-arrays.md

EXTRA_DIST += tests/automated/check-wsm-reply-array-state.py docs/wsm-reply-array-state.md

EXTRA_DIST += tests/automated/check-wsm-extension-array-state.py docs/wsm-extension-array-state.md

EXTRA_DIST += tests/automated/check-wsm-request-array-state.py docs/wsm-request-array-state.md

EXTRA_DIST += tests/automated/check-wsm-nested-array-state.py docs/wsm-nested-array-state.md

EXTRA_DIST += tests/automated/check-wsm-wire-width.py docs/wsm-wire-width.md

EXTRA_DIST += tests/automated/check-wsm-request-counts.py docs/wsm-request-counts.md
EXTRA_DIST += tests/automated/check-wsm-reply-counts.py docs/wsm-reply-counts.md
EXTRA_DIST += tests/automated/check-wsm-reply-config-null.py docs/wsm-reply-config-null.md
EXTRA_DIST += tests/automated/check-wsm-unpack-null.py docs/wsm-unpack-null.md
EXTRA_DIST += tests/automated/check-wsm-free-null.py docs/wsm-free-null.md
EXTRA_DIST += tests/automated/check-mwm-db-name-suffix.py docs/mwm-db-name-suffix.md
EXTRA_DIST += tests/automated/check-mwm-home-path.py docs/mwm-home-path.md
EXTRA_DIST += tests/automated/check-mwm-session-path.py docs/mwm-session-path.md
EXTRA_DIST += tests/automated/check-mwm-locale-allocation.py docs/mwm-locale-allocation.md
EXTRA_DIST += tests/automated/check-mwm-system-menu-allocation.py docs/mwm-system-menu-allocation.md
EXTRA_DIST += tests/automated/check-mwm-catalog-allocation.py docs/mwm-catalog-allocation.md
EXTRA_DIST += tests/automated/check-mwm-feedback-allocation.py docs/mwm-feedback-allocation.md
EXTRA_DIST += tests/automated/check-mwm-menu-args-allocation.py docs/mwm-menu-args-allocation.md
EXTRA_DIST += tests/automated/check-mwm-inline-menu-allocation.py docs/mwm-inline-menu-allocation.md
EXTRA_DIST += tests/automated/check-mwm-error-bounds.py docs/mwm-error-allocation-widths.md
EXTRA_DIST += tests/automated/check-mwm-property-warning-bounds.py docs/mwm-property-warning-allocation.md
EXTRA_DIST += tests/automated/check-mwm-font-warning-allocation.py docs/mwm-font-warning-allocation.md
EXTRA_DIST += tests/automated/check-mwm-screen-warp-warning.py docs/mwm-screen-warp-warning-allocation.md
EXTRA_DIST += tests/automated/check-mwm-bitmap-cache-path-allocation.py docs/mwm-bitmap-cache-path-allocation.md
EXTRA_DIST += tests/automated/check-mwm-menu-pane-name-allocation.py docs/mwm-menu-pane-name-allocation.md
EXTRA_DIST += tests/automated/check-mwm-nls-string-allocation.py docs/mwm-nls-string-allocation.md
EXTRA_DIST += tests/automated/check-mwm-workspace-string-allocation.py docs/mwm-workspace-string-allocation.md
EXTRA_DIST += tests/automated/check-mwm-error-format-allocation.py docs/mwm-error-format-allocation.md
EXTRA_DIST += tests/automated/check-mwm-backdrop-path-allocation.py docs/mwm-backdrop-path-allocation.md
EXTRA_DIST += tests/automated/check-mwm-property-array-allocation.py docs/mwm-property-array-allocation.md
EXTRA_DIST += tests/automated/check-mwm-command-window-array-width.py docs/mwm-command-window-array-width.md
EXTRA_DIST += tests/automated/check-colormap-reference-oom.py docs/mwm-colormap-reference-width.md
EXTRA_DIST += tests/automated/check-transient-list-growth.py docs/transient-list-growth.md
EXTRA_DIST += tests/automated/check-mwm-session-command-vector-width.py docs/mwm-session-command-vector-width.md
EXTRA_DIST += tests/automated/check-mwm-query-xid-growth.py docs/mwm-query-xid-growth.md
EXTRA_DIST += tests/automated/check-mwm-session-workspace-growth.py docs/mwm-session-workspace-growth.md

EXTRA_DIST += tests/automated/check-protocol-list-bounds.py

EXTRA_DIST += tests/automated/check-latin-lower-bounds.py

EXTRA_DIST += tests/automated/check-font-family-bounds.py

EXTRA_DIST += tests/automated/check-reference-overview-links.py docs/reference-overview.md
EXTRA_DIST += tests/automated/check-xpm-create-image-size.py
EXTRA_DIST += tests/automated/check-info-bar-redisplay-guard.py
EXTRA_DIST += tests/automated/check-number-box-redisplay-guard.py
EXTRA_DIST += tests/automated/check-stepper-native.c tests/automated/run-stepper-native.py
EXTRA_DIST += tests/automated/check-rating-control-geometry-guards.py docs/rating-control-geometry-guards.md
EXTRA_DIST += tests/automated/check-progress-bar-redisplay-guards.py
EXTRA_DIST += tests/automated/check-date-picker-redisplay-guard.py
EXTRA_DIST += tests/automated/check-spinner-redisplay-guards.py
EXTRA_DIST += tests/automated/check-data-grid-redisplay-guards.py
EXTRA_DIST += tests/automated/check-time-picker-redisplay-guard.py
EXTRA_DIST += tests/automated/check-tree-view-redisplay-guards.py
EXTRA_DIST += tests/automated/check-calendar-geometry-guards.py
EXTRA_DIST += tests/automated/check-breadcrumb-bar-redisplay-guards.py
EXTRA_DIST += tests/automated/check-arrow-button-redisplay-guards.py
EXTRA_DIST += tests/automated/check-arrow-button-gadget-redisplay-guards.py
EXTRA_DIST += tests/automated/check-frame-shadow-redisplay-guards.py
EXTRA_DIST += tests/automated/check-separator-redisplay-guards.py
EXTRA_DIST += tests/automated/check-drawn-button-shadow-redisplay-guards.py
EXTRA_DIST += tests/automated/check-scale-value-redisplay-guards.py
EXTRA_DIST += tests/automated/check-form-shadow-redisplay-guards.py
EXTRA_DIST += tests/automated/check-cascade-button-shadow-redisplay-guards.py
EXTRA_DIST += tests/automated/check-cascade-button-gadget-shadow-redisplay-guards.py
EXTRA_DIST += tests/automated/check-bulletin-board-shadow-redisplay-guards.py
EXTRA_DIST += tests/automated/check-color-selector-layout-bounds.py
EXTRA_DIST += tests/automated/check-toggle-pixmap-center-bounds.py
EXTRA_DIST += tests/automated/check-gallery-screenshot-runner.py \
              tests/automated/check-gallery-screenshot-matrix.py \
              tests/automated/run-gallery-screenshot-matrix.py
EXTRA_DIST += tests/automated/check-gallery-screenshot-assets.py tests/automated/generate-gallery-screenshot-manifest.py docs/gallery-screenshots

EXTRA_DIST += ckmotif-9.pc.in ckmotif-mrm-9.pc.in ckmotif-uil-9.pc.in
EXTRA_DIST += tests/automated/check-c-pkgconfig-install.py \
              tests/automated/run-c-pkgconfig-consumers.py
EXTRA_DIST += cpp/ckmotif++/motif_support.hpp ckmotif++-9.pc.in
EXTRA_DIST += tests/cpp/support_lifecycle.cpp
EXTRA_DIST += tests/automated/run-cpp-support-prototype.py
EXTRA_DIST += tests/automated/check-cxx-support-install.py

pkgconfigdir = $(libdir)/pkgconfig
pkgconfig_DATA = ckmotif-9.pc ckmotif-mrm-9.pc ckmotif-uil-9.pc

if CXX_SUPPORT
ckmotifxxincludedir = $(includedir)/ckmotif++
ckmotifxxinclude_HEADERS = cpp/ckmotif++/motif_support.hpp
pkgconfig_DATA += ckmotif++-9.pc
endif

EXTRA_DIST += scripts/generate-dialog-icons.py \
              tests/automated/check-dialog-icons.c \
              tests/automated/run-dialog-icons.py
.PHONY: check-dialog-artwork
check-local: check-dialog-artwork
check-dialog-artwork:
	$(PYTHON) $(srcdir)/scripts/generate-dialog-icons.py --check

EXTRA_DIST += tests/automated/check-appearance-density.c \
              tests/automated/check-appearance-roles.c \
              tests/automated/appearance-roles.uil

EXTRA_DIST += tests/automated/check-periodic-appearance.c \
              tests/automated/run-periodic-appearance.py

EXTRA_DIST += tests/automated/check-static-link-math.py
EXTRA_DIST += tests/automated/check-xmstring-entry-text-input.py

EXTRA_DIST += docs/periodic-modern-appearance.md

EXTRA_DIST += tests/automated/check-arrow-bounds.c tests/automated/run-arrow-bounds.py

EXTRA_DIST += tests/automated/check-composite-appearance-fonts.c \
              tests/automated/run-composite-appearance-fonts.py

EXTRA_DIST += tests/automated/check-notebook-appearance.c \
              tests/automated/run-notebook-appearance.py

EXTRA_DIST += tests/automated/check-modern-toggles.c \
              tests/automated/run-modern-toggles.py

EXTRA_DIST += tests/automated/check-scrolled-window-fit.c \
              tests/automated/run-scrolled-window-fit.py docs/scrolled-window-fit.md

EXTRA_DIST += tests/automated/check-segmented-geometry.c \
              tests/automated/run-segmented-geometry.py

EXTRA_DIST += tests/automated/check-tree-view-colors.c \
              tests/automated/run-tree-view-colors.py

EXTRA_DIST += tests/automated/check-gallery-toolkit-defaults.py

EXTRA_DIST += tests/automated/check-tree-view-metrics.c \
              tests/automated/run-tree-view-metrics.py

EXTRA_DIST += tests/automated/check-scrolled-appearance.c \
              tests/automated/run-scrolled-appearance.py

EXTRA_DIST += tests/automated/check-tree-view-order.c \
              tests/automated/run-tree-view-order.py
EXTRA_DIST += tests/automated/check-tree-view-preorder-allocation.py
EXTRA_DIST += tests/automated/check-dropdown-selection-inputs.py
EXTRA_DIST += tests/automated/check-dropdown-negotiation-contract.py
EXTRA_DIST += tests/automated/check-mainwindow-width-query-bounds.py
EXTRA_DIST += tests/automated/check-render-table-property-header.py
EXTRA_DIST += tests/automated/check-render-table-final-record.py

EXTRA_DIST += tests/automated/check-tree-view-disclosure.c \
              tests/automated/run-tree-view-disclosure.py

EXTRA_DIST += tests/automated/check-modern-fields.c \
              tests/automated/run-modern-fields.py

EXTRA_DIST += tests/automated/check-appearance-dimensions.c \
              tests/automated/run-appearance-dimensions.py

EXTRA_DIST += tests/automated/check-sidebar-header.c \
              tests/automated/run-sidebar-header.py
EXTRA_DIST += tests/automated/check-modern-arrows.c \
              tests/automated/run-modern-arrows.py
EXTRA_DIST += tests/automated/check-arrow-sizing.c \
              tests/automated/run-arrow-sizing.py

EXTRA_DIST += tests/automated/check-modern-scrollbars.c \
              tests/automated/run-modern-scrollbars.py

EXTRA_DIST += tests/automated/check-modern-buttons.c \
              tests/automated/run-modern-buttons.py

EXTRA_DIST += tests/automated/check-disabled-labels.c \
              tests/automated/run-disabled-labels.py

EXTRA_DIST += tests/automated/check-default-button-geometry.c \
              tests/automated/run-default-button-geometry.py

EXTRA_DIST += tests/automated/check-modern-borders.c \
              tests/automated/run-modern-borders.py

EXTRA_DIST += tests/automated/check-action-icons.c \
              tests/automated/run-action-icons.py

EXTRA_DIST += tests/automated/check-chip-geometry.c \
              tests/automated/run-chip-geometry.py \
              tests/automated/check-chip-interaction.c \
              tests/automated/run-chip-interaction.py

EXTRA_DIST += tests/automated/check-modern-rounding.c \
              tests/automated/run-modern-rounding.py

EXTRA_DIST += tests/automated/check-tree-connections.c \
              tests/automated/run-tree-connections.py

EXTRA_DIST += tests/automated/check-ring-raster.c \
              tests/automated/run-ring-raster.py

EXTRA_DIST += tests/automated/check-ring-fonts.c \
              tests/automated/run-ring-fonts.py

EXTRA_DIST += tests/automated/check-composite-arrows.c \
              tests/automated/run-composite-arrows.py

EXTRA_DIST += tests/automated/check-modern-scale.c \
              tests/automated/run-modern-scale.py

EXTRA_DIST += tests/automated/check-scrollbar-interactions.c \
              tests/automated/run-scrollbar-interactions.py

EXTRA_DIST += tests/automated/check-option-menu-appearance.c \
              tests/automated/run-option-menu-appearance.py

EXTRA_DIST += tests/automated/check-composite-frames.c \
              tests/automated/run-composite-frames.py

EXTRA_DIST += tests/automated/check-spinbox-height.c \
              tests/automated/run-spinbox-height.py

EXTRA_DIST += tests/automated/check-tab-padding.c \
              tests/automated/run-tab-padding.py

EXTRA_DIST += tests/automated/check-tab-repaint.c \
              tests/automated/run-tab-repaint.py

EXTRA_DIST += tests/automated/check-dialog-spacing.c \
              tests/automated/run-dialog-spacing.py

EXTRA_DIST += tests/automated/run-gallery-window-geometry.py

EXTRA_DIST += tests/automated/check-tree-view-accessibility.c tests/automated/run-tree-view-accessibility.py
EXTRA_DIST += tests/automated/check-tree-view-activation.c tests/automated/run-tree-view-activation.py
EXTRA_DIST += tests/automated/check-tree-view-scroll.c tests/automated/run-tree-view-scroll.py
EXTRA_DIST += tests/automated/check-click-focus.c tests/automated/run-click-focus.py

EXTRA_DIST += tests/automated/run-gallery-pages.py

EXTRA_DIST += tests/automated/check-scrolled-wheel.c tests/automated/run-scrolled-wheel.py

EXTRA_DIST += docs/scrolled-window-wheel.md

EXTRA_DIST += tests/automated/check-tab-scrolling.c tests/automated/run-tab-scrolling.py

EXTRA_DIST += tests/automated/check-container-disclosure.c tests/automated/run-container-disclosure.py

EXTRA_DIST += tests/automated/check-buttonbox-negotiation.c \
              tests/automated/run-buttonbox-negotiation.py

EXTRA_DIST += tests/automated/check-rowcolumn-layout-reentry.c \
              tests/automated/run-rowcolumn-layout-reentry.py

EXTRA_DIST += tests/automated/check-code-role-fonts.c \
              tests/automated/run-code-role-fonts.py

EXTRA_DIST += tests/automated/check-link-geometry.c tests/automated/run-link-geometry.py

EXTRA_DIST += tests/automated/check-dropdown-negotiation.c tests/automated/run-dropdown-negotiation.py

EXTRA_DIST += tests/automated/check-label-geometry.c tests/automated/run-label-geometry.py

EXTRA_DIST += tests/automated/check-section-geometry.c tests/automated/run-section-geometry.py

EXTRA_DIST += scripts/generate-action-icons.py

EXTRA_DIST += tests/automated/check-avatar-rendering.c \
              tests/automated/run-avatar-rendering.py

EXTRA_DIST += tests/automated/check-avatar-geometry.c \
              tests/automated/run-avatar-geometry.py

EXTRA_DIST += tests/automated/check-divider-geometry.c \
              tests/automated/run-divider-geometry.py

EXTRA_DIST += tests/automated/check-numberbox-editing.c \
              tests/automated/run-numberbox-editing.py

EXTRA_DIST += tests/automated/check-numberbox-geometry.c \
              tests/automated/run-numberbox-geometry.py

EXTRA_DIST += tests/automated/check-textfield-activation-lifetime.c \
              tests/automated/run-textfield-activation-lifetime.py

EXTRA_DIST += tests/automated/check-numberbox-colors.c \
              tests/automated/run-numberbox-colors.py

EXTRA_DIST += tests/automated/check-textfield-setstring-lifetime.c \
              tests/automated/run-textfield-setstring-lifetime.py

EXTRA_DIST += tests/automated/check-pushbutton-sensitivity.c tests/automated/run-pushbutton-sensitivity.py

EXTRA_DIST += tests/automated/check-numeric-accessibility.c tests/automated/run-numeric-accessibility.py

EXTRA_DIST += tests/automated/check-accessible-protocol-roles.c tests/automated/run-accessible-protocol-roles.py

EXTRA_DIST += tests/automated/check-colorpicker-native.c tests/automated/run-colorpicker-native.py

EXTRA_DIST += tests/automated/check-colorpicker-modes.c tests/automated/run-colorpicker-modes.py

EXTRA_DIST += tests/automated/check-segmented-selection.c tests/automated/run-segmented-selection.py

EXTRA_DIST += tests/automated/check-searchbox-layout.c tests/automated/run-searchbox-layout.py

EXTRA_DIST += tests/automated/check-autosuggest-native.c tests/automated/run-autosuggest-native.py

EXTRA_DIST += tests/automated/check-list-sensitivity.c tests/automated/run-list-sensitivity.py

# Periodic reference captures and their provenance travel with source releases.
EXTRA_DIST += scripts/capture-periodic-docs.py docs/periodic-screenshots

EXTRA_DIST += tests/automated/check-xmstring-compact-layout.py

EXTRA_DIST += docs/messagebox-symbol-palette.md

EXTRA_DIST += tests/automated/check-prompt-layout.c tests/automated/check-prompt-geometry.py

EXTRA_DIST += tests/automated/check-iconlabel-layout.c tests/automated/run-iconlabel-layout.py

EXTRA_DIST += tests/automated/check-toggle-switch-pixels.c tests/automated/run-toggle-switch-pixels.py

EXTRA_DIST += tests/automated/check-toggle-switch-failures.c tests/automated/run-toggle-switch-failures.py

EXTRA_DIST += tests/automated/check-toggle-switch-live.c tests/automated/run-toggle-switch-live.py

EXTRA_DIST += tests/automated/check-toggle-switch-colormap.c tests/automated/run-toggle-switch-colormap.py

EXTRA_DIST += tests/automated/check-toggle-gadget-margins.c tests/automated/run-toggle-gadget-margins.py

EXTRA_DIST += tests/automated/check-classic-menu-padding.c tests/automated/run-classic-menu-padding.py

EXTRA_DIST += tests/automated/check-rating-layout.c tests/automated/run-rating-layout.py
EXTRA_DIST += tests/automated/check-notebook-appearance.c \
              tests/automated/run-notebook-appearance.py

EXTRA_DIST += tests/automated/check-scrolled-window-fit.c \
              tests/automated/run-scrolled-window-fit.py docs/scrolled-window-fit.md

EXTRA_DIST += tests/automated/check-textout-position-visible-branches.py

EXTRA_DIST += docs/modern-integration-qualification.md

EXTRA_DIST += tests/automated/check-text-replace-gap.c tests/automated/run-text-replace-gap.py

EXTRA_DIST += tests/automated/check-column-label-lifetime.c tests/automated/run-column-label-lifetime.py

EXTRA_DIST += tests/automated/check-scaled-bitmap-depth.c tests/automated/run-scaled-bitmap-depth.py

EXTRA_DIST += docs/modern-integration-validation.json

EXTRA_DIST += tests/automated/check-modern-c-generator.py \
              tests/automated/check-symbol-aliases.py

EXTRA_DIST += tests/automated/check-mrm-modern-c.c

EXTRA_DIST += tests/automated/check-wml-typed-attributes.c \
              tests/automated/modern-c-attributes.wml \
              tests/automated/check-uil-modern-c.c \
              tests/automated/run-modern-c-portability.py

EXTRA_DIST += tests/automated/check-mwm-modern-c.c

EXTRA_DIST += CHANGES.md

EXTRA_DIST += docs/modern-c-portability-validation.json

EXTRA_DIST += tests/automated/check-buffered-paint.c docs/buffered-painting.md
EXTRA_DIST += tests/automated/run-buffered-paint.py
EXTRA_DIST += tests/automated/check-text-source-lines.c
EXTRA_DIST += tests/automated/native-window.h
EXTRA_DIST += docs/validation/buffered-painting-macos-20261101.json

EXTRA_DIST += docs/mwm-workspace-manager.md tests/automated/probe-mwm-workspace.c \
              tests/automated/mwm-workspace-integration.c \
              tests/automated/run-mwm-workspace-integration.py \
              tests/automated/run-wsm-wire-validation.py tests/automated/wsm-wire-validation.c \
              tests/automated/run-gallery-demo-launch.py tests/automated/check-gallery-demo-catalogue.py

EXTRA_DIST += tests/automated/run-mwm-numeric-keysym.py

EXTRA_DIST += tests/automated/run-uil-user-widget-references.py


EXTRA_DIST += tests/automated/traversal-root-shell.c

EXTRA_DIST += tests/automated/run-mwm-command-tree-lifecycle.py

EXTRA_DIST += tests/automated/check-workspace-signal-dispatch.py

EXTRA_DIST += tests/automated/run-gallery-installed-demos.py

EXTRA_DIST += tests/automated/check-mwm-client-context-lifecycle.py

EXTRA_DIST += tests/automated/run-panner-context-index.py

EXTRA_DIST += tests/automated/check-gallery-capture-viewability.py

EXTRA_DIST += docs/mwm-workspace-validation.json
EXTRA_DIST += tests/automated/check-buffered-text.c

EXTRA_DIST += tests/automated/check-toolbar-icon-surfaces.c
EXTRA_DIST += tests/automated/run-toolbar-icon-surfaces.py

EXTRA_DIST += docs/validation/toolbar-icon-surfaces-macos-20261101.json

EXTRA_DIST += docs/validation/macos-svg-20261101.json

EXTRA_DIST += docs/validation/macos-dialog-demos-20261101.json

EXTRA_DIST += tests/automated/check-container-appearance.c \
              tests/automated/run-container-appearance.py \
              docs/validation/macos-container-20261101.json

EXTRA_DIST += tests/automated/check-outline-connections.c \
              tests/automated/run-outline-connections.py \
              docs/validation/macos-outline-20261101.json

EXTRA_DIST += tests/automated/check-infobar-action-layout.py
EXTRA_DIST += tests/automated/check-infobar-query-geometry.py
EXTRA_DIST += tests/automated/check-outline-initialize-list.py
EXTRA_DIST += tests/automated/check-tree-converter-abi.py
EXTRA_DIST += tests/automated/check-legacy-converter-abi.py
EXTRA_DIST += tests/automated/check-iconbutton-string-conversion.py
EXTRA_DIST += tests/automated/check-tabbox-mode-converter.py
EXTRA_DIST += tests/automated/check-directory-cache-path-capacity.py
EXTRA_DIST += tests/automated/check-directory-entry-list-growth.py
EXTRA_DIST += tests/automated/check-virtual-binding-converter-bounds.py
EXTRA_DIST += tests/automated/check-virtual-key-result-bounds.py
EXTRA_DIST += tests/automated/check-virtual-binding-property-length.py
EXTRA_DIST += tests/automated/check-virtual-binding-converter-inputs.py
EXTRA_DIST += tests/automated/check-virtual-binding-fallback-inputs.py
EXTRA_DIST += tests/automated/check-mwm-identity-inputs.py

EXTRA_DIST += tests/automated/check-avatar-modern.c \
              tests/automated/run-avatar-modern.py

EXTRA_DIST += docs/validation/macos-avatar-20261101.json

EXTRA_DIST += tests/automated/check-cascade-appearance.c \
              tests/automated/run-cascade-appearance.py

EXTRA_DIST += docs/validation/macos-cascade-20261101.json

EXTRA_DIST += tests/automated/run-gallery-dialog-shell.py

EXTRA_DIST += docs/validation/macos-dialog-shell-20261101.json

EXTRA_DIST += tests/automated/run-gallery-demo-reflow.py \
              tests/automated/run-airport-behavior.py \
              tests/automated/check-appearance-visual-object-lifetime.c \
              tests/automated/run-modern-macos-audit.py \
              tests/automated/check-modern-audit-controls.c \
              tests/automated/check-modern-status-colors.c \
              tests/automated/check-tab-color-state.c \
              tests/automated/check-xmstring-disjoint-clip.c \
              tests/automated/check-callback-dispatch-allocation.py \
              docs/demo-launch-appearance.md docs/airport-demo.md \
              docs/appearance-object-lifetime.md \
              docs/validation/macos-demo-airport-20261102.json

EXTRA_DIST += docs/validation/periodic-push-feedback-20261102.json

EXTRA_DIST += tests/automated/check-container-relayout-metrics.c \
              docs/validation/periodic-font-menu-20261102.json

EXTRA_DIST += docs/demo-help.md tests/automated/check-help-geometry.c \
              tests/automated/run-help-geometry.py

EXTRA_DIST += tests/automated/sanitized_sources.py \
              tests/automated/check-xmstring-stream-bounds.c \
              tests/automated/run-xmstring-stream-bounds.py \
              tests/automated/check-resconvert-list-bounds.c \
              tests/automated/run-resconvert-list-bounds.py \
              tests/automated/check-mrm-literal-bounds.c \
              tests/automated/run-mrm-literal-bounds.py

EXTRA_DIST += tests/automated/check-mrm-icon-bounds.c \
              tests/automated/run-mrm-icon-bounds.py

EXTRA_DIST += tests/automated/check-mrm-value-bounds.c \
              tests/automated/run-mrm-value-bounds.py \
              tests/automated/check-hardening-defect-ratchet.py \
              tests/automated/check-untrusted-input-audit-wp43.py \
              docs/untrusted-input-audit-wp43.md \
              tests/automated/check-fuzz-targets-wp44.py \
              tests/fuzz/fuzz-xpm-image.c \
              tests/fuzz/fuzz-mwm-parsers.c \
              tests/fuzz/fuzz-uil-wmd.c \
              tests/fuzz/fuzz-transfer-payloads.c \
              tests/fuzz/fuzz-svg-loader.c \
              tests/fuzz/corpus/transfer-payloads \
              tests/fuzz/corpus/svg-loader \
              tests/automated/check-xrm-appearance-startup.c \
              tests/automated/run-xrm-appearance-startup.py \
              tests/automated/check-xrm-appearance-startup-wp45.py \
              tests/automated/check-elevated-button-label-bg.c \
              tests/automated/run-elevated-button-label-bg.py \
              docs/wayland-backend.md \
              tests/automated/check-wayland-backend.c \
              tests/automated/run-wayland-backend.py \
              tests/Toolkit/Im/ibus_engine.py \
              tests/Toolkit/Im/local_compose.Compose \
              tests/Toolkit/Im/local_compose.c \
              tests/Toolkit/Im/local_compose.py \
              tests/automated/run-ime-local-compose.py \
              tests/automated/run-ime-ibus-service.py \
              tests/automated/run-accessibility-orca-journey.py

# Consolidated historical bugfix-note archives.
EXTRA_DIST += docs/bugfix-notes-archive-02.md \
              docs/bugfix-notes-archive-03.md \
              docs/bugfix-notes-archive-04.md \
              docs/bugfix-notes-archive-05.md \
              docs/bugfix-notes-archive-06.md \
              docs/bugfix-notes-archive-07.md \
              docs/bugfix-notes-archive-08.md \
              docs/bugfix-notes-archive-09.md \
              docs/bugfix-notes-archive-10.md \
              docs/bugfix-notes-archive-11.md \
              docs/bugfix-notes-archive-12.md \
              docs/bugfix-notes-archive-13.md \
              docs/bugfix-notes-archive-14.md \
              docs/bugfix-notes-archive.md

EXTRA_DIST += tests/automated/check-extra-dist.py \
              scripts/run-source-checks.py \
              tests/automated/check-dialog-icon-precedence.c \
              tests/automated/run-dialog-icon-precedence.py \
              tests/automated/check-dnd-finish-reentrancy.c \
              tests/automated/run-dnd-finish-reentrancy.py \
              docs/labeled-scale.md \
              tests/automated/check-labeled-scale.c \
              tests/automated/run-labeled-scale.py \
              tests/automated/check-labeled-scale-public-api.py \
              docs/header-bar.md \
              tests/automated/check-header-bar.c \
              tests/automated/run-header-bar.py \
              tests/automated/check-header-bar-client-only.py \
              tests/automated/check-tree-view-lazy.c \
              tests/automated/run-tree-view-lazy.py \
              tests/automated/check-data-grid-virtual.c \
              tests/automated/run-data-grid-virtual.py \
              tests/automated/check-virtual-models-abi9.py \
              docs/stack-layout.md \
              tests/automated/check-stack-layout.c \
              tests/automated/run-stack-layout.py \
              tests/automated/check-stack-layout-contract.py \
              docs/flex-layout.md \
              tests/automated/check-flex-layout.c \
              tests/automated/run-flex-layout.py \
              tests/automated/check-flex-layout-contract.py \
              docs/grid-layout.md \
              tests/automated/check-grid-layout.c \
              tests/automated/run-grid-layout.py \
              tests/automated/check-grid-layout-contract.py \
              docs/overlay-layout.md \
              docs/split-layout.md \
              docs/dock-layout.md \
              tests/automated/check-overlay-layout.c \
              tests/automated/run-overlay-layout.py \
              tests/automated/check-split-layout.c \
              tests/automated/run-split-layout.py \
              tests/automated/check-dock-layout.c \
              tests/automated/run-dock-layout.py \
              tests/automated/check-wp33-layouts-contract.py \
              tests/automated/additive-widgets.uil \
              tests/automated/check-uil-additive-widgets.c \
              tests/automated/run-uil-additive-widgets.py \
              tests/automated/check-additive-man3-pages.py \
              docs/ui-thread-completion.md \
              tests/automated/check-ui-completion.c \
              tests/automated/run-ui-completion.py \
              tests/automated/check-ui-completion-contract.py \
              tests/automated/check-uil-mrm-hardening.c \
              tests/automated/check-uil-mrm-hardening.py \
              tests/automated/run-uil-mrm-hardening.py
