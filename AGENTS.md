# Working on Orbit

Orbit is a macOS menu bar app written in C17. It calls AppKit through the Objective-C runtime.
Default to [Orbit Local](docs/development.md#development-channel) for development. Run commands from the repository root.

## Local workflow

- After app code, resource or build changes, automatically run `make -s local-build` once before finishing.
  Skip documentation-only edits. If this checkout already has a watcher, verify its latest rebuild instead.
- For a launch request use `make dev`. For continuous rebuilding use `make watch` and reuse any active watcher.
  Use `make onboarding` for a setup preview. A build request alone should leave the desktop unchanged.
- Only stop, reset or switch a running app when requested. Keep local changes out of installed apps.
- Use `make all` for Stable when the task needs that identity.
  A push to main runs CI. Push or publish a Stable release only when requested.

## Mandatory UI design review

Before implementing **any UI change**, read [DESIGN.md](DESIGN.md) and inspect the approved
visual references in source. Follow Orbit Panel (`src/app/orbit_panel.h`) and Window Layout
(`src/app/layout_picker.h`) for panels and badges, Clipboard Manager for search, lists and
shortcut hints, and Screenshot Toolbar for grouped tools and palettes. Identify the closest
component and reuse its implementation, metrics and interaction states. Do not invent
replacement styling or redesign unrelated surfaces.

Follow the verification checklist in DESIGN.md and report any checks skipped. Existing
launch and test approval rules still apply. Update DESIGN.md alongside approved changes to
shared patterns. Keep audit findings separate from design requirements.

## Before editing

Read the relevant guide below, including when the entry point lives outside its directory.
For changes spanning features, follow each affected guide.
Use [ARCHITECTURE.md](ARCHITECTURE.md) for startup, process boundaries and state ownership.

| Task | Entry points under src/ | Guide |
| --- | --- | --- |
| Startup, session and menus | `main.c`, `manager_lifecycle.h`, `status_menu.h`, `app/` | [Lifecycle](ARCHITECTURE.md#manager-lifecycle) |
| Release packaging and updates | `status_menu.h`, repository script `scripts/release.py` | [Release guide](docs/development.md#publishing-a-release) |
| Window management and recovery | `tiling/windows.c`, `tiling/frames/frame_placement.h`, `recovery.c` | [Tiling](src/tiling/AGENTS.md) |
| Capture, editing and export | `capture_worker.h`, `screenshots/capture.c`, `screenshots/toolbar/` | [Screenshots](src/screenshots/AGENTS.md) |
| Clipboard recording and panel | `clipboard.h`, `clipboard/search.h`, `clipboard/panel.h` | [Clipboard](src/clipboard/AGENTS.md) |
| Configuration and shortcuts | `config/config.c`, `config/rule_file.h`, `app/rules_window.h`, `app/rule_sheet.h`, `config/shortcuts.c`, `hotkeys.h` | [Configuration](ARCHITECTURE.md#configuration-and-setup) |
| Setup and permissions | `onboarding/pages.h`, `onboarding/access.h` | [Setup](ARCHITECTURE.md#configuration-and-setup) |
| Text Expander and prompts | `prompts.h`, `prompts/` | [Prompts](ARCHITECTURE.md#prompts-and-text-expansion) |
| Tasks | `tasks/panel.h`, `tasks/todo.c` | [Tasks](ARCHITECTURE.md#tasks) |
| Scratchpad | `scratchpad/scratchpad.c`, `scratchpad/scratch_note.c` | [Scratchpad](ARCHITECTURE.md#scratchpad) |
| Timer and shared controls | `app/orbit_panel.h`, `pomodoro.h`, `pomodoro/`, `shared/` | [UI](ARCHITECTURE.md#native-ui) |
| Test code, fixtures and Makefile targets | `tests/` | [Tests](tests/AGENTS.md) |

## Work efficiently

- Start with the relevant row and guide. Read only the architecture section needed for cross-feature changes.
- Locate symbols with `rg -n` and read nearby code before opening whole files. Reuse existing helpers.
- Keep changes scoped and avoid unrelated formatting.
- Add regression cases for fixes and exercise success, failure and cleanup for new behavior.
  Review missed branches before changing coverage or resource budgets.
- Choose the smallest approved target. Use `make -s <target>` to hide recipe echoes and retain diagnostics.
- Summarize passes and report actionable failures. Expand logs only when diagnosing a problem.

## Test approval

Run tests and benchmarks only with explicit user approval for the current task.
Run only the approved targets. This rule overrides any other testing instructions.
Building with `make local-build` or `make all` and writing regression tests need no approval.
Use disposable processes for recovery tests and private pasteboards for clipboard and screenshot tests.
Distinguish simulated checks
from live desktop and physical input checks.

## Shared conventions

- Put independently testable logic in C files with narrow headers. Pass configuration and state explicitly.
- Start production include paths at `src/`. Keep C basenames unique and private headers with their owner.
- Follow `.clang-format`. Limit `make format` to touched files with `FORMAT_FILES` unless asked for a full pass. See [lint and formatting](docs/development.md#lint-and-formatting).
- Prefer event callbacks and stop timers when idle to preserve low idle CPU usage.
- Preserve configuration syntax and migration. Keep Local isolated from Stable settings and its update feed.
  See [Development channel](docs/development.md#development-channel).
- Keep global shortcut registration and dispatch in `src/hotkeys.h`.
- Keep the shared `local.orbit.lock` and legacy lock in `src/manager_lifecycle.h` to exclude competing managers.
- Keep browser discovery and selection in `src/status_menu.h`. Handle both HTTP and HTTPS.
- Keep Pomodoro controls and timer state in `src/pomodoro.h`. Use a monotonic deadline and one main-queue timer during playback.
  Keep countdown updates independent of workspace changes.

## Before finishing every task

1. Compare the result with the request and check for unintended changes.
2. Review the affected docs against the final code. Update them in the same task.
   - Update the relevant [feature guide](README.md#documentation) for user-visible changes and keep the README brief. Record shortcut changes in [SHORTCUTS.md](SHORTCUTS.md)
     and accepted configuration syntax or compatibility changes in [COMPATIBILITY.md](COMPATIBILITY.md).
   - Update [ARCHITECTURE.md](ARCHITECTURE.md) for lifecycle, dependencies or state ownership.
   - Update the relevant AGENTS.md for feature boundaries and [test guidance](tests/AGENTS.md) for targets or workflows.
3. Fix outdated examples, commands and references after moves. Keep one source of truth.
   Skip edits if the docs still match. Resolve known discrepancies before claiming completion.
4. Verify with approved targets only. For docs, prefer `make docs-check` alongside a review of meaning.
5. Report verification and any remaining limitations, including checks skipped.
