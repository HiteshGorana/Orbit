# Supported Orbit configuration

Orbit reads numbered workspaces, binding modes, command arrays, fixed gaps, accordion padding and default root layout and orientation. See [the starter configuration](docs/configuration.md) and [nested layout example](docs/window-management.md#try-a-nested-layout).

The `[mode.main.binding]` table must contain at least one shortcut. Bindings in other modes cannot activate the main mode at startup. Each key combination must be unique within its mode. For example, `alt-shift-x` and `shift-alt-x` refer to the same shortcut. Separate modes can reuse a combination.

## Window management

[Saved Layouts](docs/window-management.md#saved-layouts) keeps the existing `SavedLayoutsV1`
preferences. Layouts without a trigger remain manual. Layout exchange uses individual
property lists and clears shortcuts, process identities and event triggers on import.

- Use `window-layout` as a standalone binding to open the layout picker. An explicit binding replaces its default shortcut in that mode.
- [Master and Stack](docs/window-management.md#master-and-stack) accepts `master rotate` and `master promote` while active. Existing directional focus and smart resize commands work in Master. In main mode, `alt-shift-r` and `alt-shift-m` are fallbacks for rotate and promote respectively. Configured keys and actions take precedence.
- [Scroll layout](docs/window-management.md#scroll-layout) accepts `scroll smart`, `scroll center`, `scroll off` and `scroll toggle` (Smart or Off). Bind `scroll width N` with N equal to 33, 50, 60, 75 or 100. Scroll commands have no effect with multiple displays or paused tiling.
- `focus last` selects the previous eligible window. Orbit registers Option + backtick in main mode unless a binding uses that key or command.
- `tasks` opens Orbit Tasks as a standalone binding. An explicit key or command overrides the default `⌃⌥T`.
- `prompt-manager` toggles Prompt Manager. Orbit registers `⌃⌥P` in main mode unless a binding uses that key or command.
- Top-level `focus-border-width` accepts integers from 0 to 8 points and defaults to 2. Top-level `drag-tiles` accepts a boolean and defaults to true.
- Up to 64 ordered `[[window-rule]]` tables are accepted. Each requires an exact `app` bundle ID (up to 255 bytes) and at least one of `workspace` (up to 31 bytes, no whitespace or leading hyphen) or `layout` (`floating` or `tiling`). Optional `title` is a case-insensitive substring up to 127 bytes. These fields are nonempty strings. Optional `enabled` is a boolean that defaults to true. Unknown rule keys are rejected. The native editor writes single-line fields under `[[window-rule]]` and leaves linked files untouched. See [examples](docs/configuration.md#window-rules).

Use `build/Orbit.app/Contents/MacOS/Orbit --check-config` to inspect parsed bindings without registering global shortcuts.
