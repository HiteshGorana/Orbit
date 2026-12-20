# Configuration and menu bar

[← Orbit](../README.md) · [All guides](../README.md#documentation) · [Shortcuts](../SHORTCUTS.md)

[Orbit Dev](development.md#development-channel) reads only `~/.orbit-dev.toml` and uses an orange badge. Its notes live in `~/Library/Application Support/Orbit Dev/scratchpad.txt`.

Stable Orbit checks `~/.aerospace.toml` first and falls back to `~/.config/aerospace/aerospace.toml`. With neither file present, Orbit uses the following defaults. To customize them, save a copy as `~/.aerospace.toml` and restart.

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

## Menu bar and login

On macOS 13 or later, click the workspace label and choose **Start at Login** to launch Orbit automatically when you sign in. If macOS asks for approval, enable Orbit in Login Items. Choose the checked menu item again to turn it off. Keep the app in the location where you enabled it.

The build includes `resources/Orbit.icns` as the Finder icon for `Orbit.app`. The menu bar badge pairs a blue and silver tiling icon with the active workspace label in Light and Dark Mode. Orbit displays `dev` (in any capitalization) as `D` in the badge and switching HUD. The configuration keeps the full workspace name.

The badge shows the final workspace by the time each shortcut finishes, even if the shortcut switches workspaces several times. When switching between single digits, Orbit keeps the label width steady unless a wider digit needs more room. Names and multi-digit numbers use automatic sizing.

## Menu bar display settings

Click the workspace label in the menu bar to change these settings. Choose **Shortcuts** for keyboard hints. Changes take effect immediately and persist across restarts.

| Menu item | What it controls | Default |
| --- | --- | --- |
| Switching HUD | Show workspace destinations and Service Mode feedback | On |
| HUD Position | Top Left, Top Center or Top Right | Top Center |
| Pomodoro | Show the countdown beside the workspace | Off |

Open **HUD Position** to see a checkmark beside the current position. The submenu opens on either side of the main menu, with a small gap when space allows.

Turning off the HUD dims **HUD Position** and keeps your selection for next time. Workspace shortcuts and the menu bar badge continue to work with the HUD off.

## Scratchpad

Press **⌃ ⌥ N** or choose **Scratchpad** in the menu bar to open a floating plain-text note. A custom binding for this shortcut takes precedence. Drag the top edge to move the panel. Click the note icon or press the shortcut to refocus the note. When the note has focus, the same shortcut or **Esc** hides it.

The footer shows word and character counts. Use **•••** for **Copy All**, **Clear Note** or **Hide Scratchpad**. Standard editing shortcuts work, including **⌘ Z** and **⇧ ⌘ Z** for undo and redo.

Orbit saves the note locally in `~/Library/Application Support/Orbit/scratchpad.txt` after half a second of inactivity and when the panel closes. The file is plain text and separate from AeroC’s note. If the footer reports that the note exceeds 256 KiB, shorten it before quitting. The last saved version stays on disk.

## Default Browser

Choose **Default Browser** in the menu bar and select a browser. Confirm the change in macOS if prompted.
