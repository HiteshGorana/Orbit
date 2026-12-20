<p align="center">
  <img src="docs/assets/orbit.png" width="128" height="128" alt="">
</p>
<h1 align="center">Orbit</h1>
<p align="center"><strong>A keyboard-driven tiling window manager for macOS</strong></p>
<p align="center">
  <a href="https://github.com/HiteshGorana/Orbit/releases/latest/download/Orbit.zip"><strong>Download Orbit</strong></a> ·
  <a href="https://github.com/HiteshGorana/Orbit/releases/download/dev/OrbitDev.zip">Orbit Dev (experimental)</a>
</p>
<p align="center">
  <a href="docs/assets/orbit-demo.mp4">48-second demo</a> ·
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

- Tile windows automatically, arrange them manually or restore a saved layout.
- Switch workspaces and move windows with keyboard shortcuts.
- Search clipboard history and paste multiple items in the order you choose.
- Capture scrolling pages, annotate images and redact sensitive details on macOS 14+.
- Jot down a note in the floating [Scratchpad](docs/configuration.md#scratchpad).
- Run a Pomodoro timer from the menu bar.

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

### Try Orbit Dev

[Orbit Dev](https://github.com/HiteshGorana/Orbit/releases/tag/dev) follows verified builds of `main` and checks hourly. Install the orange **Orbit Dev.app** alongside Orbit using the same steps above. It has separate settings, notes and permissions. macOS may ask for Accessibility again after a Dev update. Only one app can manage windows at a time. Choose **Switch to Stable** in Dev to reopen Orbit from Applications.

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
