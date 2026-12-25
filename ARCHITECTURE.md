# Orbit architecture

Orbit uses one executable for the menu bar manager and its helper processes.
Start at `src/main.c` to trace an invocation. Start at the owning C file below
to trace a feature. Paths in this guide are relative to `src/` unless noted.

## Compilation and dependencies

The Makefile discovers C files recursively and compiles each as a separate translation unit.
Many headers contain static functions that share their owner's file-local state.
Including one in a second unit can silently create a second copy of that state.
Read the owner's include order before moving a function or adding a forward declaration.

| Translation unit | Responsibility |
| --- | --- |
| `main.c` | Process selection, manager, hotkeys, menus, clipboard and Pomodoro |
| `config/config.c` | TOML parsing, starter configuration and validation |
| `config/shortcuts.c` | Shortcut parsing and key names |
| `clipboard/item.c` | Clipboard item lifetime, equality and search matching |
| `voice/waveform.c` | Voice typing waveform DSP, history and Fn state machine |
| `voice/Transcriber.swift` | macOS 26+ `SpeechAnalyzer`/`SpeechTranscriber` bridge (fallback `SFSpeechRecognizer`) |
| `scratchpad/scratchpad.c` | Floating editor, menu bar icon and delayed saves |
| `scratchpad/scratch_note.c` | Plain-text note storage and counts |
| `prompts/store.c` | Prompt Library CRUD, fuzzy search, variables, JSON persistence and import/export |
| `onboarding/onboarding.c` | Setup UI, installation and permissions |
| `tiling/windows.c` | Window identity, desktop state, AX interactions and layout execution |
| `tiling/tree.c` | Tree operations shared with the window manager through `tiling/tree.h` |
| `tiling/layout/layout_constraints.c` | Minimum sizes, tile geometry and resize spans |
| `tiling/snap_assist.c` | Snap Assist remaining-region geometry, occupancy checks and adaptive grid layout |
| `shared/child.c` | Child exit observation, reaping and main-queue completion |
| `capture_worker.c` | Capture process lifetime and style exchange |
| `recovery.c` | Manager channel and crash recovery worker |
| `screenshots/capture.c` | Capture, editing and export |

`orbit.h` carries common manager types and declarations. The editor has a narrower
interface in `screenshots/capture.h`. Setup communicates through `onboarding/onboarding.h`.
Keep implementation details behind those boundaries when extending an API.

The repository's `tests/architecture/architecture.awk` checks Clang's transitive
dependencies. It maps object names to sources by basename and checks header owners,
unused headers and production C files included by other C files. The shared header
table documents which translation units may use each interface.

## Configuration and setup

Worker flags branch before normal startup. On a normal release launch from AppTranslocation,
Orbit compares the bundle with its channel’s copy in /Applications. If identical, it asks
Launch Services to start that copy with `--continue-setup` before taking the manager lock.
This prevents repeated handoffs. A missing or different copy or a failed launch leaves
startup in the original process.

`app/config_path.c` resolves [channel paths](docs/development.md#development-channel).
Stable and Dev copy a legacy file once using an exclusive rename. The per-channel
`ConfigPathMigrated` preference prevents reimport after deletion. CLI checks, previews
and Local skip legacy discovery.
The parser loads built-in defaults through `load(NULL, &cfg)`. This lets setup offer
a starter configuration without overwriting the user's TOML.

- `--check-config [file]` requires a nonempty main binding table, just like manager startup.
- `--check-menu` exercises menu construction separately from window management.
- `--preview-onboarding` returns after setup. The preview never commits setup choices.
- `--continue-setup` selects the post-install path after moving to Applications.

A first launch with an invalid file can still offer defaults. A returning user
who has lost Accessibility access gets the access-only flow with an explicit Continue button.
First launch skips already granted access and advances to the ready screen when permission arrives.
If access is lost at Finish, granting it again restores the final choices. Back returns to configuration
or welcome and skips completed permission prompts. Canceling setup exits
before manager startup. Accepted first-launch choices travel in `SetupResult`
until recovery starts. The manager applies the clipboard choice before building the menu
so its checkmark and storage worker agree, then commits the remaining choices in `saveSetup`. This avoids marking setup complete when
shortcut registration or recovery startup fails.

The manager owns one Application Rules panel in `app/rules_window.h`. Its app picker and inline editor in `app/rule_sheet.h` preserve a draft and a snapshot for conflict detection. Closing the panel removes the keyboard monitor, clears picker results and restores shortcuts. The Workspace Switcher and Application Rules share the panel, header, footer and badge drawing in `app/orbit_panel.h`. The configuration module validates a temporary TOML file in `config/rule_file.h`, publishes it by rename and updates only the active rules. Explicit starter mode keeps its rules in the channel’s **starter-rules.toml** so an ignored import is never overwritten. The manager reads only its rules at startup and reload.

## Manager lifecycle

The channel preference `DisableWindowManagement` defaults to false. The following steps describe
enabled startup. Disabled startup keeps the Orbit locks, utility shortcuts, menu, signal handlers
and shared activation, display and session notifications. It skips the competing manager check,
window recovery, desktops, app discovery and AX observers. It leaves the saved session intact.
Automatic Tiling takes precedence over a legacy dual-enabled configuration. When
`DisableWindowManagement` is true, `WindowSnapping` selects snapping or Off.
`app/saved_layouts.h` owns the transient picker and editor. `app/snap_areas.h` owns
the transient Snap Areas configuration panel and persists `SnapAreasV1` via
`app/preferences.h`. `app/layout_store.h` keeps
normalized geometry and window metadata in `SavedLayoutsV1`, discovers visible windows
on capture and discovers only requested applications on apply. It discards AX references
after each pass. The manager forwards display identity changes, wake, launch and
application-open notifications to the layout store. Only opted-in layouts in snapping
mode schedule a single main-queue apply after a 400 ms settling interval. The store
suppresses launches it initiated and retains hidden applications for one undo. A generation invalidates
pending launch completions on another apply, lock, quit or mode exit. Only the most recent
undo snapshot lives in memory. `hotkeys.h` binds saved shortcuts after utility and manual keys. In
snapping-only mode, `tiling/manual_tiling.h` resolves the focused window on a shortcut or
the hit window on the first drag event, caches display bounds for the active drag,
drives the shared translucent snap preview, restores pre-snap size on drag-away and
cancels on Escape via a monitor installed only while a preview is visible. A bounded
restore cache stores frames by PID, process start and window ID without holding AX
references. The monitor releases the dragged window on mouse-up, lock or teardown.

[Window Throw](src/app/window_throw.h) uses the snapping monitor lifecycle. The optional
session event taps run on the main queue. Pointer movement, scroll and key monitoring
run only during a gesture. The session retains one AX hit and caches display bounds and
restore geometry. Selection changes use the shared preview. Release revalidates the
target through the manual frame writer without activating the app. Lock, Space and
display changes cancel the session. [Throw settings](src/app/throw_settings.h) persist
in the channel’s `WindowThrowV1` preferences.

[Window Stash](src/app/window_stash.h) shares the snapping drag and its cached display
geometry. It keeps AX elements and a panel per stashed window, shares an observer per PID
and installs pointer and Escape monitors while tabs exist. A generation cancels stale
hover and hide callbacks. The first stash starts the existing recovery worker and records
the original frame before moving. Restoration verifies placement before dropping the record.
Mode changes retire the snapping worker before automatic management starts.
[Settings](src/app/stash_settings.h) stores preferences and recorded keys in the channel’s
`WindowStashV1` dictionary. Carbon registration and dispatch stay in `hotkeys.h`.

1. `runManager` in `manager_lifecycle.h` checks for a known conflicting manager and acquires
   `local.orbit.lock` plus the legacy lock. Both descriptors stay open until exit.
2. The manager chooses the paused state, installs the Carbon hotkey handler,
   binds the main mode and starts the recovery worker.
3. It builds the menu, saves accepted setup choices, starts clipboard recording
   when enabled, initializes desktops and consumes the saved workspace session.
4. It installs signal and workspace observers, tracks running apps and enters
   the AppKit event loop. New applications are also checked for conflicts.

The Settings action in `manager_lifecycle.h` snapshots the layout before restoring windows.
If restoration fails, tracking and recovery remain active. A successful handoff sends a
zero PID and zero window ID to retire the recovery worker without replaying its records.
`releaseTracking` invalidates queued work and releases AX references, process watches and
trees. The next enable checks trust and conflicts, starts a fresh worker and reuses
`startManagement` to discover windows and consume the snapshot. Pause remains independent.

`hotkeys.h` records failed Carbon registrations by slot for the active mode. A main-mode
key already in use leaves the other bindings active. Temporary modes require all their
configured keys. The status menu can retry failed slots without releasing working keys.
Panel and capture owners suspend retries while they own keyboard input.

Workspace notifications arrive on the main queue. Activation feeds both the pending
clipboard paste and window focus handling. A Space change stops capture and dismisses
the HUD before updating the active desktop. Sleep, screen lock and an inactive
user session each suspend the manager. It resumes and refreshes the environment
only after all three conditions clear. While suspended, the window manager skips
frame checks and observer retries. Resuming enumerates running apps and schedules
a fresh check of visible tiles. A wake also queues one desktop and environment refresh
one second after the final hold clears. A new hold, a newer refresh or quit invalidates it.

Locking cancels paste, closes the clipboard panel, stops recording and capture,
and dismisses the HUD. Unlock resets the clipboard baseline and refreshes desktop
and application tracking. This avoids replaying clipboard changes from a locked session.

Quit actions and termination notifications converge on guarded cleanup. SIGINT and
SIGTERM reach `stop` through main-queue dispatch sources. `finishSession` saves
desktop state before restoring frames and synchronizing preferences.

## Window state and recovery

`tiling/windows.c` keeps a managed window array and a set of native desktops.
Each desktop has its own active and previous workspace and workspace trees.
A workspace holds its root, screen and focus. A managed window tracks its AX
references, original frame, last frame and layout node ownership.

Follow an operation from `hotkeys.h` into the workspace or layout command,
then through layout execution and frame placement. AX calls can return before
the target app settles. The correction path checks actual frames and accounts
for app minimum sizes. Keep mutations serialized on the main queue.

On one display, [Scroll](src/tiling/layout/strip.h) can replace the tree placement pass.
The workspace owns the mode, offset and focus anchor. Each window carries its rank and width.
The session uses root and leaf variants of the same fixed-size record. An outstanding main-queue
frame callback reads current membership and the latest target. [Window controls](src/app/window_controls.h)
connect motion preferences and the [window map](src/app/scroll_map.h) to the tiling module.
Only the active strip installs a horizontal scroll monitor. Horizontal focus repeats can share
a single raise while retaining intermediate focus history. Focus-only steps reuse the prepared
viewport. A confirmed negative enhanced-UI result is reusable for the same PID within one
placement pass.

Master uses workspace mode 4 on one display. [Master](src/tiling/layout/master.h) assigns
independent ranks to managed windows. Rank one identifies the primary window. The workspace
owns a ratio for each orientation. Session roots store the current orientation and ratio in the
index and weight fields. Leaves store rank beside Scroll rank. When other splits have changed,
the desktop session dictionary also stores ratios by desktop ID and workspace name. Record size and older mode IDs stay
unchanged. Temporary nodes use the existing constraints and placement passes. Manual frames
saved when entering Master live only in the running manager.

Tree normalization takes the flattening policy from its caller. Window preparation
copies leaf visibility, recency and minimum sizes into the tree. The layout module
takes a read-only configuration and computes spans without AX calls. Only the final
pass receives a visitor that applies the resulting frames to managed windows.

Window discovery applies ordered rules before attaching new leaves. Restored session entries override discovery for matching windows. Focus history uses each window's existing recency counter, scoped to the active desktop and workspace.

`app/window_controls.h` owns a global left-mouse monitor and one nonactivating, click-through panel shared by the focus border and drop preview. Automatic tile gestures and manual edge drops share the monitor. Turning both features off removes it. The overlay belongs to automatic management. `tiling/layout/tile_drag.h` pairs AX movement notifications with pointer events, checks registration tokens after compaction and commits a drop as one history edit. Divider resizing in `tiling/tree.c` adjusts only the adjacent visible siblings.

Two forms of state serve different purposes.

- A normal exit saves the logical layout under `WorkspaceSessionV2`.
  `beginSession` accepts the older V1 fallback and clears consumed session keys.
- The recovery worker keeps original frames in memory, keyed by PID and window ID.
  The manager sends atomic records through a nonblocking pipe before moving windows.
  A full pipe rejects the move and triggers shutdown. Buffering records in the
  manager would lose them if the manager crashed before sending them.
  EOF reaches the worker even after a manager crash, so it can restore remaining
  records. A failed channel schedules manager shutdown on the main queue to avoid
  interrupting a scan or tree update midway.

## Capture worker

The manager requests initial screen recording access before suspending shortcuts.
If the request returns false, it leaves the system prompt alone. On subsequent attempts
the worker checks access and offers System Settings if needed.
The manager calls `capture_worker.h` to start `--capture`. The worker keeps its windows
hidden and defers mouse interception until all display images arrive.
The worker module owns the PID and saved styles. Its completion closes the reply
descriptor before handing control back to the manager to restore shortcuts.
Both recovery and capture use `shared/child.h` to observe process exit. If dispatch
cannot create an exit source, a background queue waits for the child instead.
Each child runs its own AppKit
loop so editor windows and capture resources share the worker's lifetime.

For capture, the manager writes saved styles to the child's stdin. The child
restores them before opening the editor and returns updated styles on stdout
at completion. Each direction uses a bounded atomic write. A termination request
wakes the main run loop so the worker can abort a modal alert or cancel an active capture.

Ordinary and scrolling captures copy PNGs directly to the pasteboard. The serial
scroll queue processes frames and encodes the final PNG. The main queue checks
the session generation before publishing results.

## Clipboard history

`clipboard.h` polls the pasteboard change count while recording is active.
A serial clipboard queue builds snapshots and the main queue accepts results
into the in-memory history. Each read retains its pasteboard through validation.
A generation change during a read triggers at most one immediate follow-up read
per poll. The worker writes image representations to unlinked temporary files
and computes SHA-256 digests. Immutable NSData objects own read-only mappings
until the last history, rollback or paste reference is released. Digest and
length checks avoid paging old image payloads into the manager during insertion.
The history tracks mapped image and in-memory payload budgets separately.

Clipboard History and Workspace Switcher share the OrbitPanel factory and search styling.
The clipboard panel owns its filter chips and preview state. Selection order and preview
navigation use item IDs so rebuilding the filtered list keeps them independent of row indices.
Combined text previews and paste share `clipGroupText` in `clipboard/paste_formats.h`.
The preview reads retained representations without writing to the pasteboard. It refreshes
on selection and separator changes using the existing marks generation.

Persistence defaults to seven days unless disabled or configured otherwise.
When enabled, `clipboard/history.h` retains immutable representations on the main queue
and sends them to a separate serial queue. `clipboard/History.swift` bridges to CryptoKit,
Security and SQLite. The bundle identifier scopes both the Keychain service and
`~/Library/Application Support/<bundle identifier>/Clipboard/history.sqlite`.
One transaction reconciles retained IDs and inserts the new encrypted row. The manager
drains this queue on quit. Restore checks the history generation before publishing
rows. Restored images retain lengths and digests for equality. Visible rows request
image data by random token and ignore results for removed or replaced entries.
Restored entries have no live pasteboard generation and cannot serve as rollback data.

The worker can also map a bounded PNG for outgoing paste. The original snapshot
stays separate for rollback.
A copy can contain several items with several
formats each. Paste restoration depends on completeness and continued ownership
of the pasteboard generation. Delayed paste also depends on the active application.

## Prompts and text expansion

The manager loads the channel's prompt store at startup. Prompt Manager and Text Expander
share its JSON, drafts, folders, resolver and lazy AppKit panel. An enabled alias adds a
sorted entry in `prompts/trigger.c`. Edits to trigger settings and removal of items invalidate
the index. Text edits and usage updates do not. No enabled aliases means no expansion tap.

`prompts/expansion.h` owns a main-run-loop listen-only tap and a focus observer for the
active app. The tap matches bounded suffixes and schedules work only on a hit. Activation,
focus, layout and incompatible input changes invalidate pending matches. Deferred work
checks Accessibility ranges before posting literal Unicode to the target PID. Verification
of the resulting text precedes cursor movement and undo. Lock clears the observer and
undo record. Scratchpad passes selected text through a manager callback.

## Voice Typing

The [language menu](src/voice/language_menu.h) persists one `VoiceLanguage` per channel.
Model checks and downloads run asynchronously in [Transcriber.swift](src/voice/Transcriber.swift).
A generation check discards stale selection callbacks. [Voice capture](src/voice/voice.h)
snapshots the language at session start and releases the previous recognizer on its
serial audio queue when switching. English and Hindi use on-device recognition.
Hinglish uses Apple's transliteration recognizer and can use network recognition.

## Tasks

The manager creates the [Tasks panel](src/tasks/panel.h) lazily. It shares OrbitPanel,
the menu’s selection snapshot and the existing Pomodoro timer. Voice Typing routes
transcripts to the focused task field. Closing cancels the file and directory dispatch
sources, releases the document and undo snapshot and restores shortcuts.
[The file module](src/tasks/todo.c) indexes original UTF-8 lines and sorts a separate
array of pointers. Writes validate the snapshot and use a same-directory exclusive
rename or swap. Archive publishes done.txt before removing completed lines.
Conflict drafts live in the channel’s task-drafts.plist, keyed by file path.
Recovery opens a new task against a fresh snapshot. Completion commits before
the short animation. Undo cancels the animation without waiting for it to finish.

## Scratchpad

The manager creates the panel on first use and retains it while hidden. The main
queue resets one 500 ms timer on each edit. Failed autosaves within the size limit
retry once after one second. Closing the panel, locking the session or
quitting flushes pending changes and removes event monitors. The storage module
replaces the note atomically. The status button shares its attributed title with
Pomodoro and reserves the rightmost segment for the note while visible.

## Native UI

`shared/native.h` wraps Objective-C runtime calls. Match the return and argument
types to the selector, especially for structures. `shared/ui.h` supplies the
adaptive glass, labels, dividers and transitions used across native surfaces.
Keep view construction in feature code and reuse shared styling primitives.

`app/workspace_switcher.h` shares keyboard suspension, dismissal observers and focus restoration
with the independent `app/layout_picker.h` panel. Only one panel is visible. The picker holds
a workspace index, an uncommitted choice and a Master orientation preview. The strip engine owns the persisted mode and only
lays out the current workspace when applying a change. Manual uses workspace mode 3.
The placement pass skips automatic writes for Manual or global pause and preserves the tree.
Snapping shortcuts are registered in main mode independently of layout and pause. Snapped tiles retain their tree slots until automatic placement resumes for them.

`status_menu.h` connects menu actions to feature owners. Pomodoro's deadline
and timer live in `pomodoro.h`. Its popover and menu bar display consume the
same countdown, so a workspace indicator refresh need not advance the clock.

See the [test map](tests/AGENTS.md) for fixture boundaries and desktop effects.

## Release updates

The shared channel header selects product strings, install destination and note directory.
Each channel has separate configuration, preferences, notes and permission identity.
Local disables installation, login registration and updates. `scripts/local.py` stages and signs
a rebuild before stopping the checkout’s Local process. The Developer menu in `app/local_menu.h` starts Make in the checkout
and reads build and watcher locks when the submenu opens. `scripts/local.py` owns both locks,
the last failure marker and watcher shutdown. Menu builds reuse the Local signing identity
recorded in the bundle. A menu watcher follows the replacement manager across restarts
and exits after five seconds without a manager.
Opening the other channel when the lock is busy offers a normal termination request,
then retries the same exclusive lock. Cancellation leaves the manager alone.
Local can reopen an installed Stable copy after exiting.

Only Stable releases link the bundled Sparkle framework. The manager owns one updater controller
in `status_menu.h`. Workers and onboarding never start it. Sparkle checks the stable feed daily, validates the signed feed and archive and requests user approval to install.
Normal AppKit termination triggers Orbit's existing session and worker cleanup.
The signing Mac holds the stable key. See the
[release guide](docs/development.md#publishing-a-release).
