# Contributing to Orbit

Small fixes, documentation improvements and reproducible bug reports are welcome.
For a larger change, open an issue first so others can discuss the behavior and scope.

Please follow the [Code of Conduct](CODE_OF_CONDUCT.md). It includes a private contact for reporting conduct concerns.

## Report a bug

Include your macOS version, Mac architecture, Orbit commit or version, and the shortest steps that reproduce the issue. For layout bugs, mention the display arrangement and whether tiling was paused. For shortcut bugs, include the smallest relevant binding and the active mode.

GitHub issues are public. Remove private window titles, clipboard contents, paths and credentials from examples and images. For a suspected vulnerability, follow the [security policy](SECURITY.md) to report it privately.

## Work locally

Fork the repository, clone your fork and create a branch. Follow the [build instructions](README.md#quick-start) from the build step onward. For local development you can set the signing identity once per shell.

```sh
export SIGN_IDENTITY=-
make local-build
```

Run `make dev` to launch [Orbit Local](docs/development.md#development-channel) with separate settings or `make watch` to rebuild on edits. Use `make onboarding` to preview setup without managing your windows. For a stable signing identity across rebuilds, see [Build and test](docs/development.md#build-and-test).

## Prepare a pull request

- Keep the change focused. Use the [architecture guide](ARCHITECTURE.md) to find the component that owns the behavior.
- Follow the existing C17 style and [.clang-format](.clang-format). Keep formatting changes limited to files you touched.
- Add a regression case for a bug fix. Use synthetic windows or private pasteboards where possible.
- Update the relevant [user guide](README.md#documentation), [shortcuts](SHORTCUTS.md) or [configuration notes](COMPATIBILITY.md) when behavior changes.
- Describe what changed, why, and how you verified it. Include a sanitized screenshot for visual changes.

## Choose checks

| Change | Suggested command |
| --- | --- |
| Documentation | `make docs-check` with Python 3 |
| A single feature | Pick a focused target from the [test map](tests/AGENTS.md) |
| Changes across features | `make test` |
| Full non-graphical CI suite | `make check` with [LLVM tools](docs/development.md#lint-and-formatting) |

The [pull request workflow](.github/workflows/quality.yml) also runs desktop checks. If running `make verify` or `make coverage-full` locally, use an unlocked Mac and expect windows to appear and focus to change.
