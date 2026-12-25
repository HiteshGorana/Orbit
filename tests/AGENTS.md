# Working on Orbit tests

Follow the [root approval and isolation rules](../AGENTS.md#test-approval).
Run Make targets from the repository root. Check aggregate prerequisites before
requesting approval so the user knows which checks use the foreground desktop.

## Choose the narrowest target

| Make target | Coverage and environment |
| --- | --- |
| `lint` | Clang-Tidy checks on production translation units and project headers |
| `format-check` | Read-only C style check across source and tests |
| `docs-check` | Standalone Python 3 check of local Markdown links, source paths and Make targets. No app build. |
| `architecture-test` | Clang dependencies and private header ownership in `architecture/architecture.awk` |
| `test` | Architecture and the seven feature targets below, including a signed build |
| `config-test` | Signed CLI plus sanitizer checks for malformed TOML, bounds, rule saves, stale edits and reload |
| `tasks-test` | Foreground Tasks fixture with temporary files, private pasteboard, completion sounds, both appearance captures over macOS wallpapers under `build/tasks-review`, draft recovery, and 100 to 10,000 row fixture measurements. Requires Screen Recording access. |
| `scratchpad-test` | Temporary note files, UTF-8 counts, size limits and failed reads and writes |
| `expander-bench` | Isolated trigger checks and sorted index measurements at four scales |
| `expander-profile` | Foreground AppKit fixture with a temporary home, private pasteboard and a permission-dependent event tap for idle measurements |
| `prompts-test` | Prompt store CRUD, folders, fuzzy search, variables, preview, atomic JSON persistence, drafts and JSON/Markdown/text import/export |
| `prompts-ui-test` | Foreground Prompt Manager panel, variable pills, inline editor, folders, draft restore, `{{input}}`, clipboard `⌘S` handoff and insertion |
| `history-test` | Disposable SQLite database and key, crash recovery, authenticated reads, lazy image restore and expiry |
| `item-test` | Clipboard UTF-8, equality and partial snapshot cleanup without a panel |
| `onboarding-test` | Translocated app-copy matching and shortcut-consume guard without opening setup |
| `tiling-test` | Isolated tree and geometry checks, then simulated windows, application rules, drag gestures, shortcuts and session restore |
| `recovery-test` | Disposable recovery IPC and failure delivery |
| `screenshot-unit-test` | All seven focused screenshot checks in the next two rows |
| `crop-test`, `text-test`, `toolbar-test`, `readout-test` | Focused editor geometry, text, controls and readout |
| `export-test`, `drawing-test`, `scroll-test` | Image encoding, drawing and synthetic stitching |
| `capture-test` | Graphical session, synthetic images and capture worker lifecycle |
| `overview-test` | Foreground workspace UI, Window Layout handoff and confirmation, Application Rules picker, inline editor and keyboard navigation, focus border, drop preview and Scratchpad autosave with a temporary home and substituted shortcut registration |
| `clipboard-test` | Foreground clipboard panel and private pasteboard |
| `verify` | Runs `test`, Python report checks, then capture, overview, clipboard and onboarding suites serially |
| `check` | Non-graphical lint, style, docs, guards, coverage and resource budgets |
| `coverage`, `coverage-full` | LLVM-instrumented test or foreground verify respectively. See [coverage](../docs/development.md#regression-checks-and-coverage) |
| `guard-test`, `resource-test` | Synthetic gate failures and a five-second simulated soak respectively |
| `visual-test`, `workflow-test` | Same foreground onboarding preview with rendered title checks |
| `live-test`, `latency` | Live Accessibility calls against disposable windows, can change focus. The live command exercise uses starter bindings and latency uses a fixture |
| `framework-test`, `lifecycle-test` | Launch fixture apps on the desktop. See [framework setup](integration/frameworks/README.md) |

## Benchmarks and audits

- `scale` and `soak-test` exercise simulated workloads. The latter includes image processing.
- `idle-test` samples an existing manager and recovery worker.
- `perf-report` includes live latency, scale, soak and optional idle measurements.
- `history-bench` measures clean reopen, recovery and peak reader RSS with 1,000 synthetic rows including 100 image blobs. It skips Keychain, panel and pasteboard access.
- `clipboard-bench` measures CPU, memory and filter latency over 100 searches of 1,000 rows, then runs the clipboard harness including a 300-image private pasteboard run with 1 MiB padded PNGs. `screenshot-audit` uses synthetic Retina images.

## Window management checks

`ORBIT_MANAGEMENT_REVIEW=1 make -s latency` uses three disposable AX windows, simulated
shortcut registration and 100 disable/enable cycles. It measures all three window management modes,
drag-to-snap areas (preview, Esc cancel, modifier gating, drag-away unsnap and snap latency) and three-window
saved layout restoration, checking observer counts, parked windows, pause state,
pending work and cleanup. Focus, pointer input and hit testing are simulated. AX frame writes
and readback use real fixture windows. The report includes positioning latency, idle CPU,
RSS and instrumented AX calls.
Add `ORBIT_MANAGEMENT_START_ENABLED=1` to measure enabled fixture initialization separately.
These are foreground fixture measurements and exclude unrelated utility startup.

For Saved Layouts, create **build/saved-layouts-review** and run
`ORBIT_LAYOUT_CAPTURE="$PWD/build/saved-layouts-review" make -s overview-test`.
This captures both appearances in the disposable AppKit fixture. Add
`ORBIT_LAYOUT_WINDOWS=1` for individual window screenshots including file panels.
That mode requires Screen Recording. Review native file picker contents before sharing.

For the Window Snapping submenu, create **build/snapping-menu**, place the pointer near
the center of the primary display and leave it still. Run
`ORBIT_SNAPPING_MENU="$PWD/build/snapping-menu" make -s overview-test CC='xcrun clang -DORBIT_LOCAL'`.
This exercises the two layout actions and the snapping toggles and panels in a disposable
Local fixture. It requires Accessibility and Screen Recording for the layout snapshot and
light and dark menu captures. The fixture uses temporary preferences and process-local taps.

For Snap Assist, `make -s tiling-test` covers remaining-region math, gaps, occupancy and grid
navigation. Create **build/snap-assist-review** and run
`ORBIT_SNAP_ASSIST_BENCH=1 ORBIT_SNAP_ASSIST_CAPTURE="$PWD/build/snap-assist-review" make -s overview-test`
for toggle persistence, multi-step snapping, keyboard/mouse flows, permission fallback,
multi-display isolation, 5/10/25/50-window latency/CPU/RSS/AX benchmarks, 50-cycle leak
checks and light/dark captures.

## Window Throw checks

`make -s tiling-test` checks the eight sectors and activation distances.
`ORBIT_THROW_REVIEW=1 make -s latency` uses one disposable foreground AX window and
scripted callbacks with simulated hit testing. It measures 30 throw and restore pairs,
including release through AX frame readback. Idle samples exclude global event taps.
Add `ORBIT_THROW_MOVIE=1` for screenshots and a recording in **build/throw-review**.
This requires Screen Recording. Keep the primary display clear during capture.

## Window Stash checks

Create `build/stash-review` and run
`ORBIT_STASH_CAPTURE="$PWD/build/stash-review" make -s overview-test` for the settings
captures, simulated shortcut conflicts, tab spacing and display boundaries.
`ORBIT_STASH_REVIEW=1 make -s latency` runs three disposable windows with real AX
operations, idle measurements, timed preview and hide, and worker recovery on pipe EOF.
It needs Accessibility and can change focus. Add `ORBIT_STASH_MOVIE=1` for a six-second
screen recording of scripted callbacks in `build/stash-review/stash.mov`. This requires
Screen Recording. Keep the right edge of the primary screen clear.

## Master checks

Run **make -s tiling-test** for simulated Master layout, lifecycle, drag and session checks.
**ORBIT_MASTER_PICKER=1 make -s overview-test** exercises the picker on one display through
AppKit callbacks. Add **ORBIT_MASTER_ACCESSIBILITY=1** to substitute VoiceOver, Reduce Motion
and Increase Contrast preference results in the test process. This checks labels, shortcut
registration and rendering branches. It cannot verify spoken feedback or physical input.

**ORBIT_MASTER_REVIEW=1 make -s latency** uses four visible disposable
windows on one display. It measures Tiling and Master resize commands including an AX frame
read, then captures the visible screen area to **build/master-*.png**. It requires Accessibility
and Screen Recording and can change focus. Peak RSS is cumulative within the process.
Add **ORBIT_MASTER_MOVIE=1** for a 12 second recording of picker preview, rotation and promotion
at **build/master-demo.mov**. The drag test uses a real AX move and simulated pointer callbacks.
Alternatively, set **ORBIT_MASTER_WINDOWS** to 6 through 10 to check minimum sizes and overflow
at 1280 × 720 and 1440 × 840 points. The test limits the usable area through outer gaps.
The fixture mixes a measured TextEdit minimum of 115 × 46 with larger AppKit window minimums.

## Scroll checks

Running **ORBIT_SCROLL_LATENCY=1 make -s latency** starts the single-display Scroll benchmark with three disposable AX windows. It measures command and centered-frame completion latency, CPU and process peak RSS, then checks rapid reversals and idle CPU. It can change focus.

Running **ORBIT_MAP_CAPTURE=1 make -s overview-test** runs just the foreground Scroll UI checks and writes the AppKit view to **build/scroll-map.png**. The bitmap excludes the live desktop backdrop.

See [Scroll measurements](../PERFORMANCE.md#reproduction) for the optional profile, live window-count matrix, simulated width matrix and isolated map timings. The [Scroll QA guide](../QA_REPORT.md#repeat-the-checks) covers process-local appearances, leak checks and the optional framework workload.

## Adding a regression

Keep feature cases in `tiling/`, `screenshots/`, `onboarding/`, `config/` or `clipboard/`. Use `integration/` for
cross-process fixtures, `performance/` for measurement code and `support/` for shared helpers.
Load TOML via `tests/fixtures/` from the repository root. Keep generated output under `build/`.

Prefer linking the public interface as in `tiling/geometry.c` and `onboarding/practice.c`.
Use the existing mock callbacks for deterministic failures. Some fixtures include
production C files directly to replace callbacks. Check the Makefile source lists
before linking another copy of the same translation unit.
Clean up child processes, temporary files and UI resources on failure as well as success.
A simulated shortcut or direct callback cannot establish physical keyboard behavior.

The main workflow builds Stable and Local and runs `python3 tests/integration/channels.py`
with temporary homes to check configuration and bundle isolation. `python3 tests/integration/local_watch.py` covers watcher startup, duplicate prevention, shutdown and restart after failure with a disposable process and simulated builds. Scratchpad tests cover both paths. `make config-test` checks migration and overwrite protection in temporary homes.

For release changes, `make package VERSION=0.1.0` builds and verifies local artifacts using
the maintainer's Keychain. Never use `make release` as a test. It runs `make test` and publishes publicly.

Run `python3 tests/release/notarization.py` to check Stable signing preconditions and simulated notary command sequencing without contacting Apple.
