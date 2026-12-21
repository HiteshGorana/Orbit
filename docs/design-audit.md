# Orbit UI audit findings

Source review of Workspace Switcher, Clipboard Manager and Screenshot Toolbar at
`8dbee88`. These observations are separate from the [design requirements](../DESIGN.md).
No visual or accessibility failure is inferred solely from source.

## Inconsistencies to review

| Area | Evidence | What to check before changing anything |
| --- | --- | --- |
| Selection color | [Clipboard group controls](../src/clipboard/group_bar.h) use fixed opaque sRGB (.22, .37, .54, 1) and white text. [List selection](../src/clipboard/render.h) uses system blue .18 and [toolbar selection](../src/screenshots/editor/capture_views.h) uses system blue .26. Crop apply uses controlAccentColor in [syncCrop](../src/screenshots/toolbar/toolbar_ui.h). | Compare active states in both appearances and with a non-blue system accent. Keep annotation colors independent. |
| Disabled actions | [Undo and Redo](../src/screenshots/toolbar/toolbar_ui.h) use .38 opacity. [Zoom limits](../src/screenshots/toolbar/effects.h) and [locked actions](../src/screenshots/toolbar/context.h) use .35. | Compare unavailable icons side by side on the same capture. |
| Alignment constants | [Panel hint](../src/app/orbit_panel.h), [Clipboard hint](../src/clipboard/panel.h) and [eraser labels](../src/screenshots/toolbar/markers_strokes.h) pass literal 1. [Crop labels](../src/screenshots/toolbar/toolbar_ui.h) choose `TARGET_ABI_USES_IOS_VALUES ? 1 : 2` (center on macOS), while [format values](../src/screenshots/toolbar/context.h) choose `TARGET_ABI_USES_IOS_VALUES ? 2 : 1` (right on macOS). | Verify actual alignment in the target ABI before assuming identical centering; literal 1 is right-aligned on macOS. |
| Shortcut presentation | [Switcher](../src/app/workspace_switcher.h) and [Clipboard](../src/clipboard.h) separate hints with spaces. [Clipboard marked mode](../src/clipboard/panel_lifecycle.h) adds bullets. Tab browses workspaces but previews clipboard content. | Check discoverability and clipping in each mode. Preserve existing key behavior. |
| Overflow affordance | [Clipboard](../src/clipboard/panel.h) creates a persistent scroller for overflowing results. [Switcher](../src/app/workspace_switcher.h) scrolls via offset and wheel without that scroller. | Compare discoverability with more than 8 Clipboard items and 10 Switcher rows. |
| Parallel panel definitions | [OrbitPanel](../src/app/orbit_panel.h) and [Clipboard layout](../src/clipboard/layout.h) independently encode the same 460 width, 42 header, 28 footer and header frames. | This is a maintenance risk. Review both implementations whenever shared geometry changes. |

## Contextual differences to preserve

- Switcher rows are 40 high for workspace badges and app summaries. Clipboard rows
  are 34 high with fixed metadata columns. Both use the same highlight insets.
- Floating panels use behind-window blending and radius 14. Toolbar glass blends
  within the captured editor and uses radius 22 for a 44 high capsule.
- Toolbar popups reveal over .12 seconds. Neither list panel uses that reveal.
  The current code provides no universal animation duration.

## Verification gaps

The shared [glass and motion helpers](../src/shared/ui.h) explicitly guard the reveal
for Reduce Motion. The inspected paths rely on AppKit materials and semantic colors
without equivalent explicit checks for Reduce Transparency or Increase Contrast.
Verify native results and custom fills under those settings. Check keyboard focus and
VoiceOver exposure of custom-drawn rows and image-view actions on macOS. Tooltip
strings and image descriptions alone do not establish full keyboard or VoiceOver access.
