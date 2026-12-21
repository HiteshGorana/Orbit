# Text Expander measurements

Measured on 21 December 2026 on an Apple silicon Mac, Darwin 27.3.0. The fixtures use
the repository's optimized C flags. The baseline in each comparison is the same
process before enabling the feature. These runs do not establish a regression bound
for the rest of the shipping manager.

## Idle cost with the shared library

`make -s expander-profile` runs an AppKit harness with a private pasteboard and
temporary home. It samples physical footprint with `proc_pid_rusage` and process CPU
time over two seconds after a half-second settling period. The second sample includes
1,000 generated short entries, the trigger index and an installed event tap. The
snippet panel stays uninitialized. The entries have a synthetic application scope.

| State | Physical bytes | Process CPU in 2 s | Mean share of one core |
| --- | ---: | ---: | ---: |
| Before loading snippets | 6,324,752 | 1.225 ms | 0.0613% |
| After enabling 1,000 snippets | 7,422,504 | 0.350 ms | 0.0175% |

The difference was **1,097,752 bytes (1.05 MiB)**, below the 2 MB target in this
harness. Both CPU samples are close to zero. The shorter CPU time in the second
sample is within run-to-run noise. This excludes disk loading, UI creation and peak memory.

## Matching cost

`make -s expander-bench` runs a new process for each scale. Each run times 90,000
individual calls across 10,000 nine-character triggers with a common prefix, mixed
case and a deterministic stride across the index. The zero row measures the clock
and branch without calling the matcher. Times include measurement overhead.
The last two scales exercise the index independently of the 1,024-entry UI limit.

| Triggers | Footprint before → after (bytes) | CPU in 0.5 s idle | p50 ns | p95 ns | p99 ns |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1,163,600 → 1,163,600 | 9 µs | 0 | 42 | 42 |
| 100 | 1,163,600 → 1,179,984 | 12 µs | 42 | 84 | 84 |
| 1,000 | 1,163,600 → 1,311,056 | 10 µs | 83 | 125 | 125 |
| 10,000 | 1,163,600 → 1,950,032 | 10 µs | 125 | 208 | 333 |
| 100,000 | 1,163,600 → 9,634,128 | 14 µs | 125 | 416 | 667 |

All scales recorded zero direct malloc, calloc, realloc or free calls in matching
and zero net change in live malloc blocks. Compilation, deferred dispatch, variable
resolution, Accessibility and insertion are outside this interval. The highest
p99 was **0.667 µs** against a 100 µs matcher target. Repeated-character worst cases
and physical keyboard event delivery were not timed.

## Replacement and compatibility

The foreground probe starts with `:orbitprobe` in a disposable focused editor.
It feeds simulated Unicode key events to the character handler, bypassing the
hardware-source filter. A click and a focus detach/reattach each cancel a pending
hit. It then measures ten replacements from the last simulated character through
live Accessibility verification and cursor placement request. Each cycle checks the
multiline Unicode result and cursor, then restores the trigger through Orbit's undo.
The Chromium fixtures force renderer accessibility. Their selection and verification
delays include one-shot waits for the renderer. The previous app had no automatic
replacement path to time.

| Fixture | Verified cycles | Median | Range |
| --- | ---: | ---: | ---: |
| AppKit NSTextView | 10/10 | 34.88 ms | 29.03–56.66 ms |
| Electron 38.7.2 textarea | 10/10 | 90.85 ms | 90.19–98.57 ms |
| Google Chrome textarea | 10/10 | 92.99 ms | 88.67–104.80 ms |
| Terminal.app | No editable AX target | — | — |
| Visual Studio Code | Unavailable on this Mac | — | — |

Run `build/expander-profile --probe PID` only with a disposable fixture containing
the exact test string and caret at its end. The probe takes focus. The native
fixture uses a plain NSTextView. The browser fixtures use a local autofocus textarea
and fresh profiles. These results cover the tested fields, not arbitrary rich editors,
Monaco, a physical keyboard, IME composition or secure input. Terminal was left unchanged.

## Panel review

`make -s prompts-ui-test PROMPT_UI_ARGS="--capture build/snippet-ui"` uses a
temporary home, private pasteboard, substituted hotkeys and simulated panel actions.
The captures use Prompt Manager's glass and list, Clipboard text helpers and the
Switcher badge helper. Review covered the empty library, populated list with overflow,
selection, right-aligned aliases, preview, editor, advanced controls, conflict feedback
and named input in light or dark appearance. The harness also exercised search,
folders, draft restore, duplication, deletion and Clipboard handoff. It does not
verify live pointer presses, VoiceOver, contrast settings, reduced transparency or
motion, different backgrounds, Scratchpad selection or physical keyboard navigation.
