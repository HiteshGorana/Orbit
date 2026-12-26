# Supported Orbit configuration

Orbit reads binding modes, command arrays, fixed gaps, accordion padding and default root layout and orientation. See [the starter configuration](docs/configuration.md) and [nested layout example](docs/window-management.md#try-a-nested-layout).

The `[mode.main.binding]` table must contain at least one shortcut (configs containing only legacy workspace bindings still load during migration). Bindings in other modes cannot activate the main mode at startup. Each key combination must be unique within its mode. For example, `alt-shift-x` and `shift-alt-x` refer to the same shortcut. Separate modes can reuse a combination.

## Window management

[Saved Layouts](docs/window-management.md#saved-layouts) keeps the existing `SavedLayoutsV1`
preferences. Layouts without a trigger remain manual. Layout exchange uses individual
property lists and clears shortcuts, process identities and event triggers on import.

- Use `window-layout` as a standalone binding to open the layout picker. An explicit binding replaces its default shortcut in that mode.
- [Master and Stack](docs/window-management.md#master-and-stack) accepts `master rotate` and `master promote` while active. Existing directional focus and smart resize commands work in Master. In main mode, `alt-shift-r` and `alt-shift-m` are fallbacks for rotate and promote respectively. Configured keys and actions take precedence.
- [Scroll layout](docs/window-management.md#scroll-layout) accepts `scroll smart`, `scroll center`, `scroll off` and `scroll toggle` (Smart or Off). Bind `scroll width N` with N equal to 33, 50, 60, 75 or 100. Scroll commands have no effect with multiple displays or paused tiling.
- `focus last` selects the previous eligible window on the active macOS desktop. Orbit registers Option + backtick in main mode unless a binding uses that key or command.
- `tasks` opens Orbit Tasks as a standalone binding. An explicit key or command overrides the default `⌃⌥T`.
- `prompt-manager` toggles Prompt Manager. Orbit registers `⌃⌥P` in main mode unless a binding uses that key or command.
- Top-level `focus-border-width` accepts integers from 0 to 8 points and defaults to 0. Top-level `drag-tiles` accepts a boolean and defaults to true.
- Up to 64 ordered `[[window-rule]]` tables are accepted. Each requires an exact `app` bundle ID (up to 255 bytes) and `layout` (`floating` or `tiling`). Optional `title` is a case-insensitive substring up to 127 bytes. Optional `enabled` is a boolean that defaults to true. Unknown rule keys are rejected. The native editor writes single-line fields under `[[window-rule]]` and leaves linked files untouched. See [examples](docs/configuration.md#window-rules).
- **Legacy workspace migration**: existing `persistent-workspaces` arrays, legacy workspace commands (`workspace`, `move-node-to-workspace`, `workspace-back-and-forth`, `move-workspace-to-monitor`) and legacy `workspace` keys on `[[window-rule]]` entries are ignored safely on load without rejecting the file or registering dead shortcuts.

Use `"build/Orbit Local.app/Contents/MacOS/Orbit" --check-config` (or `build/Orbit.app/Contents/MacOS/Orbit --check-config` for Stable) to inspect parsed bindings without registering global shortcuts.
