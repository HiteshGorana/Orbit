# Framework checks on macOS

Run from the repository root in a graphical session with Accessibility permission.
The fixtures may take keyboard focus. Run only one suite at a time.

- `make framework-test` uses the macOS SDK, Swift and Python 3 for AppKit
  (NSTextView), SwiftUI (NSHostingView) and WebKit (WKWebView).
- For Electron, extract a verified development distribution under
  `build/frameworks/electron/`. Use a dedicated copy with the boolean
  `LSUIElement` set to true in its Info.plist. Leave installed apps alone.
  Run `make framework-test FRAMEWORKS=electron`.
- For Qt, create a Python virtual environment at `build/frameworks/qt` and install
  PySide6 with Qt WebEngine in that environment. Run
  `make framework-test FRAMEWORKS="qt chromium"`. These fixtures use QTextEdit
  and QWebEngineView respectively.

The launcher gives each fixture a random title. The test manager checks the
parent PID, accessory policy and all three AX window titles before registration.
It uses the repository's latency configuration and calls Orbit commands directly.
The launcher stops only the fixture it created. No installed browser profile,
global shortcuts or production manager are needed.

Each exercise alternates 50 width changes of 12 points and makes 20 directional
focus changes. It checks the selected window, AX focused application and AX
focused window, switches to an empty workspace and back, toggles Orbit
fullscreen on tiles and floats, and checks a manual floating resize. Settled
frames are checked with AX and WindowServer. Parked windows need only reach the
expected x coordinate. Each fixture requests a one-point width and then a one-point height in
separate splits. The checks require matching AX and WindowServer frames,
no intersections, no extra writes when shrinking at the limit, and restoration
of the balanced tile. The width test also checks direct heap calls across 100
blocked resizes.

The test manager receives SIGKILL with all three windows parked. A fresh
observer compares the surviving windows' AX frames by ID with their original
rectangles. A second manager exercises application termination with a floating
window and parked tiles. The launcher waits for the fixture to exit. The check
reports whether NSWorkspace delivered a termination notification before testing
the cleanup of observers, window records, focus references and tree endpoints.
The harness never invokes cleanup on behalf of the manager.

## Regular app lifecycle

Run `make lifecycle-test` in the same graphical session. The AppKit fixture
launches as an accessory to avoid attracting a running manager, then switches
to regular policy before creating its windows. The test checks that policy,
the parent PID and all three random titles before calling the production
registration path. The launcher starts each replacement while the test
manager still has the previous exit queued. It kills the final fixture with
SIGKILL.

The first exit precedes registration of the diagnostic NSWorkspace listener.
The test also removes one destruction subscription before a real close,
triggers discovery through the activation path and replays duplicate events.
For simulated PID reuse it changes the stored start time and delivers events
from the retained old observer against the new windows. It checks tile links
and indices, focus history, AX reference counts and the messages written to
a pipe in place of the recovery worker. The separate framework crash test
checks real restoration.

Before the fix, a rescan retained three windows after a close even though AX
returned an invalid element. With no termination listener, the next launch
left two watches and six windows. The initial fixed run saw all three regular
termination notices with a diagnostic listener installed from startup.
The final run deliberately missed the first exit, observed the other two and
passed cleanup for all three. Injecting an empty list while all three AX
windows were valid preserved all three records.

The six accessory fixtures all passed automatic cleanup and recovery by ID
without an observed workspace termination notice. In the combined run,
Qt Widgets and Qt WebEngine (PySide6 6.12.1, Chromium 140.0.7339.264) each
failed one frontmost-app check. Orbit selection, AX focused window and main
window all matched. Both isolated repeats passed. AppKit, hosted SwiftUI,
WebKit and Electron 45.7.0 (Chromium 156.0.8078.129) passed on the first run.
Standalone browsers and natural PID reuse were outside this test.

## Results on Apple M2 Pro, macOS 27.2.1

The combined run used Orbit sources at `50db81d` with this harness. The
optional runtimes were Electron 45.7.0 (Chromium 156.0.8078.129) and
PySide6 6.12.1 (Qt WebEngine Chromium 140.0.7339.264). The Chromium row
measures Qt's macOS window and AX integration with embedded Chromium.
Electron uses its own window implementation.

Recorded AX calls include fixture validation and verification
reads. The table gives p50/p95/p99 milliseconds per individual AX operation,
with 150 size writes, 20 raises and 100 position writes per fixture. The
CSV uses microseconds. These single-run measurements include a failed
Chromium exercise up to its last completed phase. With only 20 raises,
p99 is the maximum. The results cannot establish a framework ranking.

| Fixture | AXSize during resize | AXRaise during focus | AXPosition during resize |
|---|---|---|---|
| appkit | 3.98/8.35/12.45 | 4.69/7.74/9.67 | 3.01/6.32/9.84 |
| swiftui | 3.04/8.06/10.65 | 3.94/4.65/8.61 | 2.84/5.24/5.90 |
| webkit | 1.61/4.03/5.19 | 3.80/5.94/6.25 | 1.07/3.01/3.55 |
| electron | 1.99/9.14/12.44 | 4.51/5.78/6.46 | 2.56/8.53/10.02 |
| qt | 5.31/8.60/10.71 | 10.98/17.44/36.79 | 0.57/4.44/6.01 |
| chromium | 6.95/18.14/21.56 | 11.45/17.83/19.31 | 5.50/12.00/14.03 |

AppKit, SwiftUI, WebKit, Electron and Qt Widgets passed geometry, all 22
focus checks, workspace switching, floating and tiled fullscreen, minimum
width, rebalance and recovery. Qt Widgets had the longest sampled raise
at 36.79 ms. Qt WebEngine had the highest resize p99 for both size and
position. The initial transparent-input flag on Qt windows prevented
keyboard focus. Ignoring mouse events at the NSWindow level instead
restored it. SwiftUI needed a minimum on the hosted view itself. One
earlier Electron frontmost check failed and did not recur in three runs.

During the combined Qt WebEngine run, nine checks found the expected
window selected, focused within the fixture and marked main, but the
system focused-application check failed. A subsequent frame check failed
before completion. The harness did not capture the underlying AX error.
Both immediate isolated repeats passed all 22 focus checks, geometry,
minimum width and restoration of three frames after SIGKILL. AXSize p99
remained high at 25.04 and 24.01 ms. No repeatable Orbit focus or frame
failure was established.

All six fixtures enforced a 240-point width on a one-point request.
That baseline retained the one-point target, allowing overlap until rebalance.

**Historical termination limitation.** None of the accessory fixtures produced an
observed workspace termination notification within the test window.
Electron had already lost all window records. Each other provider retained
three records. After the launcher confirmed process exit, the test invoked
`forget(pid)` explicitly. All cleanup checks passed. This verifies cleanup
when called, leaving automatic termination handling for regular apps unverified.
Production skips accessory apps. No production change was made.

Standalone Chrome and Chromium, Safari, third-party Electron applications,
pure SwiftUI WindowGroup lifecycle, native macOS fullscreen Spaces, modal
dialogs and mixed-provider focus transitions remain untested. Launching
regular apps could cause the existing manager to retile the user's desktop.

## Minimum-size regression run

All six three-window fixtures settled at 240 points wide after a one-point
request. Each discovery took two layouts, four position writes and six
size writes including the confirmation retry. Each had zero settled overlap.
The separate one-point height request settled at 160 points for AppKit,
hosted SwiftUI, WebKit and Electron 45.7.0 (Chromium 156.0.8078.129).
Qt Widgets and Qt WebEngine (PySide6 6.12.1, embedded Chromium
140.0.7339.264) both settled at 192 points. The tests check outer frames.

All six passed focus, blocked-resize write suppression, rebalance, floating,
and crash restoration by ID. None delivered a workspace termination notice.
Electron had no records remaining and the others had three each. Explicit
cleanup passed for all six. Display changes and changing minimums were
simulated in the model suite.
