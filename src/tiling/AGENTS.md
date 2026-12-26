# Window management

Read this guide for changes to `src/recovery.c` and manager session handling as well.

## Find the owner

- `windows.c` owns managed windows and native desktops.
- `discovery/` handles Accessibility (AX) observations, focus and window lifetime.
- `tree.c` and `tree.h` implement the layout tree. `layout/layout_constraints.c` computes geometry
  without AX calls. `layout/layout_execution.h` commits the final frames.
- `layout/strip.h` owns single-display Scroll ordering, geometry and motion. The Window Layout picker reads and commits desktop modes through `desktopLayout` and `setDesktopLayout`. Manual uses the same desktop mode field. Use `manualPlacement()` for free placement and `tilingPaused` for global pause. Keep map presentation in `src/app/scroll_map.h` and the desktop tree available for restoration.
- `layout/master.h` orders Master windows independently of Scroll. Build temporary splits in `layout/layout_constraints.c` and keep the desktop tree available for Tiling.
- `layout/tile_drag.h` owns pointer gestures and drop targets. Keep AppKit monitoring and overlay presentation in `src/app/window_controls.h`.
- `manual_tiling.h` owns independent positioning, configurable snap areas, drag previews, drag-away unsnap and restore frames. Keep snapping-only access on demand and share frame writes with automatic placement. Saved layouts use the same discovery batch and frame writer for one pass. Keep metadata, one-shot triggers and undo state in `src/app/layout_store.h` outside the automatic desktop tree. Gate event callbacks and delayed applies on active Window Snapping.
- Snap Assist computes remaining regions and adaptive grid layout in `snap_assist.c` and presents the transient overlay, async ScreenCaptureKit thumbnails (bounded memory, icon-only fallback when unauthorized) and keyboard/mouse selection in `src/app/snap_assist.h`. Gate activation on Window Snapping mode and `snapAreas.assist`.
- Window Throw shares hit testing, restore records and frame writes in `manual_tiling.h`.
  Keep event taps and the picker in `src/app/window_throw.h` and settings in `src/app/throw_settings.h`.
- Window Stash uses the drag callback in `manual_tiling.h` and the layout parking corner.
  Keep tab state, AX observation and recovery handoff in `src/app/window_stash.h` and the
  transient settings panel in `src/app/stash_settings.h`.
- `frames/` handles AX access, placement and correction after an app responds.
- `desktops.h` handles native macOS desktop tracking and `desktop_session.h` handles session persistence and legacy migration.

## Preserve these invariants

- Change managed window state on the main queue. Recheck delayed work after a window disappears.
- Scope layout mode, focus and trees to the active native macOS desktop.
- A window owns a node through either its attached leaf or its detached spare.
  Preserve ownership across floating changes, desktop transfers and window array compaction.
- Record original frames through `src/recovery.c` before moving automatically managed windows.
  Keep recovery keyed by process and window ID. Forget stale records on termination.
- Clamp displaced or off-screen frames onto visible displays on discovery and shutdown restore.
- On disable, verify accessible frames before retiring recovery. Invalidate delayed work with
  `windowGeneration` and release tracking only after a successful handoff.
- Save the layout before restoring frames on shutdown. Keep repeated quit notifications safe.

## Regression coverage

See [test guidance](../../tests/AGENTS.md) and follow root approval rules.
Use `tests/tiling/geometry.c` for isolated layout and tree checks.
Start with `tests/tiling/model.c` for commands, placement and restore behavior.
Use `tests/integration/ipc.c` for channel failures and `tests/tiling/overview.c` for panel behavior.
