# Clipboard history

The manager owns recording and the panel. Start with `src/clipboard.h` for recording,
pasteboard ownership checks, activation tracking and delayed paste.

## Find the owner

- `state.h` defines manager state. `item.c` owns image mappings, item cleanup, equality and search matching.
- `snapshot.h` filters pasteboard types and copies immutable format data.
- `storage.h` handles retention and deduplication. `search.h` parses prefixes and filters the visible list. `filters.h` owns search chips.
- `history.h` owns persistence preferences and lazy image requests. `History.swift` owns SQLite, Keychain and CryptoKit.
- `paste_formats.h` builds pasteboard representations from stored items. Share `clipGroupText` between combined preview and paste.
- `panel_lifecycle.h`, `keyboard.h` and `list_events.h` handle panel interactions.
- `layout.h`, `render.h` and `thumbnail.h` control presentation. Use the shared OrbitPanel surface and keep preview navigation separate from paste order.

## Preserve these invariants

- Read through `clipCurrentPasteboard` so isolated fixtures can supply a private board.
- Keep image mapping and hashing on the capture or history worker. Check the image and memory budgets independently.
- Keep concealed, transient and auto-generated content out of history.
- Preserve item boundaries and representations. A display label cannot reconstruct a copy.
- Recheck the generation after reading. Discard stale asynchronous results.
- Restore only complete snapshots while the clipboard generation still matches.
  A user copy during a pending paste must survive.
- Check the destination app before sending paste. Cancel pending work on session lock.
  Reset the recording baseline on unlock. Count individual image items across
  selected rows and retain the sequence independently of history until cleanup.

## Regression coverage

See [test guidance](../../tests/AGENTS.md) and follow root approval rules.
Use disposable stores and keys for persistence fixtures. Add panel cases in `tests/clipboard/clipboard.c`. For paste changes, cover an intervening
copy, an incomplete snapshot and a destination change.
