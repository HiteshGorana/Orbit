# Orbit Keyboard Shortcuts

Default and built-in keyboard shortcuts for Orbit. Window management bindings are configured in `~/.config/orbit/config.toml`.

Leaving **Settings → Window Management → Automatic Tiling** releases workspace, layout, rule and service mode shortcuts. Utility shortcuts, including custom main-mode bindings for `tasks` and `prompt-manager`, remain available.

## First launch

The recommended settings configure persistent workspaces `1`–`9` with 6 px inner gaps, plus the `dev` workspace and the bindings listed under Workspaces, Move Windows, Direction Keys, Layout and Service Mode below (**⌥1–9** / **⌥D** to switch, **⌃⌥1–9** / **⌥⇧D** to move, **⌥⇧;** for service mode). Undo (**⌥Z**) and Redo (**⌥⇧Z**) are built in.

Highlight **Master** in Window Layout for the active shortcuts. The rotation and promotion defaults also apply to older configurations when both the key and action are free.

If a shortcut stops working, check **Unavailable Shortcuts** in the menu bar. [Resolve the conflict and retry](docs/configuration.md) without restarting Orbit.

## Workspaces

| Action | Shortcut |
| --- | --- |
| Window Layout for the current workspace | `⌃ ⌥ Space` |
| Window Layout for the highlighted Switcher result | `⌘ S` |
| Browse layouts, apply or cancel | `←` / `→` or `Tab` / `⇧ Tab`, `Return`, `Esc` |
| Preview next Master orientation in Window Layout | `Space` |
| Rotate [Master and Stack](docs/window-management.md#master-and-stack) or promote focused tile | `⌥ ⇧ R` / `⌥ ⇧ M` |
| Move focus or resize the primary area in Master | `⌥ H/J/K/L` / `⌥ −/=` |
| Pan the [Scroll layout](docs/window-management.md#scroll-layout) | `⌥` + horizontal scroll |
| Workspace Switcher | `⌥ Space` |
| Capture Screenshot | `⇧ ⌘ X` |
| Clipboard History | `⌃ ⌥ V` |
| Text Expander | `⌃ ⌥ S` |
| Prompt Manager | `⌃ ⌥ P` |
| [Voice Typing](docs/configuration.md#voice-typing) | Hold `Fn` (double-tap for hands-free, `Esc` to cancel; toggle in menu bar) |
| [Scratchpad](docs/configuration.md#scratchpad) | `⌃ ⌥ N` |
| Switch to `dev` | `⌥ D` |
| Switch workspace `1`–`9` | `⌥ 1`–`9` |
| Previous workspace (Automatic Tiling) | `⌃ ⌥ ←` |
| Next workspace (Automatic Tiling) | `⌃ ⌥ →` |
| Last workspace (back and forth) | `⌥ Tab` |
| Move workspace to next display | `⌥ ⇧ Tab` |

## Move Windows

| Action | Shortcut |
| --- | --- |
| Move to `dev` | `⌥ ⇧ D` |
| Move to workspace `1`–`9` | `⌃ ⌥ 1`–`9` |

## Application Rules

| Action | Shortcut |
| --- | --- |
| Create a rule for the focused window | `⌃ ⌥ R` |
| Navigate the list or picker, then open the selection | ↑ / ↓ then Return |
| Add a rule from the list | `⌘ N` |
| Move a rule up or down when all rules are visible | `⌘ ↑` / `⌘ ↓` |
| Enable or disable the selected rule | `⌘ B` |
| Show the settings file in Finder from the list or picker | `⌘ R` |
| Edit or duplicate the selected rule | `⌘ E` / `⌘ D` |
| Request deletion of the selected rule | `⌘ Delete` |
| Confirm deletion / cancel | Return / Esc |
| Move between editor controls | Tab / Shift Tab |
| Select or clear a numbered workspace | `1`–`9` |
| Cycle through layouts | ← / → |
| Change app, toggle named workspace entry, or toggle title filter | `A` / `W` / `T` |
| Save a rule / go back | Return / Esc |

While typing a workspace name or title, letters, numbers and arrow keys edit the text.

## Direction Keys (`H` Left, `J` Down, `K` Up, `L` Right)

| Action | Shortcut |
| --- | --- |
| Return to the last focused window on this workspace (built in) | ⌥ + backtick |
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

## Manual Tiling

Choose **Settings → Window Management → Window Snapping** for the following shortcuts.
In [Saved Layouts](docs/window-management.md#saved-layouts), use ↑/↓ to select, Space to preview,
Return to apply, ⌘Z to undo, ⌘N to create, ⌘E to edit, ⌘D to duplicate, ⌘Delete to delete
and Escape to close. Recorded layout shortcuts are active only in Window Snapping.

| Action | Shortcut |
| --- | --- |
| Left / Right / Top / Bottom half | `⌃ ⌥ ← / → / ↑ / ↓` |
| Top-left / top-right quarter | `⌃ ⌥ U / I` |
| Bottom-left / bottom-right quarter | `⌃ ⌥ J / K` |
| Left / middle / right third | `⌃ ⌥ D / F / G` |
| Previous / next display | `⌃ ⌥ [ / ]` |
| Center | `⌃ ⌥ C` |
| Grow / shrink | `⌃ ⌥ = / −` |
| Maximize | `⌃ ⌥ Return` |
| Restore previous frame | `⌃ ⌥ Delete` |

## Window Throw

Enable [Window Throw](docs/window-management.md#window-throw) in Window Snapping.
Hold `⌃ ⌥` over a window, move toward a destination and release. Escape cancels.
Change the modifiers and input method in **Configure Window Throw…**.

## Window Stash

In **Window Snapping**, enable **Window Stash**, choose **Configure Window Stash…** and expand **Shortcuts**.
All nine commands start unassigned. Select **Record…** and press a combination with
Command, Control or Option. Delete clears the binding and Escape cancels recording.

- Stash Left, Stash Right, Stash Top and Stash Bottom park the focused window.
- Toggle Stash uses the right edge for a new window. Unstash Focused Window restores its original frame.
- Cycle Stashed Windows previews the next tab. Escape dismisses temporary previews.
- Stash All Except Focused uses the right edge of each window’s display. Unstash All restores the group.

## Screenshot Editor (`⇧ ⌘ X`)

| Action | Shortcut |
| --- | --- |
| Copy to clipboard | `⌘ C` |
| Cancel / close | `Esc` |
| Undo / Redo | `⌘ Z` / `⇧ ⌘ Z` |
| Delete selected annotation | `Delete` / `Backspace` |
| Color and stroke | `C` |
| Crop | Toolbar button (`Return` to apply, `Esc` to cancel) |
| Arrow / Line / Rectangle / Circle / Star / Highlight / Number / Freehand | Tool shortcuts in toolbar (`S` for Star) |
| Text | `T` |
| Pixelate / Redact / Spotlight / Magnifier | Tool shortcuts in toolbar |
| Scroll Capture | Toolbar button (then `Return` to finish, `Esc` to cancel) |

## Clipboard History (`⌃ ⌥ V`)

While the search field has marked text, the input method handles keys until composition ends.

Recording is on by default. Toggle **Record Clipboard** in the menu bar to pause or resume. See [storage limits and privacy](docs/clipboard.md#recording-and-privacy).

| Action | Shortcut |
| --- | --- |
| Search / filter | Type a phrase or start with `img:`, `txt:`, `url:`, `app:` or `pin:` |
| Remove the last filter | `Backspace` with an empty search |
| Open item actions | Right-click a row or click ••• |
| Move selection | `↑` / `↓` or `⌃ P` / `⌃ N` |
| Paste a single row | `Return` or click |
| Toggle an individual entry | `⇧ Return`, `⌘ Return` or `⌘ Click` |
| Select a range from the highlighted row | `⇧ Click` or `⇧ ↑` / `⇧ ↓` |
| Toggle a row while grouping | Click or use a numbered row shortcut |
| Paste the group in selection order (images paste individually) | `Return` |
| Choose a numbered row (list only) | `1`–`8` (when search empty) or `⌘ 1`–`8` |
| Copy the row or group without pasting | `⌘ C` |
| Toggle pin | `⌘ P` |
| Save selected text item as snippet | `⌘ ⇧ S` |
| Save selected text item as prompt | `⌘ S` |
| Preview an item or combined text selection and return | `Tab` |
| Clear search and filters when no results match | `Esc` |
| Delete selected | Forward Delete with empty search, Backspace with empty search and no chips, or `⌘ Delete` |
| Leave preview, clear group, then close | `Esc` |

## Tasks

Open [Tasks](docs/tasks.md) globally with **⌃ ⌥ T**. Set a standalone binding such as
`ctrl-alt-g = "tasks"` in `[mode.main.binding]` to replace the default.

| Action | Shortcut |
| --- | --- |
| New task | ⌘ N |
| Move through tasks or suggestions | ↑ / ↓ |
| Edit, save or toggle Completed | Return |
| Complete or reopen | ⌘ Return |
| Save and add another | ⇧ Return |
| Accept suggestion | Tab |
| Duplicate | ⌘ D |
| Delete | ⌘ Delete |
| Undo last task change | ⌘ Z |
| Remove last chip with empty search | Backspace |
| Back, clear filters or dismiss | Esc |

## Prompt Manager (`⌃ ⌥ P`)

[Text Expander](docs/text-expander.md) opens the same library with `⌃ ⌥ S` and uses the keys below.

Override the default shortcut in `[mode.main.binding]` with `prompt-manager`.

| Action | Shortcut |
| --- | --- |
| Insert resolved prompt into previous app | `Return` |
| Copy resolved prompt | `⌘ C` |
| New prompt | `⌘ N` |
| New / manage folders | `⌘ ⇧ N` |
| Edit selected prompt | `⌘ E` |
| Duplicate selected prompt | `⌘ D` |
| Pin / unpin selected prompt | `⌘ P` |
| Delete selected prompt or folder (inline confirm) | `⌘ Delete` |
| Save prompt in editor | `⌘ S` |
| Full preview (in library) / next field (in editor) | `Tab` |
| Remove folder filter with empty search (Prompt Manager) | `Backspace` |
| Next / previous input in Fill Variables (Prompt Manager) | `Tab` / `⇧ Tab` |
| New line in a variable value | `⇧ Return` |
| Back or dismiss | `Esc` |
