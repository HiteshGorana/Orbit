# AeroSpace configuration compatibility

Orbit reads numbered workspaces, binding modes, command arrays, fixed gaps, accordion padding and default root layout and orientation. See [the starter configuration](README.md#optional-configuration) and [nested layout example](README.md#try-a-nested-layout).

The `[mode.main.binding]` table must contain at least one shortcut. Bindings in other modes cannot activate the main mode at startup.

Use `build/Orbit.app/Contents/MacOS/Orbit --check-config` to inspect parsed bindings without registering global shortcuts.
