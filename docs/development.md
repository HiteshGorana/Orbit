# Development

[← Orbit](../README.md) · [All guides](../README.md#documentation) · [Shortcuts](../SHORTCUTS.md)

## Source layout

See [Architecture](../ARCHITECTURE.md) for process lifetimes, state ownership and dependencies, and the [test map](../tests/AGENTS.md) for suite coverage and desktop effects.

## Development channel

Use **Orbit Local** for work in your checkout. Set `export SIGN_IDENTITY=-` if you do not have a signing certificate. A persistent identity helps keep Accessibility permission across rebuilds.

| | Stable · blue | Dev · orange | Local · purple |
| --- | --- | --- | --- |
| Bundle ID | `local.orbit.manager` | `local.orbit.dev` | `local.orbit.local` |
| Configuration | `~/.config/orbit/config.toml` | `~/.config/orbit/dev/config.toml` | `~/.config/orbit/local/config.toml` |
| Scratchpad under Application Support | `Orbit/scratchpad.txt` | `Orbit Dev/scratchpad.txt` | `Orbit Local/scratchpad.txt` |
| Updates | Daily release checks | Hourly main prerelease checks | Rebuild from source |

- `make dev` or `make restart` builds and opens `build/Orbit Local.app`. Local stays in the checkout and skips Start at Login.
- `make watch` starts Local and rebuilds on source, resource and build file edits. Compilation or signing failure leaves the previous process running. Ctrl+C ends the watcher. Use `make stop` to quit Local.
- `make reset-local` stops Local and clears its preferences, including setup and workspace session. It keeps notes, configuration and macOS permissions.
- `make local-build` builds Local without launching. `make dev-build` builds the orange Dev identity for channel checks. `make all` uses the Stable identity.

Open **Developer** in Orbit Local to see the branch and commit and control this checkout. Build status appears while a build runs or after a failure.

- **Rebuild & Restart** compiles and signs before quitting Local. It reuses the signing identity saved in the app, falling back to Make’s `SIGN_IDENTITY` for older builds. **Restart Orbit Local** reopens the existing bundle without compiling.
- **Auto-rebuild on Changes** starts watching from the next edit. It stays on across rebuilds and stops when you quit Local. The checkmark also reflects a running `make watch`. Turning it off stops either watcher after any current build finishes.
- **Show Build Log** opens `build/local-build.log` for builds started from the menu. Builds started in Terminal print to that window. **Open Runtime Log** opens `build/local.log`.

You can also replay onboarding, reset preferences or open the configuration. Opening a missing config creates a starter file. Restart after editing it.

The system pasteboard remains shared. Each channel has separate [clipboard history](clipboard.md), optional encrypted storage, Keychain key and temporary image mappings.
Enable Start at Login for only your preferred channel. To switch, open the other app and confirm
after setup. Older stable versions require **Switch to Stable** in Dev or quitting Dev first.

The [Dev workflow](../.github/workflows/dev.yml) checks main pushes, builds a universal ad hoc
app and signs the feed and archive with the dedicated `ORBIT_DEV_SPARKLE_KEY` Actions secret.
Only the current main revision publishes. The numbered ZIP goes up before the feed switches to it.
The dev tag anchors the download URL. Use the menu revision or prerelease notes to identify the code.
The stable signing identity and Sparkle key stay on the signing Mac. Keep both channels’ keys distinct.

## Build and test

Run `make onboarding SIGN_IDENTITY=-` to preview first launch repeatedly. The preview detects your configuration, simulates moving to Applications and lets you choose **Simulate Access** even if Accessibility is already granted. **Start Orbit Local** closes the preview without saving settings, registering shortcuts or starting window management. Simulating access opens practice directly. Use **Show Me** for missing or unavailable shortcuts. **Back** revisits the preceding exercise and keeps your final choices.

Use Xcode command line tools on macOS. The default build signs `build/Orbit.app` with the existing Keychain identity `Logid-C Dev` and bundle ID `local.orbit.manager`. The build stops if signing fails. On another Mac, choose a consistent local code signing identity with `make -B SIGN_IDENTITY="Your Identity"`. Use the same identity for future rebuilds. The build verifies a staged signature before replacing the executable. Restart Orbit to run a new build.

```sh
make all SIGN_IDENTITY=-
make test SIGN_IDENTITY=-
build/Orbit.app/Contents/MacOS/Orbit --check-config
build/Orbit.app/Contents/MacOS/Orbit --check-menu
```

The config check prints parsed bindings without registering them. The menu check creates a temporary status item without managing windows. The sanitizer tests use simulated windows. To verify an existing numbered configuration maps Option and Option+Shift to all digits 1 through 9, run `build/model-test ~/.config/orbit/config.toml` after `make test`.

## Regression checks and coverage

Run `make check` for lint, formatting, docs, guard self-tests, instrumented non-graphical tests and a five-second simulated resource check. Use `make coverage` for the instrumented tests alone. Open `build/coverage/html/index.html` for line, function and branch details. Xcode's LLVM tools merge the app and test executables, including production headers and excluding fixtures and vendor code. Separate output directories protect the normal app build.

With an unlocked desktop, `make verify` adds capture, overview, clipboard and onboarding workflows. These can change focus. Run `make coverage-full` to instrument that suite and open `build/coverage-full/html/index.html`. The native preview checks title placement and rendered text bounds through every step, finishes an import and reopens to test cancellation. It simulates installation and Accessibility. Physical shortcuts, system dialogs and wallpaper appearance still need manual checks.

Pull requests run both suites on macOS with ad hoc signing and publish HTML and resource reports. The non-graphical gate compares all three ratios with the checked-in baseline and, once available, the base commit measured on the same runner. Desktop coverage uses separate floors of 81% lines, 87% functions and 71% branches to allow for system-dependent paths. Review changes to the JSON files in `tests/fixtures/` against the reports. A passing aggregate can still hide a missed branch in one feature.

The fixed-seed resource check allows 35 µs of process CPU per active operation and 8 MiB of footprint growth after warmup. Existing soak limits also cover descriptors, threads and Mach ports. These initial budgets catch large regressions. Use longer soak runs for gradual growth.

## Lint and formatting

Use LLVM's `clang-tidy` and `clang-format` on your PATH (verified with LLVM 23.1.7).
With Homebrew, install `brew install llvm` and run `export PATH="$(brew --prefix llvm)/bin:$PATH"`.
These tools are optional for the app build.

- `make lint` checks production C files and included project headers using `.clang-tidy`.
- `make format-check` reports style differences without writing files.
- `make format` rewrites the onboarding Objective-C fixture, C files and headers under `src/` and `tests/` using `.clang-format`.
  To limit formatting to selected files, use `make format FORMAT_FILES="src/main.c src/hotkeys.h"`.

## Publishing a release

Run on the signing Mac with GitHub CLI authenticated, Python 3 and Xcode Command Line Tools installed.
Keep the same local signing certificate and the Sparkle key in Keychain under account
`local.orbit.manager`. Back up both privately. Never commit a private key or put it in a release.
The public key and pinned Sparkle archive checksum live in [the release script](../scripts/release.py).

1. Write release notes in `docs/releases/0.1.1.md` (substitute your new version throughout).
2. Run `make package VERSION=0.1.1` for a local rehearsal. Check the signed universal
   `build/Orbit.zip` and signed `build/appcast.xml`. Try upgrading from the previous version on a test Mac.
3. Commit and push to main. With approval for tests and publication, run
   `make release VERSION=0.1.1`. It runs `make test`, repackages, then creates a public GitHub
   release tagged at the checked commit. Keep the latest release's ZIP and feed together.
   Ordinary pushes do not publish. Do not edit a signed feed or reuse a version.

For Apple notarization, install a Developer ID Application certificate with its private key
and save a notarytool Keychain profile using `xcrun notarytool store-credentials Orbit`.
Before both packaging and publication, export `ORBIT_NOTARY_PROFILE=Orbit` and set
`SIGN_IDENTITY` in the environment to the full Developer ID Application certificate name.
The Stable packager signs the app and embedded Sparkle code with hardened runtime,
submits to Apple, staples the ticket and checks Gatekeeper before generating the feed.
Validate upgrades from the previous signing identity on a separate Mac.

Without the profile, Stable retains local signing. Local signatures do not provide Apple notarization. Test Gatekeeper and Accessibility on a second Mac.
Users moving from source builds must install the release manually once.
