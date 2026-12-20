<p align="center">
  <img src="docs/assets/orbit.png" width="128" height="128" alt="">
</p>
<h1 align="center">Orbit</h1>
<p align="center"><strong>A keyboard-driven tiling window manager for macOS</strong></p>
<p align="center">
  <a href="docs/assets/orbit-demo.mp4">48-second demo</a> ·
  <a href="#screenshots">Screenshots</a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="SHORTCUTS.md">Shortcuts</a> ·
  <a href="#optional-configuration">Configuration</a> ·
  <a href="CONTRIBUTING.md">Contribute</a> ·
  <a href="LICENSE">MIT license</a>
</p>

Orbit lives in the menu bar. It tiles windows as you open them, keeps the active workspace in view and lets you move between layouts without reaching for the mouse. It’s an experimental native Mac app written in C17.

<p align="center">
  <img src="docs/assets/welcome.png" width="584" alt="Orbit welcome screen with a sample tiled layout of Safari, Notes and Terminal">
</p>

| What you can do | Where to start |
| --- | --- |
| Arrange windows in nested groups or place them by hand | [Nested layouts](#try-a-nested-layout) · [Manual tiling](#manual-tiling) |
| Switch workspaces and bring back a saved layout | [Workspace HUD](#workspace-switching-hud) · [Resume a layout](#resume-a-workspace-layout) |
| Search recent copies and paste several in order | [Clipboard History](#clipboard-history) |
| Capture a scrolling region and annotate it | [Screenshots](#screenshot-capture) · macOS 14+ |
| Run a focus timer from the menu bar | [Pomodoro](#pomodoro) |

## Screenshots

The interactive tutorial lets you practice switching workspaces and moving windows before Orbit arranges your desktop.

| Switch workspaces | Move a window |
| :---: | :---: |
| ![Option 2 selects workspace 2](docs/assets/switch-workspace.png) | ![Control Option 1 moves Terminal to workspace 1](docs/assets/move-window.png) |
| **[Clipboard History](#clipboard-history)** | **[Screenshot editor](#screenshot-capture)** |
| ![Clipboard search with five sample entries](docs/assets/clipboard.png) | ![Crop selection and annotation toolbar over the welcome screen](docs/assets/screenshot-editor.png) |

## Quick start

### Build from source

On a Mac with Xcode Command Line Tools installed, run the following in Terminal.
The `-` signing identity creates an ad hoc build without a personal signing certificate.

```sh
git clone https://github.com/HiteshGorana/Orbit.git
cd Orbit
make all SIGN_IDENTITY=-
open build/Orbit.app
```

For repeat builds, see [signing and development](#build-and-test). To try the tutorial without managing real windows, replace the last command with `make onboarding SIGN_IDENTITY=-`.

### First launch

1. Quit AeroC and AeroSpace before starting window management. Choose **Move to Applications** or **Use Here**. Orbit never replaces an existing installation.
2. Choose the recommended settings or import a [compatible AeroSpace configuration](COMPATIBILITY.md). Orbit leaves your file untouched.
3. Grant **Accessibility** in System Settings so Orbit can move and resize windows. Return to Orbit to practice on a simulated desktop or choose **Skip**.
4. Choose **Start Orbit**. With the recommended settings, press **⌃ ⌥ 2** to send the focused window to workspace 2, then **⌥ 2** to follow it. Press **⌥ 1** to return.

Click the workspace number in the menu bar to **Pause Tiling**, replay **Welcome to Orbit…** or quit.

> **Privacy** — [Clipboard recording](#clipboard-history) starts enabled. Unmarked secrets can appear in memory until you quit. Turn off **Record Clipboard** in the menu bar to pause it. Orbit requests Screen Recording access when you first use [screenshot capture](#screenshot-capture).

## Optional configuration

Orbit checks `~/.aerospace.toml` first and falls back to `~/.config/aerospace/aerospace.toml`. With neither file present, Orbit uses the following defaults. To customize them, save a copy as `~/.aerospace.toml` and restart.

```toml
persistent-workspaces = ["1", "2"]

[mode.main.binding]
alt-1 = "workspace 1"
alt-2 = "workspace 2"
ctrl-alt-1 = "move-node-to-workspace 1"
ctrl-alt-2 = "move-node-to-workspace 2"
alt-s = "split opposite"
alt-shift-s = "swap --wrap-around dfs-next"
alt-d = "workspace dev"
ctrl-alt-d = "move-node-to-workspace dev"
alt-shift-semicolon = "mode service"

[mode.service.binding]
esc = ["reload-config", "mode main"]
```

If you import an AeroSpace configuration, include at least one shortcut in `[mode.main.binding]`. To inspect the parsed bindings without registering shortcuts, run this from the repository root after building.

```sh
build/Orbit.app/Contents/MacOS/Orbit --check-config
```

### Menu bar and login

On macOS 13 or later, click the workspace label and choose **Start at Login** to launch Orbit automatically when you sign in. If macOS asks for approval, enable Orbit in Login Items. Choose the checked menu item again to turn it off. Keep the app in the location where you enabled it.

The build includes `resources/Orbit.icns` as the Finder icon for `Orbit.app`. The menu bar badge pairs a blue and silver tiling icon with the active workspace label in Light and Dark Mode. Orbit displays `dev` (in any capitalization) as `D` in the badge and switching HUD. The configuration keeps the full workspace name.

The badge shows the final workspace by the time each shortcut finishes, even if the shortcut switches workspaces several times. When switching between single digits, Orbit keeps the label width steady unless a wider digit needs more room. Names and multi-digit numbers use automatic sizing.

## Native macOS desktops

Each macOS desktop remembers its own active Orbit workspace, window layout and focus. The workspace names and shortcuts are shared. For example, workspace 1 can hold Chrome on Desktop 1, Terminal on Desktop 2 and Mail on Desktop 3. The menu bar shows `1` in all three cases.

- Press **⌃ ⌥ 2** to send the selected window to workspace 2 on the same desktop. Press **⌥ 2** to see it.
- Use Mission Control to move a window between macOS desktops. Orbit checks ownership when it discovers or rescans an app and when you switch desktops. A move may take until the next scan or switch to appear.

Orbit tracks up to 32 native desktop IDs at once. When the table fills, it can reuse a deleted desktop's slot after its windows move or close. If any display lacks a valid list of Spaces, Orbit keeps every slot intact. Orbit relies on private WindowServer functions that can change between macOS releases. If desktop detection is unavailable at launch, all desktops share one workspace set. If an individual lookup fails, Orbit keeps a known window on its last confirmed desktop and defers managing a new window until it can identify its desktop.

### External monitors

Orbit manages one active workspace at a time on the current macOS desktop. With two displays connected, **⌥ 3** opens workspace 3 on that desktop. It does not search other desktops for a matching workspace or focus another monitor by number.

To move the active workspace to the next display, bind `move-workspace-to-monitor --wrap-around next`. The command cycles through connected displays and has no effect with one display.

## Resume a workspace layout

Leave your apps open, choose **Quit Orbit**, then reopen Orbit. On a clean quit, Orbit saves each desktop’s active workspace, window assignments, floating status, display indices, and nested tile order and proportions in local macOS preferences. Windows return to their original frames while Orbit is closed.

`src/tiling/workspaces/workspace_session.h` saves and validates workspace trees. Duplicate workspace roots invalidate the entire saved layout before any windows move. `src/manager_lifecycle.h` reads and writes session preferences at startup and clean shutdown.

On the first scan after launch, Orbit looks up each desktop by its macOS ID and matches each window by PID, process start time, and window ID. It skips closed windows. Relaunched apps and windows that appear later follow normal discovery. If no windows match, Orbit starts with the default layout. A crash or forced quit leaves original frame restoration to the recovery worker. If the recovery channel fills up or closes, Orbit stops and restores managed windows so it never moves a new window without recording its original frame.

## Keyboard shortcuts

In TOML, `alt` means **Option (⌥)**. The Option shortcuts below come from the starter configuration. Your configuration determines which shortcuts work in automatic mode. [Manual tiling](#manual-tiling) temporarily takes over matching Control + Option shortcuts.

| Shortcut | Action |
| --- | --- |
| ⌥ Z | Undo the last layout change |
| ⌥ ⇧ Z | Redo the last undone change |
| ⇧ ⌘ X | Capture and annotate a screenshot |
| ⌥ 1 or ⌥ 2 | Switch to the numbered workspace |
| ⌃ ⌥ 1 or ⌃ ⌥ 2 | Send the focused window there and stay on the current workspace |
| ⌥ S | Prepare a split perpendicular to the current group for the next window |
| ⌥ ⇧ S | Swap with the next window in depth-first order, wrapping at the end |
| ⌥ D | Switch to the `dev` workspace, creating it if needed |
| ⌃ ⌥ D | Send the focused window to `dev` |
| ⌥ ⇧ ; then Esc | Enter service mode, reload the config, and return to main mode |

When a resize binding exits service mode, the HUD shows the direction and amount, such as **Grow width by 50**. A smart resize omits the axis.

### Clipboard History

Press **Control Option V** to search recent copies. While you compose search text with an input method, Return, Escape and the arrow keys go to the input method. Clipboard shortcuts resume when composition ends. Use arrows to select, **Return** to paste, **Command C** to copy without pasting, and **Delete** with an empty search to remove a row. See [all shortcuts](SHORTCUTS.md). If you press Return on the default row just after copying something new, Orbit checks for the new copy immediately. Wait for the list to update, then press Return again. A row you explicitly select stays protected during recording. If the other entries are pinned and no room remains, Orbit skips the incoming item. Number shortcuts apply only while the list is visible. Use Return to paste the previewed item. Switching to another Orbit window dismisses Clipboard History. The panel opens near the text caret when available, otherwise near the pointer. An Orbit Command V binding leaves the panel open after copying. If a binding becomes active during app switching, Orbit keeps the copy and skips the automatic paste.

**Paste Together** lets you combine copies in selection order. Use **Shift-click** or **Shift ↑ / ↓** to select a range from the highlighted row in either direction. Reverse direction to shrink the range. Use **Shift Return**, **Command Return** or **Command-click** to toggle individual entries. Earlier picks keep their order when you add a range. Small numbered badges overlay the icons and thumbnails in paste order. A light tint marks selected rows, and a stronger tint shows keyboard focus. The footer counts all selected entries, including those hidden by search. Use Clear to start over or Paste to send the selection. Search for more entries without losing your picks. While a group is active, clicks and numbered row shortcuts toggle membership. Press **Return** once to paste the group or **⌘ C** to copy it. Escape leaves preview first, then clears the group, then closes the panel.

Multiple text entries become plain text separated by a new line, space, comma and space, blank line, no separator or a custom string. The combined text limit is 32 MiB. Select several images or several files to paste them as separate items in selection order. The separator controls appear only for text. For images, **Return** sends one paste command per image, 250 ms apart. Keep the same input focused until the last image appears. Switching apps, copying something else, locking the session or reopening history cancels the remaining pastes. The last image written stays on the clipboard. Apps that process pastes slowly may miss images. **⌘ C** copies all images together, so a later manual paste depends on the app’s multi-image support. Text and files use one paste command. Mixed groups and entries without a compatible representation leave the clipboard unchanged. A single selection keeps its original formats. Closing the panel resets the separator to New Line.

**Record Clipboard** is on by default. Turn it off in the menu bar to pause recording. Pausing keeps existing entries accessible. Quitting clears them. Orbit checks for changes every half second and skips items marked concealed, transient or auto-generated. Unmarked secrets can still appear. History holds up to 40 items, six images and 32 MiB of payload in memory, with up to 4 MiB per item. All items in a single copy share the 4 MiB entry budget. Orbit reserves a representation for each item, so a file and separate text can be pasted together in their original order. Optional formats may be omitted. Retained formats keep their original order. If a duplicate from another app would hide your selected search result, Orbit keeps the matching app label. If a write fails, Orbit can only restore a complete backup within that limit while it still owns the clipboard.

Orbit reuses a complete history entry for rollback when it matches the current clipboard. Otherwise it prepares the backup in the background. The panel stays responsive during the wait. Closing it cancels the pending write. If you change the selection, wait for the pending read to finish before trying again.

To check Paste Together manually, confirm icons and badges stay legible in Light and Dark Mode, including two-digit selections. Check the spacing above Paste and confirm the count stays visible alongside a custom separator. Then select text entries upward with Shift, then add another entry across searches, choose Custom, type a separator and press Return in TextEdit. Verify one combined insertion. Repeat with two file copies in a disposable Finder folder and three distinct screenshots in Codex. Check attachment order, then repeat and copy new text after the first image to check cancellation.

Run `make clipboard-test` in a desktop session for private pasteboard and panel checks. Run `make clipboard-bench` separately to measure handler return, main-queue delay, write completion and memory during rollover. It starts a disposable provider on a private pasteboard. For a physical input check, start composing Japanese or Chinese search text and confirm a candidate with Return. Verify the panel stays open and nothing is pasted. For a paste check, copy two distinct strings in TextEdit, open the panel immediately, verify the newest selection, then select the older string and confirm Return pastes it once into the intended document.

### Screenshot capture

On macOS 14 or later, press **⇧⌘X** or choose **Capture Screenshot** above **Shortcuts** in the Orbit menu. An existing binding for that combination takes precedence. Orbit requests Screen Recording access when you first try to capture a screenshot. If needed, allow Orbit under **System Settings → Privacy & Security → Screen & System Audio Recording** and reopen it.

Drag a region on any one display. The badge shows the output size in pixels. Drag a handle to resize the region, or drag inside it with no drawing tool active to reposition the crop. Starting a new selection outside the region clears its annotations.

If the badge shows **Copy failed**, the editor stays open so you can retry. If Orbit cannot measure a text edit, the draft stays open and the original label keeps its size. Retry with **Return** before copying. If a text label, marker number or measurement cannot be rendered, ordinary and scrolling captures stop before replacing the clipboard or saving an incomplete image.

- Drag the grip to move the frosted toolbar. It follows Light and Dark Mode. Hover over a button to see its name and available shortcut. Press the active tool’s shortcut again to turn it off.
- Choose **Shapes** for a rectangle (**R**), ellipse (**O**), triangle (**G**), diamond (**D**), line (**L**), speech bubble (**B**) or star (**S**). Other shortcuts are **P** for pencil, **A** for arrow, **H** for highlighter, **T** for text, **X** for privacy, **N** for numbers and **C** for color and stroke. These shortcuts pause while you type a label.
- Click **Eraser** or press **E**. Adjust **Size** and choose **Object** to remove a whole annotation or **Stroke** to erase parts of arrows, shapes, Pencil and Highlighter strokes, measurements, labels and markers. Privacy regions can only be erased as whole objects. Hover to highlight a target. A click affects the topmost eligible mark. Drag to erase across marks and press **⌘Z** to undo the entire drag. Locked marks are skipped. Erasing a privacy region reveals the original screenshot underneath.
- Click **Pencil** or press **P** to choose Freehand, Brush, Dashed, Dotted or Measure pixels. Orbit remembers the mode across captures until you quit. Drag a stroke to move it, drag a handle to resize it or **Option**-drag to rotate it. Reopen Pencil to restyle a selected stroke. For an editable ellipse or rectangle, hold **Command** when releasing a closed Freehand stroke.
- **Measure pixels** shows the distance between endpoints in the exported image, rounded to the nearest pixel. Drag either endpoint to adjust the measurement. Hold **Shift** to snap to 45° increments.
- Click **Arrow** or press **A** to choose a filled, open, double-headed, dashed, curved or elbow arrow. Drag to draw. Move an arrow by dragging its body, drag either endpoint to change direction or length, or use the middle handle to bend a curved arrow. Hold **Shift** to snap to 45° increments. Reopen **Arrow** with an arrow selected to change its style. Orbit remembers the last choice across captures until you quit.
- Click **Crop** to show thirds guides. Drag the edges or corners to resize, or drag inside to move. Choose **Free**, a preset ratio or **Original** for the starting proportions. **Reset** restores the starting bounds. **Return** applies the crop and **Esc** cancels. Switching tools applies the crop. Undo and redo restore the bounds while keeping annotations outside the crop.
- For a long page, select just the scrolling content and click **Scrolling capture** beside Crop. Scroll slowly inside the crop with a mouse or trackpad. The first live frame starts the capture. The first clear match sets the direction. If the arrow turns amber, scroll back slowly until the dimensions reappear. Keep scrolling that way and watch the width grow for sideways scrolling or the height for vertical scrolling. **✓** or **Return** copies the stitched PNG once the dimensions have grown. If no frames matched, the editor shows **No overlap** and leaves the clipboard unchanged. **×** or **Esc** returns to the original crop. During scrolling, Orbit temporarily reserves Return and Esc across apps. If another shortcut owns either key, use the controller buttons.
- Drag across the crop to draw the selected shape. Click its outline to select it for editing. Use the highlighter to emphasize details.
- Click the checkerboard to choose **Pixelate**, **Blur** or **Redact** from left to right. Drag a rectangle to preview the effect. Click a region to move or resize it, then reopen the checkerboard to change its effect. Pixelate and Blur remember separate strength settings.
- Use **Redact** for sensitive information. It replaces covered pixels with opaque black in the exported PNG, even where other marks overlap. Pixelate and Blur can leave details recognizable. In scrolling captures, annotations cover only the initial viewport.
- Click **Spotlight** to dim the rest of the crop around one or more rectangular or circular windows. Drag to draw, move or resize a window, and use **Dim** to adjust the shared backdrop opacity.
- Click **Magnifier** to place or drag a circular zoom lens. Adjust magnification (1×–8×) or lens **Size** from the toolbar, or drag its lower-right grip to resize. Privacy and redaction marks are applied before enlargement.
- Press **N** or click **Number** to choose a filled circle, outlined circle, rounded square or plain number. Pick **S**, **M** or **L** and click in the crop to place each successive marker. The color swatch controls color and opacity. Filled markers choose light or dark text automatically.
- The number field sets the next number (1–999999). The reset button starts a new sequence at 1. Double-click a marker to edit its number. Press **Return** to apply or **Esc** to cancel. Edits and deletions renumber following markers up to the next manually numbered marker or new sequence.
- Drag a marker to move it or drag its lower-right handle to resize it. To change a selected marker’s style or size, reopen **Number** from the toolbar. Orbit remembers these choices across captures until you quit.
- Choose **Text** (Aa) and click inside the crop to type inline. Press **Shift+Return** for a new line or drag the bottom-right handle to resize. The default font is [Excalifont](https://plus.excalidraw.com/excalifont). You can also choose Patrick Hand or Bradley Hand. Orbit bundles [Excalifont](resources/Excalifont-OFL.txt) and [Patrick Hand](resources/PatrickHand-OFL.txt) under the SIL Open Font License 1.1. The row above Aa sets the font, size, bold and italic. Open **…** for character spacing or to reset formatting. Press **Return** or click an empty spot inside the crop to finish. Click again to start another label. Double-click a label to edit it.
- Drag a label’s corner to resize it proportionally. Hold **Option** and drag the label or a corner to rotate it.
- Click the cursor beside the grip or press **V** for **Selection**. Click a mark to show its controls. Drag the mark to move it or drag a corner to resize it. Drag the circular arrow above a shape, label or stroke to rotate it freely. Click empty space to deselect.
- Use the floating toolbar to change style, duplicate, rotate 90° clockwise, reorder, lock or delete the mark. Locked marks remain selectable so you can unlock them. **Delete** also removes an unlocked selection.
- Open **Layers** to bring a mark to the front, move it forward or backward one layer, or send it to the back. Layer changes preserve marker numbering. Opaque redactions always render last.
- Click the color swatch to choose from eight colors, adjust opacity or pick one of three stroke widths for lines and shapes. The highlighter starts yellow at 35% opacity. Pixelation stays opaque.
- Style changes appear immediately on the selected mark. Orbit remembers each tool’s settings across captures until you quit. One undo reverses an entire opacity drag.
- Hold **Shift** while drawing or dragging a corner to give a closed shape equal width and height or to snap a line or arrow to 45° increments, including horizontal and vertical. Hold **Shift** while drawing with the pencil or highlighter to make a straight line at the same angles.
- Press **⌘Z** to undo an annotation edit and **⇧⌘Z** to redo it. Click the **Copy** icon (two overlapping pages) or press **⌘C** to copy the selection as a PNG and close the editor. **Esc** or **×** cancels. Orbit copies screenshots to the clipboard without saving a separate file.

Run `make capture-test` in a graphical session for the sanitized editor tests. They use synthetic 1× and 2× images and a private pasteboard. To check live capture, repeat the selection on each display, paste into Preview using **File → New from Clipboard**, and compare the image dimensions with the badge. Confirm the toolbar and selection handles are absent.

### Undo and redo

Orbit remembers the last ten layout changes across workspaces on the current desktop. Press **⌥ Z** once per change and **⌥ ⇧ Z** to redo. Undo returns you to the workspace where the action started. A new edit clears redo. Switching Orbit workspaces and moving focus leave history alone. Switching macOS desktops or moving a managed window between them clears undo and redo.

History covers resizes, swaps, moves between workspaces, splits, joins, flattening, balancing, layout modes, floating and fullscreen. Holding a resize key counts as one edit. A move followed by a switch to the same workspace in one binding also counts as one edit. Closed windows stay closed and newly opened windows stay managed.

The shortcuts are defaults in main mode. Existing bindings take precedence. To remap them, bind `undo` and `redo` under `[mode.main.binding]`. For example, `alt-u = "undo"` replaces the default undo shortcut. Orbit leaves **⌘ Z** alone unless you bind it yourself.

History lives in memory and resets when Orbit quits. It also resets if Orbit reuses a dynamic workspace slot at the 32-workspace limit or the layout exceeds the history buffer.

### Keyboard shortcuts reference

Click the workspace label in the menu bar and choose **Shortcuts**. The full-screen overlay groups your loaded bindings by task and mode. It follows the system appearance and switches from three columns to two or one on narrower screens. When focus and move share all four direction keys, a grid shows their mapping. The legend for ⌃ Control, ⌥ Option, ⇧ Shift and ⌘ Command stays visible as you scroll.

When three or more consecutive number keys share the same modifiers and each switches to or moves a window to its matching workspace, Orbit groups them into a range such as **⌥ 1–9**. Custom exceptions appear separately. A shortcut with several actions lists them in execution order. Hover over an action to see its configuration command.

The list updates when you reload your configuration, pause tiling or resume it. While paused, the **Manual tiling** section shows only available shortcuts. If none are available, the section stays hidden. It includes the built-in Undo and Redo shortcuts when registered. The Service mode heading shows when that mode is active. Press **Escape** or click the outlined **esc** button to dismiss the overlay. If Escape is bound in the current mode, its configured action also runs.

### Manual tiling

With automatic tiling enabled, drag a tiled window edge for a second, pause while holding the mouse button, then release. The window should return to its tile shortly after release. Also drag the title bar without resizing and release to check that the window returns to its tile. Repeat with tiling paused to confirm the manual size and position stay in place.

Click the workspace label in the menu bar and choose **Pause Tiling**. The icon dims. Automatic tiling pauses across all workspaces and native desktops. New windows open without rearranging their neighbours. Drag windows normally or hold **Control + Option (⌃⌥)** and press a key below. Only the focused managed window moves. Windows can overlap.

| Key with ⌃⌥ | Action |
| --- | --- |
| ← / → | Left / right half |
| ↑ / ↓ | Top / bottom half |
| U / I | Top-left / top-right quarter |
| J / K | Bottom-left / bottom-right quarter |
| Return | Maximize within the visible screen area |
| C | Center |
| Backspace (⌫) | Restore the position and size before this window’s last manual shortcut |
| + or = | Make larger |
| − | Make smaller |

Orbit uses the display containing the largest part of the window and leaves space for the menu bar and Dock. Each size step changes width and height by 10% of the visible display dimensions, keeping the window centered around its current position where possible. Apps can enforce their own size limits.

While paused, manual shortcuts temporarily override matching configured bindings. For example, ⌃⌥← and ⌃⌥→ place windows even if you normally use them to switch workspaces. Resuming restores the configured bindings. You can still switch workspaces, move windows between them, change modes and reload the configuration. Automatic layout commands and undo/redo are inactive while paused.

**Restore** works once per window. For example, drag a window into position, press ⌃⌥← to give it the left half, then press ⌃⌥⌫ to return it to the position and size you chose.

Switching away and back while paused restores each window’s manual position and size. If you resume and pause again elsewhere, windows on workspaces you haven’t revisited keep their saved frames.

Choose **Resume Tiling** to reapply the saved tile proportions and tile any new eligible windows. This clears each window’s manual restore history. Pausing from the menu lasts until restart. If you disabled automatic tiling during setup, Orbit starts paused until you choose **Resume Tiling**.

### Menu bar display settings

Click the workspace label in the menu bar to change these settings. Choose **Shortcuts** for keyboard hints. Changes take effect immediately and persist across restarts.

| Menu item | What it controls | Default |
| --- | --- | --- |
| Switching HUD | Show workspace destinations and Service Mode feedback | On |
| HUD Position | Top Left, Top Center or Top Right | Top Center |
| Pomodoro | Show the countdown beside the workspace | Off |

Open **HUD Position** to see a checkmark beside the current position. The submenu opens on either side of the main menu, with a small gap when space allows.

Turning off the HUD dims **HUD Position** and keeps your selection for next time. Workspace shortcuts and the menu bar badge continue to work with the HUD off.

### Default Browser

Choose **Default Browser** in the menu bar and select a browser. Confirm the change in macOS if prompted.

### Pomodoro

<img src="docs/assets/pomodoro.png" width="291" alt="Focus timer and break settings">

Choose **Pomodoro** in the workspace menu. Right-click or Control-click anywhere on the Orbit badge to open the timer and press Play. A single ordinary click anywhere on the badge opens the workspace menu. Click outside the toolbar or settings to dismiss both and leave the countdown running. Pause preserves the remaining time. Reset, switching modes or changing the current duration returns the selected mode to its full duration and pauses it.

Use the single chevron beside the current mode to choose Focus, Short break or Long break. The gear turns blue while settings are open. Blue switches are on and gray switches are off. Click **−** or **+** for one step. Hold either button to repeat, accelerating to five at a time. You can also click the blue number, type a value and press Return or click away. Changes save automatically. Invalid entries restore the previous value.

Focus defaults to 25 minutes, short breaks to 5 and long breaks to 15. Each duration accepts 1–90 minutes. Every fourth completed focus session selects a long break by default. Choose 1–10 sessions to change that interval. **Auto-start breaks** is off by default. After a break, press Play to start focusing again. **Sound** plays Glass at completion and starts enabled.

Hiding the countdown pauses it. Showing it again retains the remaining time until you quit. Orbit remembers visibility and settings across launches and starts with a fresh paused focus session.

Run `make overview-test` for timer, mode label fit and control checks. Check both countdowns in Light and Dark Mode. Running focus is blue, running breaks are green and paused timers are gray. Switch modes with settings open and check that the toolbar stays aligned, the badge has no duplicate background and the switches retain their colors with another app active. For a manual check, hold each stepper button through acceleration to its limit. Type a value and reopen settings to check persistence. Set focus and short break to one minute, enable automatic breaks, start focus and close the toolbar. Click the workspace number to check the menu, then right-click the workspace number to reopen the controls. Repeat both clicks over the countdown. Open settings, click another app and verify the panel closes, the click reaches that app and the countdown continues. Switch workspaces, listen for both completion sounds and confirm the next focus waits for Play.

### Workspace switching HUD

<img src="docs/assets/workspace-hud.png" width="88" alt="Workspace 2 indicator">

When a shortcut changes your workspace, a small panel at the selected position shows the menu bar icon at twice its usual size alongside the destination label. For example, **Option + 3** shows the icon and **3** with the starter bindings.

The panel ignores clicks and leaves keyboard focus alone. Rapid switches update the same panel, which disappears 700 ms after the last update.

The same panel shows **Service Mode** until you leave that mode. Escape with the starter bindings shows **Main Mode** for 700 ms. An action followed by a return to main shows the action instead. For example, `["flatten-workspace-tree", "mode main"]` shows **Layout Flattened**.

Run `make overview-test` in a graphical session to check HUD sizing and reuse, labels, shortcut handling, dismissal and monitor cleanup with simulated input.

### Try a nested layout

1. Start with two tiled windows side by side on workspace 1.
2. Focus the right window, press **⌥ S**, then open a third window. The two right windows should stack vertically while the left window keeps its full height.
3. Press **⌥ ⇧ S** to swap windows. Press **⌃ ⌥ D** to send the focused window to `dev`.
4. Press **⌥ D** to follow it. The menu bar should show `D`. Press **⌥ 1** to return.

### When a tile reaches its minimum size

If an app returns the same larger width or height after Orbit retries a resize, Orbit treats that dimension as the window’s minimum. Windows may briefly overlap while Orbit checks the result. If an app silently lowers its minimum, Orbit needs to observe a smaller frame before it can release the old limit.

Orbit reserves enough space for each nested group and divides the remaining space among its neighbors according to their existing proportions. For example, if one tile needs 400 points of a 1,000-point row with no gaps, neighbors weighted 1 to 2 receive 200 and 400 points.

Orbit reduces gaps when necessary. If the windows still cannot fit on the workspace’s display, it keeps their minimum sizes and spreads the overlap across the split. Move a window to another workspace or float it to free space. Accordion layouts overlap by design.

## Source layout

See [Architecture](ARCHITECTURE.md) for process lifetimes, state ownership and dependencies, and the [test map](tests/AGENTS.md) for suite coverage and desktop effects.

## Build and test

Run `make onboarding SIGN_IDENTITY=-` to preview first launch repeatedly. The preview detects your configuration, simulates moving to Applications and lets you choose **Simulate Access** even if Accessibility is already granted. **Start Orbit** closes the preview without saving settings, registering shortcuts or starting window management. Use **Show Me** if another running window manager owns the shortcuts.

Use Xcode command line tools on macOS. The default build signs `build/Orbit.app` with the existing Keychain identity `Logid-C Dev` and bundle ID `local.orbit.manager`. The build stops if signing fails. On another Mac, choose a consistent local code signing identity with `make -B SIGN_IDENTITY="Your Identity"`. Use the same identity for future rebuilds. The build verifies a staged signature before replacing the executable. Restart Orbit to run a new build.

```sh
make all SIGN_IDENTITY=-
make test SIGN_IDENTITY=-
build/Orbit.app/Contents/MacOS/Orbit --check-config
build/Orbit.app/Contents/MacOS/Orbit --check-menu
```

The config check prints parsed bindings without registering them. The menu check creates a temporary status item without managing windows. The sanitizer tests use simulated windows. To verify an existing numbered configuration maps Option and Option+Shift to all digits 1 through 9, run `build/model-test ~/.aerospace.toml` after `make test`.

### Regression checks and coverage

Run `make check` for lint, formatting, docs, guard self-tests, instrumented non-graphical tests and a five-second simulated resource check. Use `make coverage` for the instrumented tests alone. Open `build/coverage/html/index.html` for line, function and branch details. Xcode's LLVM tools merge the app and test executables, including production headers and excluding fixtures and vendor code. Separate output directories protect the normal app build.

With an unlocked desktop, `make verify` adds capture, overview, clipboard and onboarding workflows. These can change focus. Run `make coverage-full` to instrument that suite and open `build/coverage-full/html/index.html`. The native preview checks title placement and rendered text bounds through every step, finishes an import and reopens to test cancellation. It simulates installation and Accessibility. Physical shortcuts, system dialogs and wallpaper appearance still need manual checks.

Pull requests run both suites on macOS with ad hoc signing and publish HTML and resource reports. The non-graphical gate compares all three ratios with the checked-in baseline and, once available, the base commit measured on the same runner. Desktop coverage uses separate floors of 81% lines, 87% functions and 71% branches to allow for system-dependent paths. Review changes to the JSON files in `tests/fixtures/` against the reports. A passing aggregate can still hide a missed branch in one feature.

The fixed-seed resource check allows 35 µs of process CPU per active operation and 8 MiB of footprint growth after warmup. Existing soak limits also cover descriptors, threads and Mach ports. These initial budgets catch large regressions. Use longer soak runs for gradual growth.

## Lint and formatting

Use LLVM's `clang-tidy` and `clang-format` on your PATH (verified with LLVM 23.1.7).
With Homebrew, install `brew install llvm` and run `export PATH="$(brew --prefix llvm)/bin:$PATH"`.
These tools are optional for the app build.

- `make lint` checks production C files and included project headers using `.clang-tidy`.
- `make format-check` reports style differences without writing files.
- `make format` rewrites the onboarding Objective-C fixture, C files and headers under `src/` and `tests/` using `.clang-format`.
  To limit formatting to selected files, use `make format FORMAT_FILES="src/main.c src/hotkeys.h"`.

## Contributing

Found a bug or want to improve Orbit? Read the [contribution guide](CONTRIBUTING.md) for local setup, focused checks and what to include in a pull request. The [architecture guide](ARCHITECTURE.md) maps the app’s components.

## License

Orbit is available under the [MIT License](LICENSE). Bundled dependencies retain their own licenses.

- [tomlc99](vendor/LICENSE) — MIT
- [Excalifont](resources/Excalifont-OFL.txt) and [Patrick Hand](resources/PatrickHand-OFL.txt) — SIL Open Font License
