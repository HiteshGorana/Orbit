# Screenshot development

Read this guide for changes to `src/capture_worker.h` as well.

## Find the owner

- `capture.c` coordinates editor lifetime. `capture.h` exposes its interface to the worker.
- `editor/` handles acquisition, input, gestures, selection and presentation.
- `toolbar/` owns controls and palettes. `annotations/` owns drawing, effects and text.
- `scrolling/` handles stream capture, controls and stitching.
- `export/` encodes images.

## Preserve these invariants

- `src/capture_worker.c` owns the PID and style exchange. Keep menu and shortcut restoration in the manager.
- Launch capture workers through `src/capture_worker.h`.
  Keep worker stdout available for the style reply. Send diagnostics to stderr.
- Keep editor windows hidden and input hooks inactive until all capture frames arrive so macOS consent stays clickable.
- Preserve redactions in previews and both ordinary and scrolling exports.
  Check the final pixels when changing cropping, scaling or compositing.
- Keep selection handles, toolbars and other editor controls out of exported images.
- Copy PNGs directly to the pasteboard without persisting screenshots to disk.
- Release capture resources when editing ends. Check cancellation as well as completion.
  Dispatch UI work back to the main queue after scrolling capture processing.

## Regression coverage

See [test guidance](../../tests/AGENTS.md) and follow root approval rules.
Use focused fixtures in `tests/screenshots/` for rendering, toolbar and stitching changes.
For editor integration, start with the relevant case under `tests/screenshots/capture/`.
`tests/screenshots/capture.c` runs the fixtures. `tests/screenshots/worker.c` covers process integration.
