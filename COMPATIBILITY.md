# Supported Orbit configuration

Orbit reads numbered workspaces, binding modes, command arrays, fixed gaps, accordion padding and default root layout and orientation. See [the starter configuration](docs/configuration.md) and [nested layout example](docs/window-management.md#try-a-nested-layout).

The `[mode.main.binding]` table must contain at least one shortcut. Bindings in other modes cannot activate the main mode at startup. Each key combination must be unique within its mode. For example, `alt-shift-x` and `shift-alt-x` refer to the same shortcut. Separate modes can reuse a combination.

Use `build/Orbit.app/Contents/MacOS/Orbit --check-config` to inspect parsed bindings without registering global shortcuts.
