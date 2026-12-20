# Orbit Keyboard Shortcuts

Default and built-in keyboard shortcuts for Orbit. Window management bindings are configured in `~/.aerospace.toml` (or `~/.config/aerospace/aerospace.toml`).

## First launch

The recommended settings provide **⌥1**, **⌥2** and **⌥D** for workspaces 1, 2 and dev. Add **⌃** to move the focused window there. **⌥S** splits in the opposite direction and **⌥⇧S** swaps with the next window. **⌥⇧;** enters service mode, where Escape reloads settings and returns to main mode. The longer list below includes examples that require a custom configuration.

## Workspaces

| Action | Shortcut |
| --- | --- |
| Capture Screenshot | `⇧ ⌘ X` |
| Screenshot History | `⇧ ⌘ H` |
| Clipboard History | `⌃ ⌥ V` |
| Switch to `dev` | `⌥ D` |
| Switch workspace `1`–`9` | `⌥ 1`–`9` |
| Previous workspace | `⌃ ⌥ ←` |
| Next workspace | `⌃ ⌥ →` |
| Last workspace (back and forth) | `⌥ Tab` |
| Move workspace to next display | `⌥ ⇧ Tab` |

## Move Windows

| Action | Shortcut |
| --- | --- |
| Move to `dev` | `⌃ ⌥ D` |
| Move to workspace `1`–`9` | `⌃ ⌥ 1`–`9` |

## Direction Keys (`H` Left, `J` Down, `K` Up, `L` Right)

| Action | Shortcut |
| --- | --- |
| Focus window | `⌥ + H / J / K / L` |
| Move window | `⌥ ⇧ + H / J / K / L` |

## Layout

| Action | Shortcut |
| --- | --- |
| Opposite split | `⌥ S` |
| Swap with next | `⌥ ⇧ S` |
| Cycle tiles | `⌥ /` |
| Cycle accordion | `⌥ ,` |
| Shrink by 50 | `⌥ -` |
| Grow by 50 | `⌥ =` |
| Toggle full screen | `⌥ F` |
| Float or tile | `⌥ ⇧ F` |
| Balance window sizes | `⌥ B` |

## History

| Action | Shortcut |
| --- | --- |
| Undo layout | `⌥ Z` |
| Redo layout | `⌥ ⇧ Z` |

## Service Mode (`⌥ ⇧ ;`)

Press `⌥ ⇧ ;` to enter service mode, then press one action (each returns to main mode):

| Action | Shortcut |
| --- | --- |
| Reload configuration | `Esc` |
| Flatten layout | `R` |
| Float or tile | `F` |
| Close other windows | `Delete` |
| Join left / down / up / right | `⌥ ⇧ H / J / K / L` |

## Manual Tiling (when Paused)

Available while **Pause Tiling** is active in the menu bar (non-conflicting bindings only):

| Action | Shortcut |
| --- | --- |
| Left / Right / Top / Bottom half | `⌃ ⌥ ← / → / ↑ / ↓` |
| Maximize | `⌃ ⌥ Return` |
| Restore previous frame | `⌃ ⌥ Delete` |

## Screenshot Editor (`⇧ ⌘ X`)

| Action | Shortcut |
| --- | --- |
| Copy to clipboard | `Return` or `⌘ C` |
| Cancel / close | `Esc` |
| Undo / Redo | `⌘ Z` / `⇧ ⌘ Z` |
| Delete selected annotation | `Delete` / `Backspace` |
| Crop | `C` |
| Arrow / Line / Rectangle / Circle / Highlight / Number / Freehand | Tool shortcuts in toolbar |
| Text | `T` |
| Pixelate / Redact / Spotlight / Magnifier | Tool shortcuts in toolbar |
| Scroll Capture | `S` (then `Return` to finish, `Esc` to cancel) |

## Screenshot History (`⇧ ⌘ H`)

| Action | Shortcut |
| --- | --- |
| Quick preview | Hold `Space` |
| Copy selected | `Return` or `⌘ C` |
| Select all | `⌘ A` |
| Delete selected | `Delete` / `Backspace` |
| Close | `Esc` |

## Clipboard History (`⌃ ⌥ V`)

While the search field has marked text, the input method handles keys until composition ends.

On by default; toggle **Record Clipboard** in the menu bar to pause/resume (in memory, up to 40 items / 6 images / 32 MiB; skips concealed, transient, and auto-generated clipboard items).

| Action | Shortcut |
| --- | --- |
| Search / filter | Type immediately |
| Move selection | `↑` / `↓` or `⌃ P` / `⌃ N` |
| Paste a single row | `Return` or click |
| Toggle an individual entry | `⇧ Return`, `⌘ Return` or `⌘ Click` |
| Select a range from the highlighted row | `⇧ Click` or `⇧ ↑` / `⇧ ↓` |
| Toggle a row while grouping | Click or use a numbered row shortcut |
| Paste the group in selection order (images paste individually) | `Return` |
| Choose a numbered row (list only) | `1`–`8` (when search empty) or `⌘ 1`–`8` |
| Copy the row or group without pasting | `⌘ C` |
| Toggle pin | `⌘ P` |
| Toggle full preview | `Tab` |
| Delete selected | `Delete` / `Backspace` (when search empty) or `⌘ Delete` |
| Leave preview, clear group, then close | `Esc` |
