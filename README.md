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

## Window management

Keep your editor wide on one workspace and scroll through references on another. Press **⌃⌥ Space** to choose a layout. Orbit remembers each workspace’s choice across restarts.

| Layout | How it works |
| --- | --- |
| <img src="docs/assets/layout-manual.svg" width="104" alt="Overlapping windows"> | **Manual** · Place windows freely or snap them to halves and quarters. |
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
      <strong><a href="SHORTCUTS.md#workspaces">Voice Typing</a></strong><br>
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

Orbit calls AppKit directly from C17, with a Swift bridge for speech recognition. These are **development measurements**, not guarantees for the Stable download.

| Measurement | Result |
| --- | --- |
| Idle CPU | 0.007% of one core over three seconds, near the measurement floor |
| Peak resident memory | 36.89 MiB |
| Window navigation | 181.96 ms median to complete a Center step, including the 180 ms animation |

[Live baseline](PERFORMANCE.md#live-baseline-and-rejected-timing-experiment) · Apple M2 Pro, macOS 27.3 (26C62), one display, optimized C17 latency harness (`-O2`), three AppKit windows and 60 steps before optimization. The [final live run](QA_REPORT.md) was incomplete.

[Text Expander trigger lookup](PERFORMANCE.md#matching-cost) took **83 ns median** across 90,000 calls with 1,000 triggers in an optimized Apple silicon fixture on Darwin 27.3.0. The reports don’t establish app startup or interactive search latency.

## Quick start

1. [Download Orbit.zip](https://github.com/HiteshGorana/Orbit/releases/latest/download/Orbit.zip), unzip it and drag Orbit into **Applications**. Quit an older copy before replacing it. Homebrew users can run `brew install --cask hiteshgorana/tap/orbit`.
2. Open Orbit. Stable is **locally signed and not notarized by Apple**. If blocked, verify the source before using **System Settings → Privacy & Security → Open Anyway**. [Apple’s guide](https://support.apple.com/en-us/102445)
3. Quit other window managers. Choose recommended settings or import an [existing configuration](COMPATIBILITY.md). Grant **Accessibility** in Privacy & Security, review clipboard saving and choose **Start Orbit**.
4. Open two windows to see them tile. Send one to workspace 2 with **⌃⌥2**, follow it with **⌥2** and return with **⌥1**.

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

## Documentation

- [Window management](docs/window-management.md) · [Configuration](docs/configuration.md) · [Compatibility](COMPATIBILITY.md) · [Troubleshooting](docs/configuration.md#troubleshooting)
- [Build from source](docs/development.md#build-and-test) · [Architecture](ARCHITECTURE.md) · [Benchmark reports](PERFORMANCE.md)
- [Report a bug](https://github.com/HiteshGorana/Orbit/issues/new?template=bug_report.md) · [Request a feature](https://github.com/HiteshGorana/Orbit/issues/new?template=feature_request.md) · [Contribution guidelines](CONTRIBUTING.md)

Orbit is free under the [MIT license](LICENSE). Bundled [tomlc99](vendor/LICENSE), [Excalifont](resources/Excalifont-OFL.txt) and [Patrick Hand](resources/PatrickHand-OFL.txt) retain their own licenses.

---

If Orbit helps you work, consider starring the repository or sharing feedback.
