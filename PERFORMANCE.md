# Orbit 0.1.22 measurements

23 December 2026 · Apple M2 Pro · macOS 27.3 (26C62) · one display

CPU and memory were sampled from the running Stable app. Its executable matched
the universal [v0.1.22 release](https://github.com/HiteshGorana/Orbit/releases/tag/v0.1.22)
byte for byte. The two component benchmarks used the same source revision
(`af1edc0`) with the Makefile’s native C17 `-O2` flags. These are single-machine
observations. Background work, window counts and other apps can change the results.

## Idle CPU and memory

| Manager and recovery worker combined | Result |
| --- | ---: |
| Average CPU over 602.14 seconds | 0.2846% of one core |
| Highest one-second interval | 21.8423% |
| Intervals at or above 0.2% | 83 of 600 |
| Median physical footprint | 35.25 MiB |
| Highest sampled physical footprint | 36.86 MiB |

The mean exceeded the idle harness’s 0.2% threshold. This was a live session
without deliberate Orbit input or concurrent foreground benchmarks. The session
was not locked down and the cause of the spike was not traced. The three-second
[older baseline](#live-baseline-and-rejected-timing-experiment) used a different
workload and cannot establish a regression.

To repeat, use a temporary copy of [the idle sampler](tests/performance/idle.c).
Change the loop from 60 to 600 one-second intervals and record
`usage.ri_phys_footprint` for each PID inside `cpu()` after the identity check.
Compile with `clang -O2 -std=c17` and pass the manager PID followed by its
`--recovery-worker` child PID. Leave the desktop idle. The sampler divides the
change in combined user and system CPU time by measured elapsed time. Sum
the two physical footprints at each reading, including the initial one, then
take the median and maximum of 601 sums in MiB. These are sampled values,
not peak RSS or a measure of unique shared pages.

## Startup, resize and clipboard search

| Timed operation | Samples | p50 | p95 |
| --- | ---: | ---: | ---: |
| Stable menu startup check, including process exit | 20 | 94.38 ms | 98.13 ms |
| Tiling resize and Accessibility frame read | 300 | 2.880 ms | 6.268 ms |
| Master resize and Accessibility frame read | 300 | 2.549 ms | 5.986 ms |
| Filter 1,000 clipboard text entries | 100 | 0.946 ms | 1.078 ms |

Each row uses nearest-rank percentiles from its own sorted wall times. Run the
workloads separately on an unlocked display.

- **Startup scope.** Run the release executable with `--check-menu` in a fresh
  process 23 times, reusing one temporary `HOME`. Time each call from before
  Python’s `subprocess.check_output` until return with `time.perf_counter_ns()`.
  Require a successful menu update and discard three warmups. This exercises
  configuration, AppKit, menu creation and exit. It skips onboarding, recovery,
  global hotkeys and window discovery. Full launch to a usable manager remains
  unmeasured because the running manager stayed active.
- **Resize.** Use the [latency fixture](tests/performance/latency.c) with
  `ORBIT_MASTER_REVIEW=1 make -s latency`. It requires Accessibility and uses
  four disposable AppKit windows. For this run a temporary copy called
  `restore()` and exited after the two timed passes, before screen capture and
  drag checks. The stock target also captures the display. Each layout gets
  20 warmups and 300 alternating 12-point adjustments. Timing starts at command
  dispatch and ends after verifying the focused window’s width through
  Accessibility. It excludes keyboard delivery and compositor presentation.
  Neither pass uses the **180 ms scrolling animation**. See the separate
  [scroll profile](#scroll-layout-measurements) for command handling and animated
  completion. Animation duration cannot be subtracted to infer processing time.
- **Search.** The first stage of `make -s clipboard-bench` runs
  [measureSearch](tests/clipboard/clipboard.c). A temporary copy returned
  immediately after that stage with `--measure`. It cycles through five queries
  (`meeting`, `notes`, `999`, `missing`, `checklist 2`) 20 times over synthetic
  Notes entries. Only `clipRebuildFilter(0)` is timed. This excludes input,
  panel drawing, persistence and image decoding. No personal clipboard data
  enters the measurement.

# Scroll layout measurements

22 December 2026 · Apple M2 Pro · macOS 27.3 (26C62) · one display

**The 180 ms animation dominates completion time.** With three disposable AppKit
windows, Center completed at a median of 181.13 ms with animation and 4.89 ms with
motion disabled. This leaves a separate responsiveness issue. The baseline handler
alone took 21.39 ms at the median in the animated profile.

**Final evidence** covers the isolated Window Map and the simulated layout matrix.
The Mac locked during the second live matrix. The live comparison below includes a
rejected experiment. It cannot establish final production latency, CPU or memory.
See [QA findings](QA_REPORT.md) for the remaining checks.

## Window Map and layout after optimization

Native AppKit fixture, 1,000 calls per cell. Times include view updates, animation
submission and autorelease pool churn. They exclude compositor presentation. A
single process supplies distinct window tokens and repeated application icons.
The one-window case hides the map. Each changed run alternates focus between the
first two slots.

| Windows | Changed before, µs | Changed final, µs | Unchanged before, µs | Unchanged final, µs |
|---:|---:|---:|---:|---:|
| 1 | 0.164 | 0.147 | 0.173 | 0.151 |
| 3 | 56.445 | 52.277 | 0.174 | 0.172 |
| 5 | 38.800 | 31.345 | 0.130 | 0.127 |
| 10 | 39.735 | 30.741 | 0.135 | 0.137 |
| 20 | 44.580 | 30.888 | 0.135 | 0.145 |
| 50 | 58.793 | 30.996 | 0.165 | 0.158 |

At 50 icons, changed calls cost 47.3% less. At five icons the reduction was 19.2%.
Unchanged calls were already below 0.2 µs. The map keeps image views with their
registration tokens during reordering, updates affected properties and releases
surplus views on shrink. The final 50-icon run held 11.766 MiB of physical
footprint across 1,000 changes, versus 11.672 MiB for the original fixture.
These are separate process samples and include AppKit.

### Simulated navigation

The sanitizer model uses a 1,000 × 800 point display, six-point gaps, simulated
AX writes and no animation. Its read mock can fall through to AX on synthetic
application identifiers. Results include that cost. Each of 66 cases makes 1,000
directional requests, including reversals and runs in one direction. Single-window
requests exercise the boundary. Smart and Center means cover 33%, 50%, 60%, 75%
and 100% separately. Off runs once per count. All 66 write totals matched.

| Windows | Off before → final, µs/request | Smart before → final | Center before → final |
|---:|---:|---:|---:|
| 1 | 1.62 → 1.03 | 1.13 → 0.78 | 1.06 → 0.77 |
| 3 | 1.53 → 1.17 | 81.35 → 78.49 | 123.82 → 106.55 |
| 5 | 1.40 → 1.29 | 102.63 → 88.45 | 140.44 → 121.14 |
| 10 | 1.75 → 1.61 | 110.25 → 95.12 | 151.98 → 131.10 |
| 20 | 2.46 → 2.28 | 114.54 → 99.72 | 154.73 → 137.15 |
| 50 | 4.18 → 4.12 | 109.23 → 103.70 | 147.72 → 140.07 |

These single-run timings are directional. Background load, session state and
sanitizers affect them. Off is an unchanged control. A focused step reuses the
prepared viewport and bypasses normal tree preparation when possible. Fullscreen
transitions retain the usual layout path. A no-change three-window strip pass with
the map disconnected measured 0.071 µs before and 0.046 µs in the experimental
build. This is a fast-path measurement. No isolated cold-layout timing was taken.

## Live baseline and rejected timing experiment

The first run used the unmodified checkout before production edits. The experiment
moved initial strip placement ahead of raising the app and sampled the first
animation interval early. It also included the retained AX and map optimizations.
The experiment produced more long intervals. The final implementation retains
the original raise order, easing and 180 ms duration.

| Three-window Center, 60 steps | Supplied | Reproduced baseline | Experiment |
|---|---:|---:|---:|
| Completion p50, ms | 181.61 | 181.96 | 182.29 |
| Completion p95, ms | 184.69 | 186.07 | 185.38 |
| Completion p99, ms | 189.05 | 187.28 | 186.63 |
| Handler p50 / p95 / p99, ms | — | 19.59 / 27.41 / 29.91 | 20.02 / 27.11 / 42.45 |
| Active CPU, one core | 4.8% | 5.7% | 5.9% |
| Idle CPU, three seconds | 0.048% | 0.007% | 0.005% |
| Peak RSS, MiB | 37.22 | 36.89 | 36.95 |

The short idle samples are near the measurement floor. Neither CPU improvement
nor an RSS reduction is established. Both runs included a burst of 12 reversals
and checked that the pending frame and dismissal state cleared.

### Instrumented runs

Separate 60-step runs, alternating two adjacent windows. Values are p50 / p95 /
p99 in ms. The queue starts with an in-process main-queue submission. Completion
includes an AX read verifying the selected frame is centered. Physical input,
Carbon delivery and display scanout were outside the timing boundary.

| Stage | Baseline, motion | Baseline, no motion | Experiment, motion | Experiment, no motion |
|---|---|---|---|---|
| Queue | 0.019 / 0.042 / 0.067 | 0.019 / 0.047 / 0.116 | 0.022 / 0.036 / 0.117 | 0.021 / 0.071 / 0.190 |
| Handler | 21.39 / 26.78 / 29.56 | 4.80 / 12.11 / 16.20 | 22.58 / 27.70 / 28.48 | 4.10 / 14.15 / 20.74 |
| First observed bounds change | 27.15 / 44.21 / 50.43 | Incomplete | 25.48 / 31.57 / 34.87 | Incomplete |
| Centered AX frame | 181.13 / 185.80 / 188.39 | 4.89 / 12.20 / 23.04 | 181.65 / 185.52 / 186.59 | 4.36 / 14.60 / 21.17 |
| Map callback spacing | 16.63 / 20.12 / 21.73 | — | 16.86 / 23.22 / 27.80 | — |

The initial probe checked a fixture window’s WindowServer bounds at map callbacks.
It observed motion on 60/60 animated steps but only 11/60 and 5/60 immediate
steps. A callback can arrive before WindowServer updates. The recorded detection
time is an upper bound on a bounds change. The below-16 ms target remains
unverified. The revised harness samples independently on a worker at approximately
1 ms intervals up to 250 ms. The locked session prevented rerunning that probe.

Of the animated callback intervals, 1/680 exceeded 25 ms before and 19/699 during
the experiment. Neither had an interval above 50 ms. These intervals include
main-thread AX blocking and can include unrelated layout callbacks. Actual dropped
display frames and an independent main-thread stall trace remain unmeasured.

| Animated profile, 60 steps | Baseline | Experiment |
|---|---:|---:|
| All instrumented AX attribute reads | 2,525 | 1,190 |
| Enhanced-UI reads | 2,037 | 701 |
| Position writes | 2,037 | 2,103 |
| Size writes | 0 | 0 |
| Direct manager heap allocations counted | 0 | 0 |
| Enhanced-UI read time, ms/step | 13.97 | 4.73 |
| Position write time, ms/step | 21.11 | 25.08 |
| Frontmost write, raise action and main write, ms/step | 12.51 | 15.78 |
| Map callback body, ms/step | 0.927 | 0.794 |

AX totals span the animation and include multiple callbacks. They overlap elapsed
completion time. Reads include verification. The manager now shares a confirmed
false or unsupported enhanced-UI answer across writes for the same PID during one
strip pass. Positive values and transient errors are checked again. Counts for
direct malloc, calloc and realloc exclude framework and dispatch allocations.
Position writes and synchronous focus operations still dominate measured work.

### Physical footprint and retention

Manager-only physical footprint from proc_pid_rusage, in MiB. Two consecutive
1,000-command runs with motion disabled followed the timing and map profiles.
Each burst drained autorelease pools and serviced the run loop every 20 commands.
The active sample was taken at the end of the burst. Dismissal was sampled 1.6 s
later. Initial and warmed samples include different amounts of framework setup.

| State | Baseline | Experiment |
|---|---:|---:|
| Off | 11.141 | 11.329 |
| Center enabled | 11.845 | 12.110 |
| Warm, before burst 1 | 12.313 | 12.532 |
| Active 1 | 12.407 | 12.657 |
| Dismissed 1 | 12.485 | 12.610 |
| Active 2 | 12.548 | 12.626 |
| Dismissed 2 | 12.548 | 12.657 |

Retained deltas after the first 1,000 operations were +0.172 and +0.078 MiB.
After the next 1,000 they were +0.063 and +0.047 MiB. Frame and map callbacks
were idle at both sample points. Small positive deltas warrant a longer soak.
These runs cannot establish a flat long-term footprint.

### Live window counts

Each cell covers 1,000 direct requests with motion disabled. Smart and Center use
60% widths. Times are handler p50 / p95 / p99 in ms. A one-window step has no
neighbor. The second run stopped producing reliable data when the screen locked.
The 10-window Center row showed 2,601 unexpected size writes and is excluded.
No live post-change 20- or 50-window result is claimed.

| Windows | Mode | Baseline | Experiment |
|---:|---|---|---|
| 1 | Off | 0.241 / 0.648 / 1.759 | 0.055 / 0.359 / 1.865 |
| 1 | Smart | 0.001 / 0.004 / 0.008 | 0.001 / 0.002 / 0.006 |
| 1 | Center | 0.001 / 0.003 / 0.007 | 0.001 / 0.003 / 0.006 |
| 3 | Off | 1.442 / 5.800 / 6.903 | 1.502 / 5.741 / 6.849 |
| 3 | Smart | 2.357 / 7.068 / 7.775 | 2.461 / 7.431 / 9.462 |
| 3 | Center | 2.581 / 7.574 / 8.382 | 2.603 / 7.630 / 9.057 |
| 5 | Off | 1.489 / 6.245 / 7.757 | 1.714 / 6.848 / 11.676 |
| 5 | Smart | 2.973 / 7.950 / 11.804 | 2.796 / 7.983 / 10.362 |
| 5 | Center | 4.509 / 8.413 / 13.160 | 3.462 / 8.125 / 9.841 |
| 10 | Off | 1.598 / 7.713 / 10.356 | 1.657 / 7.347 / 8.831 |
| 10 | Smart | 4.609 / 9.125 / 14.579 | 4.251 / 8.801 / 13.833 |
| 10 | Center | 5.528 / 12.345 / 15.133 | — |
| 20 | Off | 1.633 / 9.056 / 15.350 | — |
| 20 | Smart | 8.555 / 23.360 / 30.969 | — |
| 20 | Center | 9.132 / 24.019 / 30.849 | — |
| 50 | Off | 2.069 / 19.019 / 31.341 | — |
| 50 | Smart | 13.280 / 37.536 / 47.142 | — |
| 50 | Center | 14.706 / 37.254 / 49.782 | — |

## Reproduction

Use one unlocked display with Accessibility enabled. Run from the repository
root, one foreground workload at a time. Keep the same machine, display,
appearance and load for each run. The pre-edit source was an uncommitted checkout.
The changed production files were copied under `build/audit` before editing.
These local snapshots and logs are disposable. Retain the profiling fixtures when
comparing production revisions. The independent bounds probe replaces the
initial callback-based probe, so those detection times require a fresh pair.

```sh
ORBIT_SCROLL_LATENCY=1 make -s latency
ORBIT_SCROLL_LATENCY=1 ORBIT_SCROLL_PROFILE=1 make -s latency
for count in 1 3 5 10 20 50; do
  ORBIT_SCROLL_LATENCY=1 ORBIT_SCROLL_WINDOWS=$count build/latency
done
ORBIT_SCROLL_SCALE=1 make -s tiling-test
ORBIT_MAP_PROFILE=1 make -s overview-test
```

The regular timing run samples CPU and RSS. The profile run adds instrumentation
and a forced no-motion pass. For the motion-on comparison, turn off Reduce Motion
before launching the fixture and check the printed motion flag. No system setting
is changed by the harness.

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
