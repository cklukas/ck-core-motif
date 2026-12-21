# Reference by topic

This page is the starting point for the detailed Motif maintenance notes.
The site navigation intentionally stays short; individual fix notes remain
available through search and the generated site index, while these topics
provide stable paths to the material most useful when integrating or
debugging a client.

For a broader route through the issue notes, use the [maintenance overview](maintenance-overview.md)
or the [MWM and window-management overview](mwm-overview.md).

## Build, compatibility, and qualification

- [Build and test workflow](build.md) — configure, build, test, and inspect an installed library.
- [ABI and compatibility](abi.md) — native ABI epoch 9 compatibility promises and rebuild boundaries.
- [UI-thread completion marshalling](ui-thread-completion.md) — additive `<Xm/Completion.h>` channel, cancellation token, and widget-target marshalling API (WP-14).
- [Native Wayland backend](wayland-backend.md) — optional XWayland-free Wayland runtime backend and protocol support.
- [Hardening and sanitizers](hardening.md) — C23 hardening warning baseline and sanitizer builds.
- [CI matrix](ci.md) — multi-architecture GCC/Clang, ASan+UBSan, TSan, Wayland/SIMD/multihead, fuzz replay, and macOS XQuartz coverage.
- [Maintenance review](maintenance-review.md) — current review scope and remaining qualification work.
- [Current status](status.md) — platform and feature qualification status.

## Appearance, gallery, and layout managers

- [Appearance profiles](appearance-profiles.md) — `classic`, `modern-light`, `modern-dark`, and `high-contrast` profiles, density presets, and semantic palette tokens.
- [Display scale override](display-scale-override.md) — live per-display DPI scaling transactions.
- [Component gallery](modern-gallery.md) — `ckmotif-gallery` covering 113 public widget classes and interactive examples.
- [Component catalogue](modern-gallery-components.md) — manifest-backed per-class gallery reference.
- [Reusable native components](components.md) — design boundaries and inventory of additive controls and layout managers.
- [StackLayout](stack-layout.md) — linear horizontal/vertical stack layout with stretch and alignment.
- [FlexLayout](flex-layout.md) — wrapping flex/flow container with gap and justification.
- [GridLayout](grid-layout.md) — explicit row/column tracks, spans, and alignment.
- [OverlayLayout](overlay-layout.md) — stacked base-and-overlay composition with hit-test pass-through.
- [SplitLayout](split-layout.md) — resizable two-pane split container with proportional/fixed resize and keyboard/accessible divider control.
- [DockLayout](dock-layout.md) — edge-docked panes around a central workspace with collapsible drawers.

## Additive controls and data views

- [HeaderBar](header-bar.md) — client-area leading/title/trailing bar with priority overflow menu.
- [Toolbar](toolbar.md) — action strip with priority overflow popup and keyboard/pointer support.
- [Sidebar](sidebar.md) — collapsible navigation sidebar with focus restoration.
- [StatusBar](status-bar.md) — priority-ordered status segments with overflow accounting.
- [TreeView](tree-view.md) — hierarchical tree view with lazy child loading and AT-SPI tree semantics.
- [DataGrid](data-grid.md) — virtualized tabular grid with sorting, selection, and keyboard navigation.
- [LabeledScale](labeled-scale.md) — slider paired with live value/tick presentation and accessible value actions.
- [Disclosure](disclosure.md) — collapsible content section with stable child host.
- [FormSection](form-section.md) — titled form section with header/footer presentation.
- [CommandPalette](command-palette.md) — filterable keyboard command launcher.
- [ProgressBar](progress-bar.md), [ProgressRing](progress-ring.md), [Spinner](spinner.md), [Skeleton](skeleton.md), and [Stepper](stepper.md) — progress, loading, and multi-step indicators.
- [Badge](badge.md), [Chip](chip.md), [Avatar](avatar.md), [IconLabel and Divider](icon-label-divider.md), and [Link](link.md) — compact identity, status, and navigation primitives.
- [Toast](toast.md), [InfoBar](info-bar.md), [Flyout](flyout.md), [TeachingTip](teaching-tip.md), and [Prompt](prompt.md) — transient feedback, anchored surfaces, and input prompts.
- [Calendar](calendar.md), [DatePicker](date-picker.md), and [TimePicker](time-picker.md) — date and time selection controls.

## Text, Unicode, and input

- [Unicode support](unicode.md) — locale, composition, shaping, and input behavior.
- [Non-text Unicode coverage](nontext-unicode.md) — multilingual labels, lists, menus, and other widgets.
- [XmList query teardown guards](list-query-destroy-guards.md) — make public list queries safe during destruction.
- [DataGrid query teardown guards](datagrid-query-destroy-guards.md) — keep model queries out of released DataGrid state.
- [Collection-widget query teardown guards](collection-query-destroy-guards.md) — make modern collection queries safe during destruction.
- [Value-control teardown guards](value-control-destroy-guards.md) — keep value and state APIs out of released control state.
- [Legacy dialog teardown guards](dialog-teardown-guards.md) — keep dialog child helpers safe during destruction.
- [Text-source bounds](text-source-bounds.md) — safe range and size handling in text sources.
- [Input-method rollback](vendor-im-string-rollback.md) — failure cleanup at the input-method boundary.
- [Mrm legacy font-list replacement cleanup](mrm-fontlist-replacement-cleanup.md) — release rejected old-format replacements consistently.

## Rendering, images, and display metrics

- [Image scaling](image-scaling.md) — scaling behavior and compatibility constraints.
- [Image scaling allocation guards](image-scaling-allocations.md) — malformed or oversized image handling.
- [Image scaling coordinate bounds](image-scaling-coordinate-bounds.md) — coordinate conversion limits.
- [DPI control metrics](dpi-control-metrics.md) — display-aware sizing rules.
- [Theme configuration](theme-configuration.md) — classic and optional visual configuration.
- [Desktop color-cell allocation](desktop-color-cells-allocation.md) — safe icon-color population under colormap pressure.

## Selection, drag-and-drop, and data conversion

- [Motif text selection targets](motif-textsel-targets.md) — target discovery and conversion behavior.
- [Selection-box compound text](motif-selectionbox-compound-text.md) — compound-string selection data.
- [Drag-and-drop target allocation](dragbs-targets-allocation-guards.md) — allocation failure handling.
- [Container tab conversion](container-tabs.md) — container data conversion and tab behavior.
- [FileSB qualified-mask allocation](motif-filesb-qualified-mask.md) — bounded file-selection mask assembly.
- [FileSB full-path value allocation](motif-filesb-value-buffer.md) — bounded directory/filename assembly.
- [Rendition warning name](rendition-warning-name.md) — safe Xt diagnostics for null rendition tags.
- [Segmented gallery example](segmented-gallery-example.md) — real item construction and safe child management.
- [Status-bar layout allocation](status-bar-layout-allocation.md) — clean overflow reporting when layout scratch storage is unavailable.
- [FileSB filter-mask allocation](motif-filesb-filter-mask-update.md) — bounded full-path filter assembly.
- [FileSB resource filter-mask allocation](motif-filesb-resource-filter-mask.md) — bounded navigation filter updates.
- [FileSB item-filter allocation](motif-filesb-item-filter.md) — bounded restored filter assembly.
- [DialogShell name allocation width](dialogshell-name-allocation-width.md) — bounded suffix construction.

## MWM and window-management protocol

- [Protocol property element-count bounds](protocol-property-count-width.md) — keep dynamic protocol properties within Xlib's count contract.
- [MWM protocol overview](mwm-protocol-oom.md) — protocol conversion and allocation-failure behavior.
- [MWM resource-key construction bounds](mwm-resource-key-bounds.md) — keep generated X resource names within the legacy buffer.
- [Mrm wide-character fixup cleanup](mrm-wide-character-fixup-cleanup.md) — release failed legacy character conversion storage.
- [MWM graphics-list allocation](mwm-graphics-list-allocation.md) — bounded rectangle-list growth.
- [MWM client workspace-list allocation](mwm-client-workspace-list-allocation.md) — bounded per-client workspace state.
- [MWM argument-vector allocation](mwm-argv-allocation.md) — bounded initialization argument copies.
- [MWM virtual-key replacement allocation](mwm-virtual-key-replacement-allocation.md) — fail-closed optional remapping growth.
- [MWM WSM session-file path bounds](mwm-session-path.md) — safe session path construction.
- [MWM locale-copy allocation](mwm-locale-allocation.md) — width-checked locale copying.
- [MWM localized system-menu allocation](mwm-system-menu-allocation.md) — safe generated-menu sizing.
- [MWM catalog-string allocation](mwm-catalog-allocation.md) — checked localized-string copies.
- [MWM feedback catalog allocation](mwm-feedback-allocation.md) — safe confirmation prompts.
- [MWM menu argument allocation](mwm-menu-args-allocation.md) — width-checked formatted arguments.
- [MWM inline-menu allocation widths](mwm-inline-menu-allocation.md) — reject unrepresentable inline menu strings.
- [MWM diagnostic allocation widths](mwm-error-allocation-widths.md) — guard formatted warning sizes.
- [MWM property-warning allocation widths](mwm-property-warning-allocation.md) — guard shared localized warnings.
- [MWM font-warning allocation widths](mwm-font-warning-allocation.md) — guard appearance-font diagnostics.
- [MWM screen-warp warning allocation widths](mwm-screen-warp-warning-allocation.md) — guard unmanaged-screen diagnostics.
- [MWM bitmap-cache path allocation](mwm-bitmap-cache-path-allocation.md) — guard cached bitmap path copies.
- [MWM failed bitmap-cache loads](mwm-bitmap-cache-failure-cleanup.md) — release failed-load resources before slot reuse.
- [MWM network-file fallback](mwm-network-file-fallback.md) — retain the separated host when ToolTalk path expansion falls back.
- [MWM menu-pane name allocation](mwm-menu-pane-name-allocation.md) — guard parsed menu names.
- [MWM NLS catalog-string allocation](mwm-nls-string-allocation.md) — centralize localized-string sizing.
- [MWM workspace-string allocation](mwm-workspace-string-allocation.md) — reuse checked workspace copies.
- [MWM X-error format allocation](mwm-error-format-allocation.md) — guard DEBUG error-format copies.
- [MWM backdrop-request path allocation](mwm-backdrop-path-allocation.md) — guard WSM request paths.
- [MWM property-array allocation](mwm-property-array-allocation.md) — guard X11 property counts.
- [MWM command window-array width](mwm-command-window-array-width.md) — guard WSM command counts.
- [MWM command window-list loop widths](mwm-command-window-loop-width.md) — retain protocol count width during traversal.
- [MWM command-tree allocation failures](mwm-command-tree-allocation.md) — preserve existing commands when replacement allocation fails.
- [MWM button-event callback dispatch](mwm-button-event-dispatch.md) — pass button bindings through the declared event type.
- [MWM timestamp property event](mwm-timestamp-property-event.md) — request zero-item property notifications without undefined data.
- [MWM colormap-reference array width](mwm-colormap-reference-width.md) — guard dynamic reference lists.
- [MWM transient-list growth](transient-list-growth.md) — propagate temporary-list allocation failure.
- [MWM session command-vector width](mwm-session-command-vector-width.md) — guard restore vectors.
- [MWM query-XID buffer growth](mwm-query-xid-growth.md) — guard protocol conversion growth.
- [MWM workspace-protocol allocation failures](mwm-workspace-protocol-oom.md) — retain a safe empty protocol result on allocation failure.
- [MWM workspace transient-tree traversal](mwm-workspace-tree-walk.md) — avoid stack exhaustion while walking deep client hierarchies.
- [MWM transient-tree traversal](mwm-transient-tree-walk.md) — keep modal and restacking walks iterative for deep dialog chains.
- [MWM workspace callback input lifecycle](mwm-workspace-callback-inputs.md) — reject detached asynchronous callback state safely.
- [MWM transient-property refresh](mwm-transient-property-reset.md) — discard stale managed leaders after `WM_TRANSIENT_FOR` changes.
- [MWM embedded transient leader fallback](mwm-embedded-transient-leader.md) — retain a valid owner if the front-panel lookup is unavailable.
- [MWM client-message initialization](mwm-client-message-initialization.md) — clear unused X11 payload words.
- [MWM keyboard-state mask typing](mwm-keyboard-state-mask.md) — use explicit unsigned XKB group bits.
- [MWM double-click time validation](mwm-double-click-time.md) — reject non-positive signed thresholds.
- [MWM session workspace-string growth](mwm-session-workspace-growth.md) — guard joined session names.
- [MWM session geometry persistence](mwm-session-geometry.md) — keep saved client dimensions representable.
- [MWM home-directory path bounds](mwm-home-path.md) — bounded legacy home-path resolution.
- [MWM session database suffix updates](mwm-db-name-suffix.md) — bounded session-name suffix handling.
- [Workspace-management command messages](command-message-argument-allocation.md) — bounded command-message construction.
- [WSM string unpack allocation](wsm-unpack-string-oom.md) — safe failure handling for decoded strings.
- [WSM empty-collection decoding](wsm-empty-collection-unpack.md) — accept valid zero-count wire lists without a zero-byte allocation.
- [WSM null input streams](wsm-unpack-null.md) — tolerate empty decoder inputs safely.
- [WSM configuration-string failure](wsm-config-string-oom.md) — rollback of partial format updates.
- [WSM window-entry allocation](wsm-win-entry-oom.md) — safe decoding of variable-length entry arrays.
- [WSM window-list rollback](wsm-windows-rollback.md) — cleanup of partial request decoding.
- [WSM window-data alignment](wsm-windata-alignment.md) — preserve stream offsets on data OOM.
- [WSM window-data allocation width](wsm-win-data-allocation-width.md) — bound decoded data arrays.
- [WSM list-payload allocation width](wsm-list-payload-allocation-width.md) — bound typed value lists.
- [WSM configuration-reply allocation width](wsm-config-reply-allocation-width.md) — bound decoded attribute arrays.
- [WSM message packing allocation](wsm-pack-oom.md) — reject non-empty buffer OOM safely.
- [WSM window-entry reply sizing](wsm-win-entry-size.md) — account for both variable arrays.
- [WSM window-request ownership](wsm-windows-owned.md) — track decoded array ownership correctly.
- [WSM nested window-array ownership](wsm-windows-nested-ownership.md) — initialize and release nested property arrays.
- [WSM cleanup idempotence](wsm-free-idempotent.md) — prevent repeated cleanup from double-freeing.
- [WSM cleanup null-safety](wsm-free-null.md) — tolerate partial cleanup structures safely.
- [WSM reply callback lifecycle](wsm-reply-callback-lifecycle.md) — guard optional callbacks and failure cleanup.
- [WSM null transfer data](wsm-reply-null-data.md) — handle malformed selection callbacks safely.
- [WSM null request context](wsm-reply-null-context.md) — guard missing pending-request state.
- [WSM configuration rollback pointers](wsm-config-clear-pointers.md) — clear freed attribute-array references.
- [WSM configuration pointer lifetime](wsm-config-pointer-lifecycle.md) — initialize and release arrays independently of counts.
- [WSM target conversion allocation failure](wsm-target-conversion-null.md) — handle missing display metadata safely.
- [WSM packer configuration failure](wsm-packer-config-null.md) — reject missing format metadata safely.
- [WSM WM-target mapping](wsm-wm-target-mapping.md) — map WM-specific atoms in both directions.
- [WSM window-data lookup](wsm-win-data-lookup-null.md) — reject null or empty data lists safely.
- [WSM atom initialization rollback](wsm-atom-init-rollback.md) — discard partial display metadata safely.
- [WSM configuration quark serialization](wsm-quark-string-null.md) — handle invalid quarks without crashing.
- [WSM string packing](wsm-pack-string-null.md) — serialize null strings safely.
- [WSM extension sizing](wsm-extension-size-null.md) — size null entries consistently.
- [WSM configuration reply arrays](wsm-config-reply-arrays.md) — validate count/array consistency.
- [WSM reply array state](wsm-reply-array-state.md) — validate state-list pointers before sizing.
- [WSM extension array state](wsm-extension-array-state.md) — validate extension-list pointers.
- [WSM request array state](wsm-request-array-state.md) — validate request arrays before packing.
- [WSM nested array state](wsm-nested-array-state.md) — validate per-record lists before sizing.
- [WSM property wire width](wsm-wire-width.md) — size serialized properties at protocol width.
- [WSM request counts](wsm-request-counts.md) — reject negative list counts before packing.
- [WSM reply counts](wsm-reply-counts.md) — reject negative reply list counts before packing.
- [WSM reply configuration metadata](wsm-reply-config-null.md) — reject unavailable formats safely.
- [WM state read guards](wmstate-read-guards.md) — safe handling of window-manager state properties.

## Accessibility and diagnostics

- [Accessibility support](accessibility.md) — AT-SPI integration and qualification boundaries.
- [UIL listing safety](uil-listing.md) — bounded compiler listing output.
- [Documentation build](documentation.md) — generated reference and hosted-site behavior.

The detailed notes are intentionally small and issue-focused. When a topic
needs a broader design decision, the review and status pages above are the
authoritative summaries.
