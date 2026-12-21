<p align="center">
  <img src="docs/assets/orbit.png" width="128" height="128" alt="">
</p>
<h1 align="center">Orbit</h1>
<p align="center"><strong>A keyboard-driven tiling window manager for macOS</strong></p>
<p align="center">
  <a href="https://github.com/HiteshGorana/Orbit/releases/latest/download/Orbit.zip"><strong>Download Orbit</strong></a>
</p>
<p align="center">
  <a href="docs/assets/orbit-demo.mp4">48-second demo</a> ·
  <a href="#1-window-management">Window management video</a> ·
  <a href="#2-workspace-management-and-workspace-switcher">Workspaces video</a> ·
  <a href="#screenshots">Screenshots</a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="SHORTCUTS.md">Shortcuts</a> ·
  <a href="docs/configuration.md">Configuration</a> ·
  <a href="CONTRIBUTING.md">Contribute</a> ·
  <a href="SECURITY.md">Security</a> ·
  <a href="LICENSE">MIT license</a>
</p>

Orbit lives in the menu bar. It tiles windows as you open them, keeps the active workspace in view and lets you move between layouts without reaching for the mouse. It’s an experimental native Mac app written in C17.

<p align="center">
  <img src="docs/assets/welcome.png" width="584" alt="Orbit welcome screen with a sample tiled layout of Safari, Notes and Terminal">
</p>

## Features

- [Drag tiles](docs/window-management.md#drag-tiles) to resize, swap or split them. Use **⌥ + backtick** to return to the last focused window.
- Open [Application Rules](docs/configuration.md#window-rules) from the menu bar or press **⌃ ⌥ R** to create a rule for the focused window.
- Switch workspaces and move windows with keyboard shortcuts.
- Search clipboard history and paste multiple items in the order you choose.
- Capture scrolling pages, annotate images and redact sensitive details on macOS 14+.
- Jot down a note in the floating [Scratchpad](docs/configuration.md#scratchpad).
- Run a Pomodoro timer from the menu bar.

### 1. Window management

[![Watch the window management guide showing a reference page beside stacked Notes and Terminal windows](docs/assets/window-management.png)](docs/assets/window-management.mp4)

[Watch the walkthrough](docs/assets/window-management.mp4) · 3 min 57 sec · Animated examples with English narration and captions

Keep a reference page on the left, stack Notes and Terminal on the right, then pause tiling to place windows by hand.

<details>
<summary><strong>Window management shortcuts and video timestamps</strong></summary>

These are the starter bindings. Your configuration can override them. **⌥** is Option, **⇧** is Shift, and **⌃** is Control.

#### Automatic tiling

| Time | Action | Shortcut or control |
| --- | --- | --- |
| 0:00 | Tile eligible windows automatically | Open another window with tiling active |
| 0:08 | Focus left, down, up or right | ⌥ H / J / K / L |
| 0:21 | Move left, down, up or right | ⌥ ⇧ H / J / K / L |
| 0:27 | Swap with the next window | ⌥ ⇧ S |
| 0:34 | Cycle horizontal and vertical tiles | ⌥ / |
| 0:43 | Cycle horizontal and vertical accordion layouts | ⌥ , |
| 1:02 | Grow or shrink by 50 points | ⌥ = or ⌥ − |
| 1:12 | Respect each app’s minimum window size | Automatic. Orbit reduces gaps and allows overlap if needed. |
| 1:21 | Balance window sizes | ⌥ B |
| 1:25 | Create a nested layout | ⌥ S, then open a window to split in the opposite direction |
| 1:39 | Flatten the layout | ⌥ ⇧ ; then R |
| 1:46 | Join with the window to the left, down, up or right | ⌥ ⇧ ; then ⌥ ⇧ H / J / K / L |
| 1:54 | Toggle floating and tiled placement | ⌥ ⇧ F or ⌥ ⇧ ; then F |
| 2:05 | Toggle fullscreen | ⌥ F |
| 2:11 | Undo or redo a layout change | ⌥ Z or ⌥ ⇧ Z |
| 2:29 | Adjust window gaps | Edit `gaps.inner.horizontal`, `gaps.inner.vertical` or the four `gaps.outer` edges in [config.toml](docs/configuration.md) |
| 2:39 | Reload the configuration | ⌥ ⇧ ; then Esc |
| 3:46 | Close all other windows in this workspace | ⌥ ⇧ ; then Delete (⌫). **Undo cannot reopen them.** |

**⌥ ⇧ ;** enters Service Mode. Release those keys before pressing the next shortcut. Orbit returns to the main mode after the action.

#### Manual tiling

At **2:44**, choose **Pause Tiling** in the Orbit menu. Drag windows freely or use the shortcuts below. While paused, these take precedence over matching bindings and layout undo and redo are unavailable.

| Time | Action | Shortcut or control |
| --- | --- | --- |
| 2:52 | Snap to the left or right half | ⌃ ⌥ ← / → |
| 3:01 | Snap to the top or bottom half | ⌃ ⌥ ↑ / ↓ |
| 3:07 | Snap to the top-left or top-right quarter | ⌃ ⌥ U / I |
| 3:07 | Snap to the bottom-left or bottom-right quarter | ⌃ ⌥ J / K |
| 3:14 | Center the window | ⌃ ⌥ C |
| 3:17 | Grow or shrink the window | ⌃ ⌥ = (or +) or ⌃ ⌥ − |
| 3:25 | Maximize within the visible screen | ⌃ ⌥ Return |
| 3:32 | Restore the previous size and position once | ⌃ ⌥ Delete (⌫) |
| 3:39 | Reapply the saved layout | Orbit menu → **Resume Tiling** |

[Window management guide](docs/window-management.md) · [All shortcuts](SHORTCUTS.md)

</details>

### 2. Workspace management and Workspace Switcher

[![Watch the workspace guide showing Safari, Notes and Terminal in the switcher](docs/assets/workspaces.png)](docs/assets/workspaces.mp4)

[Watch the walkthrough](docs/assets/workspaces.mp4) · 2 min 53 sec · Animated examples with English narration and captions

Send Notes to workspace 2 while you keep reading in Safari. Then find Notes in the switcher and bring Safari along.

<details>
<summary><strong>Workspace shortcuts and video timestamps</strong></summary>

These examples use the starter settings. **⌥** is Option, **⌃** is Control, **⇧** is Shift and **⌘** is Command.

| Time | Action | Shortcut or control |
| --- | --- | --- |
| 0:07 | Send the focused window and stay here | ⌃ ⌥ 1–9 |
| 0:15 | Open a numbered workspace | ⌥ 1–9 |
| 0:22 | Check the destination | Brief indicator and menu bar label |
| 0:30 | Toggle between the last two workspaces | ⌥ Tab |
| 0:36 | Go to the previous or next workspace | ⌃ ⌥ ← / → while tiling is active |
| 0:46 | Send the focused window to `dev` | ⌥ ⇧ D |
| 0:55 | Open `dev` | ⌥ D |
| 1:02 | Open Workspace Switcher | ⌥ Space or the Orbit menu |
| 1:11 | Preview workspaces live | ↑ / ↓ |
| 1:19 | Browse backward or forward | ⌃ P / ⌃ N or ⇧ Tab / Tab |
| 1:26 | Browse with an empty search | ← / → |
| 1:31 | Stay on the previewed workspace | Return or click a row |
| 1:36 | Filter by app | Type an app name |
| 1:42 | Clear the filter | Esc |
| 1:48 | Close and return to the starting workspace | Esc with an empty search |
| 1:54 | Jump by number | 1–9 with an empty search or ⌘ 1–9 anytime in the switcher |
| 2:02 | Filter by workspace | Type a workspace name |
| 2:17 | Move the starting window and follow it | ⇧ Return or ⇧ click a row |
| 2:26 | Move the active workspace to the next display | ⌥ ⇧ Tab with multiple displays |
| 2:34 | See separate layouts on each macOS desktop | Switch desktops in Mission Control |
| 2:44 | Restore matching windows | Leave apps open, quit Orbit normally and reopen it |

[Switcher guide](docs/configuration.md#workspace-switcher) · [Restore a layout](docs/window-management.md#resume-a-workspace-layout) · [All shortcuts](SHORTCUTS.md)

</details>

## Screenshots

The interactive tutorial lets you practice switching workspaces and moving windows before Orbit arranges your desktop.

| Switch workspaces | Move a window |
| :---: | :---: |
| ![Option 2 selects workspace 2](docs/assets/switch-workspace.png) | ![Control Option 1 moves Terminal to workspace 1](docs/assets/move-window.png) |
| **[Clipboard History](docs/clipboard.md)** | **[Screenshot editor](docs/screenshots.md)** |
| ![Clipboard search with five sample entries](docs/assets/clipboard.png) | ![Crop selection and annotation toolbar over the welcome screen](docs/assets/screenshot-editor.png) |

## Quick start

### Download for macOS 14 or later

1. [Download Orbit.zip](https://github.com/HiteshGorana/Orbit/releases/latest/download/Orbit.zip) for Apple silicon or Intel. Double-click the ZIP and drag Orbit into **Applications**. Quit any older copy before replacing it.
2. Open Orbit from Applications. This build is locally signed and **not notarized by Apple**. If macOS cannot verify the developer, only continue if you trust the download. After trying to open it, use **System Settings → Privacy & Security → Open Anyway**. [Apple’s guide](https://support.apple.com/en-us/102445)
3. Follow [First launch](#first-launch). You may need to grant Accessibility again when replacing another build.

Stable releases check GitHub daily via Sparkle and ask before installing. Click the workspace number → **Check for Updates…** to check manually. Source builds require manual updates.

### Build from source

On a Mac with Xcode Command Line Tools installed, run the following in Terminal.
The `-` signing identity creates an ad hoc build without a personal signing certificate.

```sh
git clone https://github.com/HiteshGorana/Orbit.git
cd Orbit
make all SIGN_IDENTITY=-
open build/Orbit.app
```

For local development, run `make watch SIGN_IDENTITY=-` to rebuild **Orbit Local** after edits with separate settings and notes. For repeat builds, see [signing and development](docs/development.md#build-and-test). To try the tutorial without managing real windows, replace the last command with `make onboarding SIGN_IDENTITY=-`.

### First launch

1. Quit other window managers before starting window management. If prompted, choose **Move to Applications** or **Use Here**. Orbit never replaces an existing installation.
2. Orbit starts with recommended settings. If it finds an [Orbit configuration](COMPATIBILITY.md), you can import it or keep the defaults. Your file stays unchanged.
3. If prompted, turn on Orbit in **System Settings → Privacy & Security → Accessibility**. Practice starts automatically once access is granted. Try the displayed keys, click **Show Me** or choose **Skip**.
4. Choose **Start Orbit**. With the recommended settings, press **⌃ ⌥ 2** to send the focused window to workspace 2, then **⌥ 2** to follow it. Press **⌥ 1** to return.

Press **Option + Space** to see your workspaces. Click the workspace number in the menu bar to **Pause Tiling**, replay **Welcome to Orbit…** or quit.

> **Privacy** — [Clipboard recording](docs/clipboard.md) starts enabled. Unmarked secrets can appear in history. Orbit saves encrypted copies for seven days by default. Change retention or disable saving under **Preferences → Clipboard Storage**. Turn off **Record Clipboard** in the menu bar to pause it. Orbit requests Screen Recording access when you first use [screenshot capture](docs/screenshots.md).

## Essential shortcuts

With the recommended settings, try these shortcuts. See the [shortcut guide](SHORTCUTS.md) for more actions.

| Shortcut | Action |
| --- | --- |
| ⌥ 1–9 | Switch workspaces |
| ⌃ ⌥ 1–9 | Send the focused window to that workspace |
| ⌥ Z / ⌥ ⇧ Z | Undo or redo a layout change |
| ⌃ ⌥ V | Open Clipboard History |
| ⌃ ⌥ N | Show or hide Scratchpad |
| ⇧ ⌘ X | Capture a screenshot on macOS 14+ |

## Documentation

- [Window management](docs/window-management.md) · [All shortcuts](SHORTCUTS.md)
- [Configuration and menu bar](docs/configuration.md) · [Supported configuration](COMPATIBILITY.md)
- [Clipboard History](docs/clipboard.md) · [Screenshot editor](docs/screenshots.md) · [Pomodoro](docs/pomodoro.md)
- [Development and testing](docs/development.md) · [Architecture](ARCHITECTURE.md)

## Contributing

Found a bug or want to improve Orbit? Read the [contribution guide](CONTRIBUTING.md) for local setup, focused checks and what to include in a pull request.

## License

Orbit is available under the [MIT License](LICENSE). Bundled dependencies retain their own licenses.

- [tomlc99](vendor/LICENSE) — MIT
- [Excalifont](resources/Excalifont-OFL.txt) and [Patrick Hand](resources/PatrickHand-OFL.txt) — SIL Open Font License
