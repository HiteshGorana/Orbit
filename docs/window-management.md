# Window management

[← Orbit](../README.md) · [All guides](../README.md#documentation) · [Shortcuts](../SHORTCUTS.md)

## Turn window management on or off

Choose one mode in **Settings → Window Management**. Orbit remembers your choice.

| Mode | What stays active |
| --- | --- |
| Automatic Tiling | Workspaces, automatic layouts, application rules and tile gestures |
| Window Snapping | [Positioning shortcuts](#manual-tiling), [Snap Areas](#snap-areas), [Window Throw](#window-throw), [Window Stash](#window-stash) and [Saved Layouts](#saved-layouts) |
| Off | Only the independent utilities |

Automatic Tiling is the default. If both old options were enabled, Orbit keeps automatic
workspaces. Snapping-only and fully disabled installations retain their previous behavior.

Turning off automatic management restores parked windows, releases workspace shortcuts,
switches the menu bar item to the standalone Orbit icon and hides the workspace number,
layout controls, rules and HUD. Orbit uses an available display
if the original is disconnected. If it cannot confirm that windows are accessible, Orbit
keeps automatic management on and reports the problem.

Quit any other automatic window manager before enabling Orbit’s. Orbit checks Accessibility
access and matches surviving windows to your saved layout. Rules and Pause Tiling are preserved.
Snapping also needs Accessibility. Changing modes requires no restart.

In Window Snapping mode, the menu starts with **Saved Layouts…**, **Save Current Layout…**
and **Window Snapping**. Open the submenu to turn Snap Areas, Window Throw and Window
Stash on or off independently. A checkmark means the feature is on. The three
configuration commands below the separator open their settings even when disabled.

## Snap areas

Open **Window Snapping** and choose **Configure Snap Areas…** to configure drag-to-snap
edges and corners. Toggle **Snap by dragging**, click any of the eight edges or corners on
the screen diagram (or navigate with arrow keys and Tab), and pick an action from the
bottom-right dropdown: halves, quarters, thirds, two-thirds, maximize, center, custom size
or None. Defaults assign left/right halves, corner quarters, top maximize and bottom half.

Drag a window’s title bar toward an assigned edge to show a translucent blue preview.
Release to snap, or move away or press Escape to cancel. Dragging a snapped window away
restores its previous size automatically. Open **…** in the Snap Areas header to configure
haptic feedback, preview animation, activation distance (6, 12 or 24 px), an optional
modifier key and **Reset to Defaults**. All settings persist automatically.

## Window Throw

Open **Window Snapping**, choose **Configure Window Throw…** and turn on the switch. It starts off.
Hover over a visible standard window, including a background window. Hold ⌃⌥ and move
12 points to see the destination. Release a modifier to apply. Return inside the activation
distance to clear the selection, or press Escape to dismiss. Other key presses cancel the
throw and pass through to the shortcut or application.

Left and right select halves of the starting display. Up maximizes, down restores the
previous frame saved by Orbit, and diagonals select quarters. Restore has no preview or
effect without a saved frame. Full-screen, minimized and stashed windows are excluded.

- **General** changes the modifiers and activation distance (6, 12 or 24 points).
  Instead of moving the pointer alone, hold the modifiers and drag with the middle button,
  button 4 or button 5, or select two-finger scrolling on a trackpad. Releasing the mouse
  button also applies the selection.
- **Directions** assigns each direction independently. In **Long Throw**, enable and
  customize a second set of actions. The tab shows the distance needed to trigger them,
  five times the activation distance.
- **Advanced** offers preview only and separate modifiers for moving or resizing from
  anywhere inside a window. Hold the configured combination and drag with the primary
  button. Resize adjusts the bottom-right corner. Release to apply or press Escape to cancel.
  Window Stash and explicit Snap Areas modifiers take priority over these drag gestures.

## Window Stash

Open **Window Snapping**, choose **Configure Window Stash…** and turn on the switch beside the title.
It starts off. Hold Option while dragging a standard window’s title bar to an edge of the
usable desktop. Release on the highlighted edge. Drop above the Dock or below the menu
bar. Shared display boundaries are reserved for moving windows between displays.
Ordinary drags still use Snap Areas. If both features use the same modifier, Stash takes priority.

Hover over a tab for 0.3 seconds to peek. Leave both the window and tab for 0.3 seconds
to hide it, or press Escape. Click the tab to keep the window visible. Option-drag it back to the same edge or another edge to stash it again.
Drag the window away without Option to remove its tab, or drag a tab over another on that edge to swap their positions.
Turn off **Show app icons** for narrow handles. Hover for the window title.

The panel saves the modifier, delays, icon setting and shortcuts. **Advanced** controls
edge distance and tab and highlight animations. Turning Stash off, changing modes or
quitting restores the windows. A display change also clears the tabs and fits the windows
to the available screens. Orbit skips fullscreen, minimized and unsupported windows.

## Saved layouts

In **Window Snapping**, open **Saved Layouts…** and search by layout or app name.
Use ↑/↓ to select, Space to preview without moving windows and Return or a double
click to apply once. Use **… → Undo Last Layout** or ⌘Z to restore surviving windows’
frames, re-minimize restored windows and unhide apps hidden by the last layout.
Undo does not quit launched apps or reconstruct front-to-back order.

Choose **+** to capture the visible desktop (⌘N) or start a custom layout.
**Add App** picks an installed application. Click an app row to choose a position,
enter percentages measured from the top left, select a display, set a window title,
exclude or remove the row, or add another window for the same app. Center uses
two thirds of the usable width and height. **Update from Desktop** replaces the rows
with visible windows and keeps the layout name, shortcut, trigger and options.
Record a modified shortcut and press Return to save. Escape cancels recording or
closes the editor. Changes persist in local preferences when saved.

Use ⌘E to edit or **…** to rename, duplicate (⌘D), import, export or delete (⌘Delete).
Exported property lists can contain document titles. Imports open for review.
Duplicates and imports start in Manual with no shortcut.

**Apply when** defaults to Manual. Choose display connection, disconnection, wake,
application open or Orbit launch to apply once on that event. Application opens
matches any included app. The first matching layout in picker order wins. A newer
trigger supersedes pending work. Leaving Window Snapping cancels pending work.
No layout automation runs in Automatic Tiling or Off.

Expand **More Options** to launch missing apps, restore minimized windows, bring
matches forward, hide unrelated apps, apply to all matching windows or require
exact titles where provided. Extra matching windows use the first eligible row.
By default Orbit remembers each display. Turn this off to keep windows on their
current displays. Positions scale with the usable area in either case.

Orbit stores application identifiers, window titles and geometry in local preferences.
It captures visible standard windows and skips minimized and fullscreen windows. It first
matches surviving windows, then titles, then available windows in relaunched applications.
Launching an application does not reopen specific documents. A slow launch may require
applying again. Positions scale with each display’s usable area. Missing displays fall
back to the main display. Applications can enforce their own minimum sizes.

## Window Layout

Choose **Window Layout…** in the Orbit menu or press **⌃ ⌥ Space** for the active workspace.
In Workspace Switcher, press **⌘ S** for the highlighted result, even when filtering by app.
Browse with Left, Right, Tab or Shift-Tab. Blue marks the saved layout. An underline
marks a different keyboard choice. Return or a click applies the choice.
Escape cancels. Both return to the Switcher when opened there. Clicking outside dismisses the panel.

**Manual** lets apps place windows freely on this workspace. Move, overlap and resize windows
as needed. Orbit remembers the layout choice across restarts.
**Tiling** restores the workspace’s tiling tree. Layout changes require one display and automatic
tiling. Pausing tiling or connecting another display suspends Master and Scroll and keeps the saved preference.

To change the default shortcut, add `ctrl-alt-w = 'window-layout'` under `[mode.main.binding]`.
Existing bindings take precedence. Orbit skips the default when VoiceOver is enabled at registration.

## Master and Stack

Select **Master** to give the focused tiled window the primary area. Press **Space** in the
picker to preview Left, Right, Top, Bottom and Centered in sequence. **Return** applies the
preview and **Esc** discards it. Left and Right start at 65/35. Top and Bottom start at 60/40.
Centered alternates secondary windows between two sides at 25/50/25. With two windows it splits
the area equally. A single window fills the available area.

New windows join the end of the stack. Drag a title bar onto another tile to swap their
positions when `drag-tiles` is enabled. Closing the primary promotes the first secondary.
If minimum sizes exceed available space, Orbit reduces gaps and lets tiles overlap.

Highlight **Master** briefly to see the orientation, the Space gesture and available shortcuts.
Use **⌥ ⇧ R** to rotate and **⌥ ⇧ M** to promote the focused tile. In main mode these defaults
also work with older configurations. Orbit skips each default if its key or action is already bound.
The hint shows successfully registered single-action bindings.
**⌥ H/J/K/L** moves focus left, down, up or right. **⌥ −/=** shrinks or grows the primary area.
Each workspace remembers a separate split for every orientation. Rotating back restores your
last adjustment. Switching layouts preserves the selected orientation and window order. Orbit restores matching windows after
a clean restart. Master changes do not enter the tiling tree’s undo history.

To remap either action, choose an unused key under `[mode.main.binding]`. The default mappings are shown below.

```toml
alt-shift-r = "master rotate"
alt-shift-m = "master promote"
```

## Scroll layout

Smart moves the strip just enough to reveal the focused window. Center aligns its midpoint with
the available area. New windows enter after the previous focus. Existing windows keep their widths.
With the starter bindings, use **⌥ H/L** to focus, **⌥ ⇧ H/L** to reorder and **⌥ −/=** to
resize. You can also drag a window edge. Hold **Option** while scrolling horizontally to pan.
The foreground app can also receive this gesture.

The map appears near the bottom when two or more tiled windows are present. Click an icon to
focus, drag it onto another position to reorder, or hover for the title. The underline marks focus.
Dim icons represent windows outside the display.

For custom shortcuts, add unused keys to your existing `[mode.main.binding]` table. For example,
`alt-ctrl-w = "scroll width 60"` sets the focused window to 60% of the available width.
See [supported commands](../COMPATIBILITY.md#window-management) for all presets.
Orbit saves the mode, position, focus, widths and order with the workspace session on clean exit.
Restoration uses matching windows from the same running applications.

## Keyboard shortcuts

In TOML, `alt` means **Option (⌥)**. The Option shortcuts below come from the starter configuration. Your configuration determines which shortcuts work in automatic mode. [Window Snapping](#manual-tiling) takes over matching Control + Option window shortcuts while enabled.

| Shortcut | Action |
| --- | --- |
| ⌥ + backtick | Return to the last focused window on this workspace |
| ⌥ Z | Undo the last layout change |
| ⌥ ⇧ Z | Redo the last undone change |
| ⇧ ⌘ X | Capture and annotate a screenshot |
| ⌥ 1–9 | Switch to the numbered workspace |
| ⌃ ⌥ 1–9 | Send the focused window there and stay on the current workspace |
| ⌥ S | Prepare a split perpendicular to the current group for the next window |
| ⌥ ⇧ S | Swap with the next window in depth-first order, wrapping at the end |
| ⌥ D | Switch to the `dev` workspace, creating it if needed |
| ⌥ ⇧ D | Send the focused window to `dev` |
| ⌥ ⇧ ; then Esc | Enter service mode, reload the config, and return to main mode |

When a resize binding exits service mode, the HUD shows the direction and amount, such as **Grow width by 50**. A smart resize omits the axis.

## Try a nested layout

1. Start with two tiled windows side by side on workspace 1.
2. Focus the right window, press **⌥ S**, then open a third window. The two right windows should stack vertically while the left window keeps its full height.
3. Press **⌥ ⇧ S** to swap windows. Press **⌥ ⇧ D** to send the focused window to `dev`.
4. Press **⌥ D** to follow it. The menu bar should show `D`. Press **⌥ 1** to return.

## Drag tiles

With automatic tiling active, open three windows and try these gestures. Orbit applies the layout when you release the mouse. **⌥ Z** undoes a drag and **⌥ ⇧ Z** redoes it.

- Drag a shared edge to resize the tiles on either side. Orbit respects known minimum sizes.
- Drag a window by its title bar over the middle of another tile. A full-tile highlight means the windows will swap.
- Drag near the top, bottom, left or right edge of another tile. A half-tile highlight shows which side will receive the window.
- Release away from another tile to cancel a move. The window returns to its place.

The preview depends on the app reporting movement during the drag. Floating windows, fullscreen windows and accordion groups are excluded. [Window rules](configuration.md#window-rules) can make an app float automatically.

## Focus and border

Press **⌥ + backtick** twice to go back and forth between the two most recently focused windows. Orbit skips minimized windows and stays on the current workspace and macOS desktop. This also works while tiling is paused. To remap it, add a binding such as `alt-g = "focus last"` under `[mode.main.binding]`.

The focused-window accent border is off by default (`focus-border-width = 0`). Set `focus-border-width = 2` (1–8) at the top of the configuration to show a rounded, click-through accent border. Fullscreen hides it. Drag previews remain enabled.

## Manual tiling

Enable **Settings → Window Management → Window Snapping** to place the focused window with the shortcuts below.
Drag a title bar to the left or right edge for a half, to a corner for a quarter, to the top
to maximize, or to the bottom for the lower half. Release at the edge to apply the change.
Only the window you move changes position. Other windows may overlap it.

In Automatic Tiling mode, choose **Manual** in Window Layout
for one workspace or **Pause Tiling** for all workspaces. Pausing dims the icon. You can
still switch workspaces, move windows between them and reload the configuration.

| Key with ⌃⌥ | Action |
| --- | --- |
| ← / → | Left / right half |
| ↑ / ↓ | Top / bottom half |
| U / I | Top-left / top-right quarter |
| J / K | Bottom-left / bottom-right quarter |
| D / F / G | Left / middle / right third |
| [ / ] | Move to the previous / next display |
| Return | Maximize within the visible screen area |
| C | Center |
| Backspace (⌫) | Restore the position and size before this window’s last manual shortcut |
| + or = | Make larger |
| − | Make smaller |

Orbit uses the display containing the largest part of the window and leaves space for the menu bar and Dock. Each size step changes width and height by 10% of the visible display dimensions, keeping the window centered around its current position where possible. Apps can enforce their own size limits.

In Automatic Tiling, ⌃⌥← and ⌃⌥→ retain their configured workspace actions.
Custom Tasks and Prompt Manager shortcuts keep priority.

**Restore** works once per window. For example, drag a window into position, press ⌃⌥← to give it the left half, then press ⌃⌥⌫ to return it to the position and size you chose.

Switching away and back while paused restores each window’s manual position and size. If you resume and pause again elsewhere, windows on workspaces you haven’t revisited keep their saved frames.

**Resume Tiling** leaves Manual workspaces in Manual. On automatic workspaces, choose **Resume Tiling** to reapply the saved tile proportions and tile any new eligible windows. This clears each window’s manual restore history. Pausing from the menu lasts until restart. If you disabled automatic tiling during setup, Orbit starts paused until you choose **Resume Tiling**.

## Undo and redo

Orbit remembers the last ten layout changes across workspaces on the current desktop. Press **⌥ Z** once per change and **⌥ ⇧ Z** to redo. Undo returns you to the workspace where the action started. A new edit clears redo. Switching Orbit workspaces and moving focus leave history alone. Switching macOS desktops or moving a managed window between them clears undo and redo.

History covers resizes, swaps, moves between workspaces, splits, joins, flattening, balancing, layout modes, floating and fullscreen. Holding a resize key counts as one edit. A move followed by a switch to the same workspace in one binding also counts as one edit. Closed windows stay closed and newly opened windows stay managed.

The shortcuts are defaults in main mode. Existing bindings take precedence. To remap them, bind `undo` and `redo` under `[mode.main.binding]`. For example, `alt-u = "undo"` replaces the default undo shortcut. Orbit leaves **⌘ Z** alone unless you bind it yourself.

History lives in memory and resets when Orbit quits. It also resets if Orbit reuses a dynamic workspace slot at the 32-workspace limit or the layout exceeds the history buffer.

## Keyboard shortcuts reference

See [Keyboard Shortcuts](../SHORTCUTS.md) for the defaults. The menu bar shows key combinations next to common tools. If macOS cannot register a shortcut, open **Unavailable Shortcuts** to see the affected actions and [retry registration](configuration.md).

## After sleep

Orbit waits for your Mac to wake, your account to become active and the screen to unlock before refreshing windows. It checks displays and Spaces again one second later to catch displays that reconnect after wake.

## Workspace switching HUD

<img src="assets/workspace-hud.png" width="88" alt="Workspace 2 indicator">

When a shortcut changes your workspace, a small panel at the selected position shows the menu bar icon at twice its usual size alongside the destination label. For example, **Option + 3** shows the icon and **3** with the starter bindings.

The panel ignores clicks and leaves keyboard focus alone. Rapid switches update the same panel, which disappears 700 ms after the last update.

The same panel shows **Service Mode** until you leave that mode. Escape with the starter bindings shows **Main Mode** for 700 ms. An action followed by a return to main shows the action instead. For example, `["flatten-workspace-tree", "mode main"]` shows **Layout Flattened**.

Run `make overview-test` in a graphical session to check HUD sizing and reuse, labels, shortcut handling, dismissal and monitor cleanup with simulated input.

## Native macOS desktops

Each macOS desktop remembers its own active Orbit workspace, window layout and focus. The workspace names and shortcuts are shared. For example, workspace 1 can hold Chrome on Desktop 1, Terminal on Desktop 2 and Mail on Desktop 3. The menu bar shows `1` in all three cases.

- Press **⌃ ⌥ 2** to send the selected window to workspace 2 on the same desktop. Press **⌥ 2** to see it.
- Use Mission Control to move a window between macOS desktops. Orbit checks ownership when it discovers or rescans an app and when you switch desktops. A move may take until the next scan or switch to appear.

Orbit tracks up to 32 native desktop IDs at once. When the table fills, it can reuse a deleted desktop's slot after its windows move or close. If any display lacks a valid list of Spaces, Orbit keeps every slot intact. Orbit relies on private WindowServer functions that can change between macOS releases. If desktop detection is unavailable at launch, all desktops share one workspace set. If an individual lookup fails, Orbit keeps a known window on its last confirmed desktop and defers managing a new window until it can identify its desktop.

### External monitors

Orbit manages one active workspace at a time on the current macOS desktop. With two displays connected, **⌥ 3** opens workspace 3 on that desktop. It does not search other desktops for a matching workspace or focus another monitor by number.

To move the active workspace to the next display, bind `move-workspace-to-monitor --wrap-around next`. The command cycles through connected displays and has no effect with one display.

If a display disconnects while a floating window is parked, Orbit brings the window back on the workspace’s current display when its saved frame is completely offscreen. This also applies to manual windows while tiling is paused.

## Resume a workspace layout

Leave your apps open, choose **Quit Orbit**, then reopen Orbit. On a clean quit, Orbit saves each desktop’s active workspace, window assignments, floating status, display indices, and nested tile order and proportions in local macOS preferences. Windows return to their original frames while Orbit is closed.

`src/tiling/workspaces/workspace_session.h` saves and validates workspace trees. Duplicate workspace roots invalidate the entire saved layout before any windows move. `src/manager_lifecycle.h` reads and writes session preferences at startup and clean shutdown.

On the first scan after launch, Orbit looks up each desktop by its macOS ID and matches each window by PID, process start time, and window ID. It skips closed windows. Relaunched apps and windows that appear later follow normal discovery. If no windows match, Orbit starts with the default layout. A crash or forced quit leaves original frame restoration to the recovery worker. If the recovery channel fills up or closes, Orbit stops and restores managed windows so it never moves a new window without recording its original frame.

## When a tile reaches its minimum size

If an app returns the same larger width or height after Orbit retries a resize, Orbit treats that dimension as the window’s minimum. Windows may briefly overlap while Orbit checks the result. If an app silently lowers its minimum, Orbit needs to observe a smaller frame before it can release the old limit.

Orbit reserves enough space for each nested group and divides the remaining space among its neighbors according to their existing proportions. For example, if one tile needs 400 points of a 1,000-point row with no gaps, neighbors weighted 1 to 2 receive 200 and 400 points.

If a tile or Orbit fullscreen window repeatedly settles one point below its requested height, Orbit remembers the limit for that window at the same vertical position and height. Manual placement also respects a confirmed display-height limit. A display refresh clears it.

Orbit reduces gaps when necessary. If the windows still cannot fit on the workspace’s display, it keeps their minimum sizes and spreads the overlap across the split. Move a window to another workspace or float it to free space. Accordion layouts overlap by design.
