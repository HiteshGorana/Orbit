# Orbit design system

Read this before changing any UI. Orbit is a keyboard-first native macOS utility. Keep common
actions quick, visible and reachable by mouse. Use compact controls, real app icons and short
labels. Preserve the user's work, focus and screen space. Keep idle CPU and memory costs low.

## Choose the reference before drawing

| Building | Approved visual reference | Start here |
| --- | --- | --- |
| Floating utility, header, workspace list or badge | Workspace Switcher | [Panel factory](src/app/orbit_panel.h) and [Switcher](src/app/workspace_switcher.h) |
| Search, dense results, selection, preview or contextual shortcuts | Clipboard Manager | [Panel](src/clipboard/panel.h), [layout](src/clipboard/layout.h), [drawing](src/clipboard/render.h) and [appearance](src/clipboard/appearance.h) |
| Grouped tools, icons, contextual actions or palettes | Screenshot Toolbar | [Geometry and tools](src/screenshots/toolbar/toolbar.h), [views](src/screenshots/editor/capture_views.h) and [assembly](src/screenshots/toolbar/toolbar_ui.h) |

Inspect all three and follow the closest component for each part. Reuse the helper where
its owner and process allow it. Extend it minimally if needed. Justify new components only
after checking equivalents. Avoid copying feature state or introducing dependencies to share
a style. Keep unrelated surfaces unchanged.

The tables record implementation values. Use the linked definitions when implementing and
update this document with approved changes. Keep [audit findings](docs/design-audit.md)
separate. Geometry is in AppKit points, frames are local `(x, y, width, height)` from the
bottom left unless stated otherwise. Font and SF Symbol pairs are **point size / numeric
weight**. “System” alone uses the size-only system font API. “Digits” means monospaced
digits. Alpha is on the 0–1 scale. A bare semantic color keeps its native alpha.

## Shared rendering

- [native.h](src/shared/native.h) defines `uiInkColor(a)`, called **ink** below. It sets
  `labelColor` alpha to a. **Blue** means `systemBlueColor`. Use semantic colors and resolve
  static layer colors under the effective appearance. Reapply on appearance changes.
- [ui.h](src/shared/ui.h) supplies `newGlassView`, an active (state 1), layer-backed
  `NSVisualEffectView` with masks to bounds for positive radii. These surfaces use
  `UIPopover` (6). Panels blend `BehindWindow` (0), editor tools `WithinWindow` (1).
  AppKit determines blur and material opacity. There is no numeric blur radius or overall
  glass alpha to copy. Use one material for the surface.
- Reuse `indicatorImage()` for the Orbit mark. Its 14 × 14 vector has three tiles of radius
  1.25 and a 0.5 stroke in RGBA (.08, .15, .25, .42). Opaque sRGB gradient endpoints are
  (.48, .18, .98) → (.85, .64, 1) for Local or (.28, .70, 1) → (.65, .89, 1) otherwise,
  then (.79, .81, .85) → (1, 1, 1) and (.69, .71, .75) → (.90, .91, .94).
  Keep these colors specific to the mark. When workspaces are disabled (Window Snapping
  and Off), the menu bar replaces the numbered capsule with a standalone 16 × 16 channel
  mark (`indicatorImageAtSize(16.)`) using native spacing, alignment and hover behavior,
  and appends the Pomodoro countdown or Scratchpad icon beside it when active.
- Use `clipAttrsRetained` for system text attributes, `clipDrawText` for truncating or
  wrapped text and `clipSymbol` for described SF Symbols in manager panels. Release retained
  attributes when replaced. Use `panelLabel` and `uiDivider` from ui.h where native labels
  and NSBox separators fit. The panel hairlines below are explicitly drawn layers.
- **Motion** follows [ui.h](src/shared/ui.h) and `makeGlass` in capture_views.h. Only the
  secondary editor popups in this comparison call `uiReveal`. This CABasicAnimation starts
  opacity at 0 and resolves to the layer value over **0.12 s**, with no custom timing
  function. Reduce Motion skips it. The main toolbar skips reveal. Both list panels and
  the [editor window](src/screenshots/editor/presentation.h) set animation behavior 2.
  No custom slide, scale, hover duration or dismissal curve is specified. Keep input
  immediate and stop unnecessary work when hidden.

## Floating panels

Use `makeOrbitPanel`, `layoutOrbitPanel` and `refreshOrbitPanel` from
[orbit_panel.h](src/app/orbit_panel.h) for compatible manager utilities. Clipboard uses the same factory and extends layout in `clipLayoutPanel` for filters, the scroller, preview and group bar.
Both use a borderless nonactivating NSPanel (mask 1 << 7), clear nonopaque backing,
native shadow, popup-menu level, all Spaces and full-screen auxiliary behavior. They
allow key input and mouse movement. No title bar, traffic lights or extra modal shell.

| Part | Frame or dimensions | Appearance |
| --- | --- | --- |
| Surface | Width W = 460, height = 42 + content + footer area | Radius 14, border 0.5 in ink .10 |
| Header | Height 42, positions below relative to header bottom | Bottom rule (0, 0, W, 1), ink .07 |
| Mark and pipe | (14, 12, 18, 18) and (40, 13, 1, 16) | Orbit mark and ink .14 pipe |
| Search | (48, 10, W − 82, 22) | 13.5 / −.05, ink .92, single line, borderless, clear, focus ring type 1 |
| Close | (W − 32, 10, 22, 22) | xmark 11 / .25, ink .55, Close (Esc) tooltip |
| Footer | Base height 28, hint (12, 6, W − 24, 15) from panel bottom | System 10, alignment argument 1, ink .45, systemOrangeColor for errors |
| Footer rule | (0, footer area height, W, 1) | Ink .07 |

Show only useful sections. Keep a stable width and top anchor during content changes.
Both layouts constrain vertical placement against the visible frame with an 8 point margin.
Switcher opens centered on the pointer's screen, shifted up by .06 × visible height.
[Clipboard positioning](src/clipboard/position.h) anchors at the caret or pointer, starts
6 below, tries 18 above on bottom overflow and corrects overflowing edges by 8.

### Results and interaction states

Both lists start 4 below the top. Content height is row height × clamped count + 8,
plus any Switcher chip bar. Hit testing uses the full row. The highlight insets are
8 horizontally and 2 vertically, radius 8 for both. Use `orbitPanelFill` and `orbitPanelBlue`
where available. Hover never changes geometry or commits the item.

| Priority, highest first | Switcher | Clipboard |
| --- | --- | --- |
| Keyboard selection | Blue .18, .32 with Increase Contrast | Blue .18, .32 with Increase Contrast |
| Marked for group operation | — | Blue .065 and order badge |
| Pointer hover | Ink .045 | Ink .045 |
| Rest | No fill | No fill |
| Row and visible count | 40, 1–10 | 40, 1–8 |

Keep the selection visible during navigation. Separate focus, hover and persistent state.
Use immediate pressed feedback on actionable controls and preserve disabled legibility.
A custom press fill exists for Paste below. Neither list draws a separate pressed row.

## Workspace Switcher

[workspace_switcher.h](src/app/workspace_switcher.h) owns `switcherEnsureAttrs`,
`switcherListDraw`, `switcherChipLayout` and `switcherHitItem`. Use
`orbitWorkspaceBadge` for centered labels with a minimum 4 point left inset and a
width cap of badge width − 8.

| Role | Font | Foreground | Fill |
| --- | --- | --- | --- |
| Selected badge | 12 / .45 digits | White | Blue |
| Occupied | 12 / .35 digits | Ink .88 | Ink .09 |
| Empty | 12 / .25 digits | Ink .76 | Ink .085 |
| App summary / empty fallback | 12 / −.05 | Ink .95 / .66 | — |
| Current tag | 11 / .25 | Blue | — |
| Empty heading | 10.5 / 0 digits | Ink .68 | — |
| Extra app count | 10 / .25 digits | Ink .65 | Ink .10 |

- Row badges start at x 16, height 24, radius 6. Use the largest filtered compact
  label measured with occupied attributes, ceil its width, add 12 and clamp to 28–76.
  The current workspace is the origin workspace, independent of the selected result.
- Leave 12 after the badge. Draw up to 6 real 20 × 20 app icons at stride 24.
  The overflow pill is 18 high, radius 5, width ceil(text width) + 10, followed by 6.
  Reserve 18 at right or tag width + 26. Draw the summary only with more than
  40 left, after a further 6 inset.
- With no query, use one 38 point Empty row. Start at x 60 with 28–76 × 24 badges,
  radius 6 and gap 6. Scroll overflowing badges as whole items. Heading x 16.
- Use ink .72 for the search placeholder and centered 11 point footer. Show Keep,
  Move Window and Back, or only Clear Search when no results match.

### Window Layout

Use [layout_picker.h](src/app/layout_picker.h) for a 600 × 92 graphite glass toolbar with
radius 20. Center the purple gradient Orbit mark (`orbitMarkImage(34., true)`) left of a 50 point
divider so its visible tiles match the 28 point diagrams, and expose the workspace name through
accessibility. Manual, Tiling, Master, Smart and Center use 96 × 72 buttons with 6 point gaps and radius 12.
Draw diagrams with 1.5 point strokes above 14 point medium labels. Keep the saved layout blue,
underline a different keyboard choice and use ink .09 for hover.
Space previews the next Master orientation with a filled primary window and outlined stack.
After 550 ms of Master selection or hover, show the orientation, “Space to rotate” and available
shortcuts in a click-through hint below the button. Reuse the Switcher’s 28 point footer height
and 11 point text. Update the visible hint immediately on rotation and hide it on dismissal.
Hide the Switcher during handoff and preserve its query and selection. Only a click or Return
commits. Disable changes while tiling is paused or multiple displays are attached.

### Scroll window map

The [map](src/app/scroll_map.h) uses the Switcher’s nonactivating glass and the Toolbar’s 44 point
capsule with radius 22. Center it 32 points above the visible bottom edge. Allow 8 points on each
side and 54 per window, compressed to fit. Center 24 point application icons in strip order.
Use 40% opacity for off-screen windows and a rounded 18 × 2 ink underline at y 5 for focus.
Keep icon backgrounds clear. Hide with fewer than two tiles. After one idle second, fade out
over 150 ms. The focus underline reveals over 120 ms. Skip motion under Reduce Motion.

## Clipboard Manager

Use [state.h](src/clipboard/state.h) for dimensions, [appearance.h](src/clipboard/appearance.h)
for `clipEnsureAttrs`, `clipTagBg`, `clipTagTextColor` and `clipRefreshLayerColors`, and
[render.h](src/clipboard/render.h) for drawing.

| Role | Font | Foreground |
| --- | --- | --- |
| Title | 12 / −.05 | Ink .95 |
| Age | 10.5 / 0 digits | Ink .66 |
| Selection order | 8.5 / .4 digits | White on Blue |
| Preview | System 12 / −.05, monospaced 12 for code or stored RTF | Label or stored color |
| Empty or no matches | 12.5 / −.05 | Ink .66 |
| Kind tag | 9 / .25 | Kind blend below |

- Reuse `styleOrbitSearch` for the Switcher placeholder and 11 point centered footer.
  Center the search field at its native single-line height within the 22 point header slot.
  Place removable filter buttons from x 48, height 20, radius 5, gap 5, maximum width 130.
- Source icons are 20 square at x 16. Content starts at x 48. Images aspect-fill 58 × 26
  with radius 5 and 0.5 ink .10 outline. Leave 10 before the title. Keep stacked file icons.
  Without a source icon, start the thumbnail or fallback symbol in the leading column.
- Order badges end at x 41, height 14, minimum width 14. Omit pin indicators.
  Reserve 14 right margin, 32 for age, 8 gap and 44 × 18 for the badge with radius 5.
- Image and directory use Blue, URL systemTealColor, file systemOrangeColor, multi
  systemPurpleColor. Fill alpha .18, text blends the base color .50 toward labelColor.
  Other kinds use ink .10 fill and ink .72 text.
- Empty history shows Esc Close. No matches shows Esc Clear Search. Hide the ellipsis in both states and in preview.
- Preview replaces the mark with a 22 point Back button using chevron.left at 11 / .25, ink .62.
  Show Paste, Copy and Back when available. For combined text, reuse the group bar with the
  Back hint and Copy in place of count and Clear. Keep the separator editable.
- Preview replaces the list with 220 height. Fit images without upscaling. Inset the
  scrollable text view 16 horizontally and 14 vertically. Restore list focus on return.
  Use AppKit's small legacy scroller for the list, y 4, height 8 × 40, knob width 5.

### Group bar and compact controls

[Group bar](src/clipboard/group_bar.h) replaces the hint and ellipsis with a 32 point footer.
Use system 11.5. Count (12, 8, 86, 16) and Clear (300, 4, 54, 24) use ink .62.

| Control | Geometry | Styling specific to this control |
| --- | --- | --- |
| Separator menu | (99, 4, 146, 24) | Native small popup for text groups |
| Custom separator | (249, 5, 48, 22), inner (4, 3, 40, 16), radius 5, border 1 | Ink .06 fill, sRGB (.38, .56, .76, .45) border |
| Paste | (358, 4, 86, 24), radius 6, border 1 | White text, sRGB (.22, .37, .54, 1) fill, (.38, .56, .76, .25) border |
| Paste hover / press | Unchanged frame | Hover (.27, .43, .62, 1), border (.45, .63, .82, .35). Press (.18, .31, .47, 1) with resting border |

## Prompt Manager

[Prompt Manager](src/prompts/panel.h) uses the shared Orbit panel at 640 points wide
with a stable top anchor. The shared Text Expander keeps its 460 point width.
Use the Switcher’s 40 point rows and 8 point selection radius. Folder badges use
`orbitWorkspaceBadge`. The removable search chip uses `orbitFilterButton`,
`orbitLayoutFilter` and `orbitLayoutSearch` with Clipboard Manager.
Show the short preview strip for filtered results. Full preview, Fill Variables
and the [editor](src/prompts/trigger_editor.h) replace the list inline.
Keep the trigger and app rows under Advanced in Prompt Manager.
Edit variable chips in a native popover. Keep the live preview visible below
the scrolling input fields and reuse the editor chips for unresolved values.

## Tasks

[Tasks](src/tasks/panel.h) uses the shared OrbitPanel layout at 560 points with a
stable top anchor. Use 32 point rows, up to ten visible tasks and the Clipboard
filter chips. The inline editor reuses Prompt Manager’s scrolling text view. Grow from
one to four visual lines with up to five suggestions below. Preserve footer height
during conflicts and show Reload and Keep My Draft there. Keep global actions in
More. Use muted, struck-through text and a relative completion date for finished tasks.

## Saved Layouts

[Saved Layouts](src/app/saved_layouts.h) reuses the shared OrbitPanel glass, mark,
search field and footer. The editor is 350 points wide with 32 point app rows,
22 point native icons, 14 point names and 13 point right-aligned position triggers.
Use the native position menu with geometry diagrams, Add App, the shortcut recorder
and the Snap Areas native dropdown and switches. More Options starts collapsed.
Keep Update from Desktop, shortcut options and Save in the 42 point footer.
The picker is 350 points
wide with 40 point rows (up to eight visible with vertical scrolling), dynamic 48 × 26
1 point outlined geometry diagrams, right-aligned shortcuts, a radius 7 translucent
blue selection highlight (`orbitPanelBlue(.26)`), inline 182 point Space preview and a
34 point footer with Apply, Preview, Edit and More.

## Snap Areas

[Snap Areas](src/app/snap_areas.h) reuses `makeOrbitSurface` at 360 × 368 points with
a 46 point header (18 point purple Orbit mark, 15 point title, ellipsis menu and close
button), a 78 point toggle area with small native `NSSwitch` controls for Snap by
dragging and Snap Assist (disabled by default), a 190 point interactive
screen diagram (268 × 146 rounded frame, translucent blue preview of the selected
zone and eight 38 × 28 edge/corner pills with dynamic layout glyphs) and a 54 point
bottom row showing the selected edge name and a right-aligned native borderless
dropdown. Advanced drag options and Reset to Defaults live inside the ellipsis menu.

### Snap Assist

[Snap Assist](src/app/snap_assist.h) reuses `makeOrbitSurface` (`UIPopover` glass,
radius 14, `uiReveal` at 0.12 s) filling the remaining available snapping region.
The 46 point header shows the 18 point Orbit mark, a 1 × 18 ink .14 vertical divider,
“Choose a window” (14.5 / .15) and the close button above an ink .07 hairline.
An adaptive grid maximizes preview area (vertical stacking for two windows in tall
regions, horizontal in wide regions, scrolling when needed) with aspect-preserved
thumbnails (radius 10, subtle blue `controlAccentColor` selection outline) and
centered native 16 × 16 app icons and window titles below. When Screen Recording
access is unavailable, cards fall back to centered native app icons. The 38 point
footer below an ink .07 hairline shows `↩ Select`, `Space Preview` and `Esc Skip`.

### Window Stash Edge Indicators

[Window Stash](src/app/window_stash.h) shows one 16 × 16 point purple/silver Orbit
logo (`orbitMarkImage(16., true)`) per active screen edge, positioned 4 points from
the edge with a subtle drop shadow and no capsule or border. When no windows are
stashed on an edge, the indicator is hidden. Hovering expands the logo over 135 ms
into a flush 40 point frosted glass strip (`UIPopover`, outer corners radius 14,
0.5 point ink .12 border) with 24 × 24 point native app icons, a subtle translucent
hover highlight (34 × 34, radius 9) on the hovered app only and a compact frosted
tooltip pill (`App — Title`). The strip stays expanded while interacting with a
revealed window and collapses back to the Orbit logo when idle.

## Screenshot Toolbar

Use [toolbar.h](src/screenshots/toolbar/toolbar.h) for `tools`, `barOrder`, `toolbarFrame`,
`toolbarButton` and `toolbarHit`. Use the same geometry for drawing and input.
[toolbar_ui.h](src/screenshots/toolbar/toolbar_ui.h) owns `syncToolbar` and `syncCrop`.
These are embedded editor views. Keep them out of exported images.

- Group grip and selection, drawing tools, crop and scrolling capture, history, then
  copy and close. Natural width = 12 + 26 + 18 × 38 + 4 × 10 = **762**. Height 44,
  radius 22. Inset display by 6, cap width at available width. Scale horizontal slot
  offsets and widths by actual width / natural width, starting at offset 6. Slots
  start at y 3 and are 38 high. Grip width 26, divider 10, normal tool 38.
- Center on crop x. Start y at crop minY − 62. If below 6, use crop maxY + 18 when
  crop maxY + 62 is below the inset maximum, otherwise 12. Clamp via `moveBox`.
  Use `toolbarPanel` for anchored popups and `floatingPanel` for secondary controls.
  The latter avoids the bar expanded by 4. Reuse their overflow and collision logic.
- Normal views inset each slot by 2 on both axes, radius 8. Dividers are 1 × 18 at
  y 13 and floor(slot midX). The color swatch is 20 square at y 12, radius 10.
  [capture_views.h](src/screenshots/editor/capture_views.h) supplies `imageView`,
  `toolView`, `toolSymbol`, `popupPanel`, `setTint` and `tintButton`.
- SF Symbols use weight 0 and labelColor. Size 16, except Pencil and Arrow 17,
  Close 15 and compact ratio/format chevrons 10. Shapes uses square.on.circle.
  Custom template images are a 9 × 15 grip (2 × 3 dots of diameter 3, stride 6),
  18 square selection cursor and 16 × 20 scrolling capture, both outlines 1.5.
  Keep the symbol descriptions and tooltips from the tool map.
- [context.h](src/screenshots/toolbar/context.h) maps state through `updateTint`.
  Active Blue .26 wins over hover ink .09, otherwise clear. Dividers use separatorColor.
  Layer tint roles survive appearance changes through `toolAppearanceChanged`.
  Grip alpha .48, unavailable Undo/Redo .38, locked context actions except unlock
  and unavailable zoom steps .35, enabled 1. Delete uses systemRedColor, crop apply
  controlAccentColor, marker reset secondaryLabelColor. The color tool shows the
  actual annotation color.
- Popup radius = min(height, 44) / 2. Standard gap 8, tile radius 8, icon 16,
  system label 13, centered crop label frame height 18. Text formatting shows the
  font name at 13 and size value at 14. Use the native menus in `formatMenu`.

### Popup geometry

[toolbar_controls.h](src/screenshots/toolbar/toolbar_controls.h) defines the frames.
Values below describe the control regions before visual insets.

| Owner | Panel and controls |
| --- | --- |
| choicePanel, shapeChoice, strokeChoice | Width 8 + 40 × count, height 44. Slots 40 × 36 from (4, 4), tiles inset (2, 1). Eraser 148 × 98 with 64 × 54 choices at stride 68 |
| formatRect, formatChoice | 288 × 44, x edges 4, 100, 164, 204, 244, 284. Height 36 |
| cropControl | 208 × 44, x edges 4, 84, 124, 164, 204. Ratio row 336 × 36, x edges 4, 52, 90, 128, 166, 214, 262, 332, height 28, inset (1, 1) |
| contextRect, layerRect | 204 × 32, 31 × 32 slots, tiles inset (2, 3), anchor gap 34 while measuring or 14 otherwise. Layer menu 184 × 136, rows 176 × 32 inset (0, 1) |
| markerRect | 238 × 122, padding 12, 39 square styles, 38 × 28 segments, 42 × 25 start, 34 square reset |
| effectRect, privacyRect | Effects 304 × 44 or 344 × 44 with selection. Privacy 248 × 88 or 248 × 44 for redact, 80 × 36 modes |
| paletteRect, controlRect | 300 × 184, height 228 with fill. Stroke 62 × 34, opacity 160 × 28, style 100 × 30, fill 46 × 30 |

[Markers and strokes](src/screenshots/toolbar/markers_strokes.h), [effects](src/screenshots/toolbar/effects.h)
and [palette](src/screenshots/toolbar/palette.h) implement these controls. Reuse
`drawPopupTile`, `popupDivider` (1 wide, inset 16) and `drawPercent` (4 wide round
track in ink .25, Blue progress, white 12 diameter knob, value ink .95 in 48 × 28
after a 6 gap). Stroke and style labels use ink .95 when enabled and .4 otherwise,
disabled samples .35. Stroke samples use [pen widths](src/screenshots/annotations/annotations.h)
1.5, 3 and 6.

The [annotation swatches](src/screenshots/capture.c) are content colors. RGB in order
is (1, .36, .38), (1, .62, .12), (1, .94, .02), (.25, .88, .45), (.15, .63, 1),
(.75, .48, 1), (1, 1, 1), (0, 0, 0). Draw at alpha 1 in 34 square cells inset 6,
starting at x 14. Ring ink .22 at rest, 1 on hover or selection. Stroke 1, or 2
with the ring expanded by 2 when selected.

## Interaction requirements

Use one floating panel for related steps. Replace its contents inline, preserve query,
selection and scroll position on return, and keep advanced controls collapsed until useful.
Use concise empty states with an immediate next action when available. Avoid stacked
dialogs, nested cards, oversized buttons and permanent instructional paragraphs.

| Context | Existing keyboard and pointer behavior |
| --- | --- |
| Both lists | Up/Down or Control-P/N navigate. Hover and scroll independently. An unmodified digit shortcut requires empty search. Command-only digits also work with a query |
| Switcher | Tab / Shift-Tab browse, Left/Right browse with empty search, 1–9 jump. Return or click commits, Shift with either moves the window. Escape clears search before canceling |
| Clipboard | Tab previews, Return or title click pastes, source icons and tags filter, Backspace removes the last chip with empty search, Shift-Return or Command-Return toggles marks. Command-click or clicking while marked toggles. Shift-click or Shift-arrows extend. 1–8 act on visible rows outside preview. Escape leaves preview, clears a search with no matches, clears marks, then closes |
| Screenshot tools | Use the key and tooltip map in toolbar.h. Keep direct tool shortcuts, Command-Z / Shift-Command-Z, Command-C and Escape available in their editor context |

See [Clipboard keys](src/clipboard/keyboard.h), [pointer handling](src/clipboard/list_events.h),
[contextual hints](src/clipboard/panel_lifecycle.h) and [shortcut reference](SHORTCUTS.md).
Show the relevant actions in the footer. Preserve local meanings of Tab and Escape.
For new forms support forward and reverse Tab traversal, arrows for choices, Return to
confirm and Escape to back out. Consider Command-F for search and Space for preview only
where compatible with text entry and established shortcuts. Preserve native editing,
input composition and focus. Provide mouse access and visible keyboard feedback.

Use accessible names for icon actions, expose state to VoiceOver and supplement color
with text, shape or another cue. Respect light and dark appearance, Increase Contrast,
Reduce Transparency and Reduce Motion. Verify actual behavior before claiming support.

Keep rendering event-driven in Orbit's C and AppKit architecture. Cache reusable images
and attributes, invalidate only affected views, avoid polling and repeated layout, and
release resources and stop timers when idle. Benchmark performance-sensitive changes
under the repository approval rules.

## Required verification for UI changes

1. Record the reference surface, source helpers and states being matched. Follow
   [repository instructions](AGENTS.md) for build, launch and test authorization.
2. When permitted, run Orbit Local and capture the changed states. Compare with the
   Switcher and Clipboard for panel alignment, hierarchy and spacing, and the Toolbar
   for grouped controls. Inspect actual glyphs, baselines, hit areas and dividers.
3. Check empty, populated, long-text and overflow cases. Exercise pointer and keyboard
   navigation, search, focus, hover, press, selection, disabled states and dismissal.
   Check for clipping, unexpected resizing, lost context and functional regressions.
4. Check both appearances, accessibility settings, readable contrast over different
   backgrounds and VoiceOver labels. Report evidence, deviations and every skipped
   check. Distinguish source review, simulated rendering and live interaction.
