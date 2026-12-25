<p align="center">
  <img src="docs/assets/orbit.png" width="88" height="88" alt="Orbit logo">
</p>
<h1 align="center">Orbit</h1>
<p align="center"><strong>Your Mac, organized.</strong></p>
<p align="center">
  A lightweight, open-source macOS window manager with automatic tiling, keyboard-driven workspaces and built-in productivity tools. Written in C17.
</p>
<p align="center">
  <a href="https://github.com/HiteshGorana/Orbit/releases/latest/download/Orbit.zip"><img src="docs/assets/download.svg" alt="Download for macOS"></a>
</p>
<p align="center">
  <a href="https://github.com/HiteshGorana/Orbit/releases/tag/v0.1.22"><img src="docs/assets/release.svg" alt="Release v0.1.22"></a>
  <img src="docs/assets/macos.svg" alt="macOS 14 or later">
  <img src="docs/assets/universal.svg" alt="Apple silicon and Intel">
  <a href="LICENSE"><img src="docs/assets/license.svg" alt="MIT license"></a>
</p>
<p align="center">
  <a href="#documentation">Documentation</a> ·
  <a href="SHORTCUTS.md">Shortcuts</a> ·
  <a href="https://github.com/HiteshGorana/Orbit/releases">Releases</a>
</p>
<p align="center">
  <img src="docs/assets/orbit-tour.gif" width="100%" alt="Orbit tiles an editor beside notes and a terminal, switches workspaces, annotates a capture and opens clipboard, snippet and task panels">
</p>
<p align="center">
  Staged tour · 23 seconds · <a href="docs/assets/orbit.mp4">Watch the narrated overview (1 min)</a> · <a href="#quick-start">Quick start</a>
</p>

## Why Orbit?

Let Orbit tile windows automatically or snap them into place yourself. Give each workspace its own layout, from side-by-side coding windows to a scrolling row of references. Clipboard History, screenshots and notes are built into the same native menu bar app. Orbit calls AppKit directly from C17.

## Window management

Press **⌃⌥ Space** to choose a layout. Orbit remembers each workspace’s choice across restarts.

| Layout | How it works |
| --- | --- |
| <img src="docs/assets/layout-manual.svg" width="104" alt="Overlapping windows"> | **Manual** · Place windows freely on this workspace. |
| <img src="docs/assets/layout-tiling.svg" width="104" alt="Two equal tiles"> | **Tiling** · Automatically fit new windows into the available space. Drag tile edges to resize. |
| <img src="docs/assets/layout-master.svg" width="104" alt="Large left tile with two stacked windows"> | **Master & Stack** · Keep one window large. Press **⌥⇧R** to rotate through left, right, top, bottom and centered. |
| <img src="docs/assets/layout-smart.svg" width="104" alt="Focused window aligned to the right edge"> | **Smart** · Scroll just far enough to bring the focused window into view. |
| <img src="docs/assets/layout-center.svg" width="104" alt="Focused window centered between visible neighbors"> | **Center** · Scroll the strip to keep the focused window in the middle. |

Use **⌥ Space** to find an app across workspaces. Set [application rules](docs/configuration.md#window-rules) to send new windows to a workspace or float them. Navigate, resize and swap tiles [from the keyboard](#essential-keyboard-shortcuts).

[Layout changes](docs/window-management.md#window-layout) require one display and active tiling. Pausing tiling or connecting another display suspends Master and scrolling. The narrated video predates Master.

## Productivity tools

<table>
  <tr>
    <td width="50%" valign="top">
      <strong><a href="docs/clipboard.md">Clipboard History</a></strong><br>
      ⌃⌥V · Search past copies and paste several in order.<br><br>
      <img src="docs/assets/clipboard.png" width="100%" alt="Recent text copies with numbered shortcuts">
    </td>
    <td width="50%" valign="top">
      <strong><a href="docs/screenshots.md">Screenshot Capture & Annotation</a></strong><br>
      ⇧⌘X · Capture a region or scrolling page, then mark up or redact it.<br><br>
      <img src="docs/assets/screenshot-editor.png" width="100%" alt="Selection and annotation toolbar">
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <strong><a href="docs/text-expander.md">Text Expander</a></strong><br>
      ⌃⌥S · Turn a short trigger into a full signature.<br><br>
      <img src="docs/assets/gallery/snippet.png" width="100%" alt="Email signature with two triggers">
    </td>
    <td width="50%" valign="top">
      <strong><a href="docs/text-expander.md#prompt-manager">Prompt Manager</a></strong><br>
      ⌃⌥P · Insert reusable prompts with selected text or variables.<br><br>
      <img src="docs/assets/gallery/prompts.png" width="100%" alt="Saved prompts grouped by topic">
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <strong><a href="docs/tasks.md">Tasks</a></strong><br>
      ⌃⌥T · Search and finish tasks in <code>todo.txt</code>.<br><br>
      <img src="docs/assets/gallery/tasks.png" width="100%" alt="Tasks with projects, priorities and due dates">
    </td>
    <td width="50%" valign="top">
      <strong><a href="docs/configuration.md#scratchpad">Scratchpad</a></strong><br>
      ⌃⌥N · Jot down a note without leaving your workspace.<br><br>
      <img src="docs/assets/gallery/scratchpad.png" width="100%" alt="Floating note with an autosave indicator">
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <strong><a href="docs/configuration.md#voice-typing">Voice Typing</a></strong><br>
      Hold Fn · Dictate at the cursor or double-tap Fn for hands-free input.<br><br>
      <img src="docs/assets/gallery/voice.png" width="100%" alt="Live dictation waveform">
    </td>
    <td width="50%" valign="top">
      <strong><a href="docs/pomodoro.md">Pomodoro</a></strong><br>
      Orbit menu · Time focus sessions and breaks from the menu bar.<br><br>
      <img src="docs/assets/pomodoro.png" width="100%" alt="Focus and break durations">
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <strong><a href="docs/configuration.md#default-browser">Default Browser Switcher</a></strong><br>
      Settings → Default Browser · Choose which browser opens links.<br><br>
      <img src="docs/assets/gallery/browser.png" width="100%" alt="Default Browser menu with Safari selected">
    </td>
    <td width="50%" valign="top">
      <strong><a href="docs/configuration.md#window-rules">Application Rules</a></strong><br>
      ⌃⌥R · Give the focused app a workspace of its own.<br><br>
      <img src="docs/assets/gallery/rules.png" width="100%" alt="Rule editor assigning Terminal to workspace 3">
    </td>
  </tr>
</table>

Screenshots use sample data. Scratchpad, Voice Typing, Default Browser and Application Rules are stills from the staged video.

## Performance

On an M2 Pro running macOS 27.3, Orbit 0.1.22 and its recovery worker averaged **0.28% of one CPU core** over ten minutes at idle. Their combined median physical footprint was **35.3 MiB**.

[See the benchmark report](PERFORMANCE.md#orbit-0122-measurements) for CPU spikes, resize and search latency, and what the startup check covers.

## Quick start

[Download Orbit.zip](https://github.com/HiteshGorana/Orbit/releases/latest/download/Orbit.zip), unzip it and drag Orbit into **Applications**. Quit an older copy before replacing it.

Or install with Homebrew.

```bash
brew install --cask \
  hiteshgorana/tap/orbit
```

1. Open Orbit. Stable is **locally signed and not notarized by Apple**. If blocked, verify the source before using **System Settings → Privacy & Security → Open Anyway**. [Apple’s guide](https://support.apple.com/en-us/102445)
2. Quit other window managers. Choose recommended settings or import an [existing configuration](COMPATIBILITY.md). Grant **Accessibility** in Privacy & Security, review clipboard saving and choose **Start Orbit**.
3. Open two windows to see them tile. Send one to workspace 2 with **⌃⌥2**, follow it with **⌥2** and return with **⌥1**.

Click the workspace number in the menu bar to **Pause Tiling** or choose **Settings → Check for Updates…**.

## Essential keyboard shortcuts

Recommended settings · ⌥ Option · ⌃ Control · ⇧ Shift

| Shortcut | Action |
| --- | --- |
| ⌥ Space | Search and preview workspaces |
| ⌃⌥ Space | Choose a window layout |
| ⌥ 1–9 | Switch workspaces |
| ⌃⌥ 1–9 | Send the focused window and stay here |
| ⌥ Tab | Return to the previous workspace |
| ⌥ H / J / K / L | Focus left, down, up or right |
| ⌥ − / = | Shrink or grow the active tile |
| ⌥⇧ S | Swap with the next tile |
| ⌥⇧ M | Promote the focused tile in Master |
| ⌥ Z | Undo a tiling tree change |

[All shortcuts](SHORTCUTS.md) · [Manual snapping](docs/window-management.md#manual-tiling) · [Resolve shortcut conflicts](docs/configuration.md#troubleshooting)

## Privacy and security

**Accessibility** lets Orbit focus, move and resize windows. Optional tools use **Screen Recording** for screenshots, **Input Monitoring** to detect typed triggers, and **Microphone** and **Speech Recognition** for dictation. Apple’s speech fallback may use the network. Stable checks GitHub daily through Sparkle and asks before installing updates.

**[Clipboard History](docs/clipboard.md#save-history-across-restarts) records by default.** Orbit skips items marked concealed, transient or auto-generated. Unmarked secrets can still be saved. Local history defaults to seven days. AES-256-GCM protects content and labels with a Keychain key. Times, order, pin status and approximate sizes remain visible. Pause **Record Clipboard** or change **Settings → Clipboard Storage**.

Tasks, prompts and snippets use plain-text files. Avoid storing secrets in them. [Report security issues privately](SECURITY.md).

## FAQ

<details>
<summary>Which Macs can run Orbit?</summary>

The same download supports Apple silicon and Intel Macs running macOS 14 or later.

</details>

<details>
<summary>Can I use multiple monitors?</summary>

Yes. Press **⌥⇧ Tab** to move the active workspace to the next display. Switch to one display to change layouts or use Master, Smart or Center.

</details>

<details>
<summary>Which permissions do I need?</summary>

Grant Accessibility for window management. You can skip permissions for [optional tools](#privacy-and-security) you don’t use.

</details>

<details>
<summary>Can I keep clipboard history off disk?</summary>

Turn off **Settings → Clipboard Storage → Save Future Copies**. This clears existing history, including pins. New copies stay in memory until you quit. To stop collecting copies entirely, turn off **Record Clipboard**.

</details>

<details>
<summary>Can I run another window manager alongside Orbit?</summary>

Choose [Settings → Window Management → Off](docs/window-management.md#turn-window-management-on-or-off) before starting another manager. Choose **Window Snapping** for manual positioning, [Window Stash](docs/window-management.md#window-stash) and [saved layouts](docs/window-management.md#saved-layouts). Orbit’s other tools stay available.

</details>

<details>
<summary>How do I uninstall Orbit?</summary>

If enabled, turn off **Settings → Start at Login**. Quit Orbit and move it from Applications to the Trash. For a Homebrew installation, use `brew uninstall --cask orbit`. Settings and saved data can remain on disk.

</details>

## Documentation

- [Window management](docs/window-management.md) · [Configuration](docs/configuration.md) · [Compatibility](COMPATIBILITY.md) · [Troubleshooting](docs/configuration.md#troubleshooting)
- [Build from source](docs/development.md#build-and-test) · [Architecture](ARCHITECTURE.md) · [Benchmark reports](PERFORMANCE.md)

## Contributing

New to Orbit? Small fixes and documentation improvements are welcome. Read the [contribution guidelines](CONTRIBUTING.md) or open an issue to discuss an idea.

[Report a bug](https://github.com/HiteshGorana/Orbit/issues/new?template=bug_report.md) · [Request a feature](https://github.com/HiteshGorana/Orbit/issues/new?template=feature_request.md)

Orbit is free under the [MIT license](LICENSE). Bundled [tomlc99](vendor/LICENSE), [Excalifont](resources/Excalifont-OFL.txt) and [Patrick Hand](resources/PatrickHand-OFL.txt) retain their own licenses.

---

If Orbit helps you work, consider starring the repository or sharing feedback.
