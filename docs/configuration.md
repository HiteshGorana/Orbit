# Configuration and menu bar

[← Orbit](../README.md) · [All guides](../README.md#documentation) · [Shortcuts](../SHORTCUTS.md)

Orbit reads `~/.config/orbit/config.toml`. On the first regular launch after upgrading, Orbit copies your previous configuration if the destination is missing. The original stays untouched. Edit the Orbit copy going forward. [Orbit Local](development.md#development-channel) uses a separate file.

Without a file, Orbit uses these defaults. To customize them, create the directory, save this example as `~/.config/orbit/config.toml` and restart.

```toml
enable-normalization-flatten-containers = true
enable-normalization-opposite-orientation-for-nested-containers = true
focus-border-width = 0
drag-tiles = true
accordion-padding = 30
default-root-container-layout = "tiles"
default-root-container-orientation = "auto"
persistent-workspaces = ["1", "2", "3", "4", "5", "6", "7", "8", "9"]

gaps.inner.horizontal = 6
gaps.inner.vertical = 6
gaps.outer.left = 0
gaps.outer.bottom = 0
gaps.outer.top = 0
gaps.outer.right = 0

[mode.main.binding]
alt-s = "split opposite"
alt-shift-s = "swap --wrap-around dfs-next"
alt-d = "workspace dev"
alt-shift-d = "move-node-to-workspace dev"
alt-slash = "layout tiles horizontal vertical"
alt-comma = "layout accordion horizontal vertical"
alt-h = "focus left"
alt-j = "focus down"
alt-k = "focus up"
alt-l = "focus right"
alt-shift-h = "move left"
alt-shift-j = "move down"
alt-shift-k = "move up"
alt-shift-l = "move right"
alt-shift-r = "master rotate"
alt-shift-m = "master promote"
alt-minus = "resize smart -50"
alt-equal = "resize smart +50"
alt-1 = "workspace 1"
alt-2 = "workspace 2"
alt-3 = "workspace 3"
alt-4 = "workspace 4"
alt-5 = "workspace 5"
alt-6 = "workspace 6"
alt-7 = "workspace 7"
alt-8 = "workspace 8"
alt-9 = "workspace 9"
ctrl-alt-1 = "move-node-to-workspace 1"
ctrl-alt-2 = "move-node-to-workspace 2"
ctrl-alt-3 = "move-node-to-workspace 3"
ctrl-alt-4 = "move-node-to-workspace 4"
ctrl-alt-5 = "move-node-to-workspace 5"
ctrl-alt-6 = "move-node-to-workspace 6"
ctrl-alt-7 = "move-node-to-workspace 7"
ctrl-alt-8 = "move-node-to-workspace 8"
ctrl-alt-9 = "move-node-to-workspace 9"
ctrl-alt-left = "workspace --wrap-around prev"
ctrl-alt-right = "workspace --wrap-around next"
alt-f = "fullscreen"
alt-shift-f = "layout floating tiling"
alt-b = "balance-sizes"
alt-tab = "workspace-back-and-forth"
alt-shift-tab = "move-workspace-to-monitor --wrap-around next"
alt-shift-semicolon = "mode service"

[mode.service.binding]
esc = ["reload-config", "mode main"]
r = ["flatten-workspace-tree", "mode main"]
f = ["layout floating tiling", "mode main"]
backspace = ["close-all-windows-but-current", "mode main"]
alt-shift-h = ["join-with left", "mode main"]
alt-shift-j = ["join-with down", "mode main"]
alt-shift-k = ["join-with up", "mode main"]
alt-shift-l = ["join-with right", "mode main"]
```

If another app already uses a shortcut in main mode, Orbit keeps the other shortcuts active. Open the workspace menu and look under **Settings → Unavailable Shortcuts**. It lists the keys and actions that failed to register. Change the conflicting shortcut in the other app or System Settings, then choose **Retry Shortcuts**. The warning disappears the next time you open the menu if all keys are available. Close Clipboard History, Workspace Switcher or screenshot capture before retrying. If a temporary mode cannot register its bindings, Orbit returns to main mode.

If you import a configuration, include at least one shortcut in `[mode.main.binding]`. To inspect the parsed bindings without registering shortcuts, run this from the repository root after building.

```sh
build/Orbit.app/Contents/MacOS/Orbit --check-config
```

## Window rules

Choose **Application Rules → Manage Rules…** from the Orbit menu. To start with the focused window’s app, workspace and layout, press **⌃ ⌥ R** or choose **Application Rules → Create Rule for …**. A custom shortcut takes precedence. Orbit suggests the current title only when you turn on the title filter.

Application Rules opens in one floating panel. If there are no rules, it shows running apps. Otherwise, select **+ Add Rule** to open the app picker.

1. Click an app or use ↑ and ↓ followed by Return. Type to search installed apps or choose **Browse…** below the results to navigate folders. **Rule exists** marks apps with saved rules, including disabled ones. You can still add a rule for a different window title. Click the app name in the editor to change it.
2. New rules start with the active workspace selected. Select **1–9** for a numbered workspace. Select the same number again to clear it. Use **+** to choose an existing workspace or type a new name. A blank destination keeps the window on the current workspace.
3. Choose **Tiling** or **Floating**. Use **Default** if you only want to set the workspace.
4. Expand **Window title** to match text in the initial title. Collapse it to match any title. The footer explains any missing or invalid fields. Once **Save Rule** is enabled, click it or press Return. Look for **Rule saved**, then open a new window to try it.

The first enabled match wins. Put specific title filters above general app rules. Drag rows or use the arrows to change priority. Clear the search if it hides any rows. Double-click to edit, use the switch to pause a rule, or select a row to duplicate or delete it. Confirm deletion in the panel. Changes apply to newly discovered windows.

Use **Esc** to go back. The close button dismisses the panel and discards unsaved edits. See [Application Rules shortcuts](../SHORTCUTS.md#application-rules).

The folder button (**Show in Finder**) reveals the settings file when it exists. Orbit preserves other settings and comment text, writes the rules together at the end of the file and validates the result before replacing it. If the rules changed on disk, reload the configuration and reopen the rule. Linked files and complex TOML rule syntax require a text editor.

If you chose starter settings instead of importing an existing file at setup, Orbit stores rules in **starter-rules.toml** beside that file. This keeps the ignored file intact. Otherwise the editor uses the active channel’s **config.toml**.

### Editing rules in TOML

Append these examples to the end of your configuration. Orbit Local reads `~/.config/orbit/local/config.toml`. Reload with **⌥ ⇧ ;** then **Esc** using the starter shortcuts. Open a new window to try a rule.

```toml
[[window-rule]]
app = "com.apple.Terminal"
workspace = "dev"

[[window-rule]]
app = "com.apple.Safari"
title = "Meeting"
layout = "floating"

[[window-rule]]
app = "com.apple.Safari"
workspace = "2"
layout = "tiling"
```

Set `enabled = false` inside a rule to disable it. Orbit applies the first enabled matching rule when it discovers an eligible window. Use the exact bundle identifier for `app`. For example, run `osascript -e 'id of app "Safari"'` in Terminal. An optional `title` matches a case-insensitive part of the initial window title. An app may set the title later. Changing tabs or reloading the configuration leaves managed windows alone.

Set `workspace`, `layout` or both. A named destination is created if space is available. If all 32 slots are in use, the window stays on its original workspace. On restart, a restored session takes priority for windows Orbit recognizes.

Set `focus-border-width` and `drag-tiles` at the top of the file, before any table. The border is off by default (`0`); set a value from `1` to `8` to show a rounded border in the macOS accent color. Set `drag-tiles = false` to disable tile swaps and splits by dragging. Screen-edge drops are controlled separately by **Settings → Window Snapping**. See [dragging tiles](window-management.md#drag-tiles).

## Menu bar and login

On macOS 13 or later, click the workspace label and choose **Settings → Start at Login** to launch Orbit automatically when you sign in. If macOS asks for approval, enable Orbit in Login Items. Choose the checked menu item again to turn it off. Keep the app in the location where you enabled it.

The build includes `resources/Orbit.icns` as the Finder icon for `Orbit.app`. The menu bar badge pairs a blue and silver tiling icon with the active workspace label in Light and Dark Mode. Orbit displays `dev` (in any capitalization) as `D` in the badge and switching HUD. The configuration keeps the full workspace name.

The badge shows the final workspace by the time each shortcut finishes, even if the shortcut switches workspaces several times. When switching between single digits, Orbit keeps the label width steady unless a wider digit needs more room. Names and multi-digit numbers use automatic sizing.

## Menu bar display settings

Click the workspace label in the menu bar to change these settings. The main menu shows shortcuts beside the tools. With text selected in an app that supports Accessibility, choose **Save Selection as Prompt…** below **Prompt Manager**. After expanding a snippet, **Undo Last Expansion** appears below **Text Expander** while the field, caret and expanded text still match. Open **Settings** for workspace HUD settings. Changes take effect immediately and persist across restarts.

| Menu item | What it controls | Default |
| --- | --- | --- |
| Show Workspace HUD | Show workspace destinations and Service Mode feedback | On |
| HUD Position | Top Left, Top Center or Top Right | Top Center |
| Pomodoro | Show the countdown beside the workspace | Off |

Open **Settings → HUD Position** to see a checkmark beside the current position. The submenu opens on either side of Settings, with a small gap when space allows.

Turning off the HUD dims **HUD Position** and keeps your selection for next time. Workspace shortcuts and the menu bar badge continue to work with the HUD off.

## Workspace Switcher

Press **⌥ Space** or choose **Workspace Switcher** in the menu bar to open a centered list of workspaces with open apps (plus the current workspace), showing their app icons and names, with empty workspaces collapsed into a compact chip strip at the bottom. A custom binding for this shortcut takes precedence.

- Type to filter by workspace name or app name. Scroll over the Empty row to reach additional badges.
- Press **⌘ S** to choose a [window layout](window-management.md#scroll-layout) for the highlighted result. Escape in the picker returns to the same search and selection.
- Press **↑** / **↓**, **⌃ P** / **⌃ N**, **Tab** / **⇧ Tab**, or **←** / **→** (when search is empty) to browse workspaces live without closing the switcher (opens on your current workspace). When Screen Recording access is enabled and Reduce Motion is off, Orbit slides a quick snapshot of the outgoing screen left or right during the transition; otherwise it switches immediately.
- Press **Return** or click a row to keep that workspace and close, or **⇧ Return** / **⇧ Click** to move your starting window there and follow it.
- Press **1**–**9** (when search is empty) or **⌘ 1**–**9** to jump directly to a workspace.
- Press **Esc** to clear the search, or return to your starting workspace and close.

## Voice Typing

Open **Voice Typing** in the menu bar. **Enabled (Fn)** toggles dictation independently of
the selected language. Hold Fn to dictate or double-tap for hands-free input. Press Return
to finish or Escape to cancel. Switching languages cancels an active recording.

- **English** is the default. Orbit prefers the current English locale when available.
- **Hindi** writes Hindi in Devanagari, for example “कल मिलते हैं”.
- **Hinglish** uses Apple’s Hindi transliteration for Latin-script text, for example
  “kal milte hain”. English words in mixed speech may be transcribed inconsistently.
  Orbit asks before enabling this mode because Apple may process audio online.

On supported Macs running macOS 26 or later, selecting English or Hindi offers to download
a missing Apple speech model. The previous language remains selected until installation
succeeds. On other Macs, English and Hindi require on-device recognition support.
If a model is removed, select the language again to set it up. Each Orbit channel
remembers its own selection.

## Scratchpad

Press **⌃ ⌥ N** or choose **Scratchpad** in the menu bar to open a floating plain-text note. A custom binding for this shortcut takes precedence. Drag the top edge to move the panel. Click the note icon or press the shortcut to refocus the note. When the note has focus, the same shortcut or **Esc** hides it.

The panel is resizable (default 640 × 400 pt) and supports light and dark appearances. Content, window size, position, cursor position and scroll position persist across sessions. Changes save automatically with a subtle fading **Saved** indicator in the bottom-right corner and flush on dismissal.

Use **Expand** in the header to toggle between the saved size and a larger view without losing focus or editing state. Use **•••** for **Copy All**, **Keep on Top** or **Clear Scratchpad** (with confirmation). Standard editing shortcuts work, including **⌘ Z** and **⇧ ⌘ Z** for undo and redo.

Orbit saves the note locally in `~/Library/Application Support/Orbit/scratchpad.txt` after half a second of inactivity and when the panel closes. If an autosave fails within the size limit, Orbit retries once after one second. If the error persists, copy the note before quitting. The file is plain text. If the footer reports that the note exceeds 256 KiB, shorten it before quitting. The last saved version stays on disk.

## Default Browser

Choose **Settings → Default Browser** in the menu bar and select a browser. Confirm the change in macOS if prompted.

## Troubleshooting

- **Setup stalls.** Quit other window managers. In System Settings → Privacy & Security → Accessibility, confirm that the copy of Orbit in Applications has access. After replacing a build you may need to grant access again.
- **A shortcut does nothing.** Check **Unavailable Shortcuts** in the menu bar, resolve the conflict and retry. Imported bindings can override defaults. With VoiceOver enabled, use **Window Layout…** from the menu.
- **Windows stopped tiling.** Check **Settings → Window Management → Automatic Tiling**, **Resume Tiling** in the menu and the workspace’s [layout](window-management.md#window-layout). Master and scrolling require one display.
- **Capture won’t start.** Check [Screen Recording access](screenshots.md) and reopen Orbit.
