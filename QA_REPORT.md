# Single-display Scroll QA

22 December 2026 · macOS 27.3 · Apple M2 Pro

**Partial verification.** The final tiling and AppKit overview suites passed.
The locked desktop blocked the final live AX comparison. Physical gestures,
full-desktop visual matching and the first-movement goal remain open. See
[measurements and reproduction](PERFORMANCE.md#scroll-layout-measurements)
for the baseline, rejected timing experiment and final isolated comparisons.

## What changed

- Scroll focus steps reuse the prepared viewport. Fullscreen changes still take
  the regular layout path. No changes to shortcut definitions, display routing,
  placement policy, materials or animation durations.
- A single placement pass can reuse an app’s false or unsupported enhanced-UI
  result. The cache is cleared before presentation. A transient AX error does
  not suppress the next read.
- The keyboard handler consumes up to eight consecutive presses of the same
  single-command horizontal focus binding. It stops before the next different
  event. Intermediate selections update focus history. Only the final selection
  needs a raise. Gesture deltas continue to share one pending frame callback.
- Map views follow registration tokens. Closing windows releases excess views.
  Unchanged icons avoid frame and alpha setters. Repeated navigation uses the
  existing focus animation key.
- An experiment that moved placement ahead of AX focus made frame spacing worse.
  It was removed. The final implementation raises the selected window before
  placing the strip.

## Functional coverage

| Check | Evidence | Outcome |
|---|---|---|
| Creation and close | Model inserts after the previous focus and checks neighboring edges after removal | Passed, simulated |
| Width presets | 33%, 50%, 60%, 75%, 100% in Smart and Center for 1, 3, 5, 10, 20 and 50 windows | Passed, simulated |
| Direction changes | 1,000 requests per matrix case, 66,000 per revision including Off | Final selection and visibility assertions passed, simulated |
| Animation cancellation | 1,000 alternating requests with the motion callback enabled and one pending callback, then forced Reduce Motion | Passed, simulated. Does not establish physical frame pacing |
| Keyboard repetition | Synthetic Carbon events verify the eight-press bound and preservation of the next direction. Model verifies the boundary and focus history | Passed |
| Panning | 100 synthetic one-point deltas applied in one tick | Passed. No physical trackpad input |
| Resizing | Simulated edge drag, keyboard increment and minimum width above the requested preset | Passed |
| Reordering | Directional move, map token reorder and icon view identity after swaps | Passed. Physical drag and drop unverified |
| Switching | Leave and return to a workspace with a nonzero offset, verify focus and position | Passed, simulated |
| Persistence | Replay saved mode, rank, width, offset and focus with reversed discovery and changed process identities | Passed, simulated |
| Restoration | Return to Off and compare the original frame, count attached leaves after each scale case, run nested session tests | Passed. Live restart and arbitrary nested Scroll round trips unverified |
| Ordinary tiling | Sanitized geometry and model suites, 10,000 randomized tree operations, switching, correction, focus and restore cases | Passed |
| Multiple displays | Synthetic change from one display to two disables Scroll and ignores Scroll commands. Returning to one restores it | Passed in model. No physical monitor changes |
| AppKit controls | Switcher keyboard and button cycle, focused index, off-screen alpha, reordered frames, one-window hiding and timed dismissal | Passed |
| AX cache | Same-PID resize uses one negative read. Simulated transient failures retry. Identical layout suppresses writes | Passed |

The existing Orbit Local watcher rebuilt the app. The signed Local binary was
newer than the last production edit. The audit used isolated test processes.
The overview harness substitutes global shortcut registration. Its intentional
unavailable-shortcut diagnostics appeared during the passing suite.

## Live applications and limitations

The pre-change disposable AppKit fixture completed 1,000 requests for every
window count in Off, Smart and Center with animations disabled. Three-window
Center also completed 60 animated steps with an AX frame assertion per step.
The live workload varies focus across existing fixture windows. It does not
exercise every width, lifecycle action or combination of frameworks.

During the second matrix the 10-window Center run recorded anomalous sizing
activity. The 20- and 50-window startup frame checks failed. The two abandoned
fixture processes were identified by executable and arguments and terminated.
The latency launcher now avoids unused initial frame reads and reports missing
AX registrations. The last retry registered 0 of 3 windows. The session reported
a locked screen despite Accessibility trust.

The dedicated AppKit, SwiftUI, WebKit, Electron 38.7.2 and Qt Chromium
140.0.7339.264 fixtures launched. All five failed the prerequisite check for
three tagged AX windows in the locked session. No framework-specific interaction
results are claimed. A full browser user session, a mixed-application workspace,
physical key repeat, hardware swipes and live title hover remain unverified.

## Visual inspection

Compared the supplied reference with AppKit view captures from Aqua and Dark
Aqua. Both showed a single rounded capsule, five evenly spaced icons, a small
underline centered below the third icon, dim outer icons and no individual
backgrounds, labels or heavy border. The underline rendered dark on light
and light on dark. The fixture repeats the executable icon. It cannot show how
different application icon silhouettes or long titles read together.

The window map uses the shared popover material, the Toolbar’s 44-point height
and radius 22, and the existing native focus reveal. Tests checked 40% opacity
for the outer icons, focus selection, reordered hit geometry, dismissal after
1.25 seconds and immediate hiding below two windows. The profile exercised up
to 50 slots without evaluating visual legibility at that density.

The host reported no Screen Recording access. The images in
`build/audit/light.png` and `build/audit/dark.png` are cached AppKit views.
They exclude the desktop and live blur. Actual desktop screenshots, backdrop
contrast, bottom placement relative to the Dock, partial real-app clipping,
physical hover and press feedback, VoiceOver, Increase Contrast, Reduce
Transparency and the system Reduce Motion setting remain unverified.

## Memory and idle work

The first capture leak run found one 64-byte autorelease pool in the fixture’s
early return. Draining it removed the finding. The repeated map test performed
1,000 selection changes, checked five icon views plus one indicator, checked at
most one indicator animation key, shrank to two windows and then one, and
verified surplus view references cleared. The final macOS leaks scan reported
zero leaked bytes. Its restricted-process warning limits inspection. This is
evidence for the map fixture only.

The live experiment had no pending animation or map timeout after dismissal.
The map monitor is retained during active Scroll for new input. The hidden
panel and current icon views can remain cached. No production polling loop was
added. A long live soak, a full manager AX reference audit, a display-level
dropped-frame count and final locked-versus-unlocked CPU comparisons remain open.

## Repeat the checks

Run the foreground workloads serially on an unlocked Mac. The live fixtures
can change focus. The framework runner uses disposable profiles and requires
the optional [framework fixtures](tests/integration/frameworks/README.md).
The capture flag changes appearance only in the test process.

```sh
make -s tiling-test
make -s overview-test
ORBIT_MAP_CAPTURE=1 ORBIT_MAP_APPEARANCE=NSAppearanceNameAqua build/overview-test
ORBIT_MAP_CAPTURE=1 ORBIT_MAP_APPEARANCE=NSAppearanceNameDarkAqua build/overview-test
ORBIT_MAP_CAPTURE=1 leaks --atExit -- build/overview-test
ORBIT_SCROLL_FRAMEWORK=1 make -s framework-test FRAMEWORKS="appkit swiftui webkit electron chromium"
```

Each native capture replaces `build/scroll-map.png`. Save it separately before
running another appearance. The timing commands are in [Performance](PERFORMANCE.md#reproduction).
