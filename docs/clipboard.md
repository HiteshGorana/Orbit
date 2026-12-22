# Clipboard History

[← Orbit](../README.md) · [All guides](../README.md#documentation) · [Shortcuts](../SHORTCUTS.md)

Press **Control Option V** to search recent copies. When more than eight results match, scroll with the mouse wheel or trackpad, or drag the scrollbar on the right. Return acts on the highlighted row. While you compose search text with an input method, Return, Escape and the arrow keys go to the input method. Clipboard shortcuts resume when composition ends. Use arrows to select, **Return** to paste, **Command C** to copy without pasting, and **Backspace** with an empty search and no chips to remove a row. See [all shortcuts](../SHORTCUTS.md). If you press Return on the default row just after copying something new, Orbit checks for the new copy immediately. Wait for the list to update, then press Return again. A row you explicitly select stays protected during recording. If the other entries are pinned and no room remains, Orbit skips the incoming item. Number shortcuts apply only while the list is visible. Use Return to paste the previewed item. Switching to another Orbit window dismisses Clipboard History. The panel opens near the text caret when available, otherwise near the pointer. An Orbit Command V binding leaves the panel open after copying. If a binding becomes active during app switching, Orbit keeps the copy and skips the automatic paste.

Press **⌘ ⇧ S** on a text item to open the [snippet editor](text-expander.md) with its content.

## Filter and preview

Click a type badge or source app icon to filter. Click a chip to remove it. With an empty search, **Backspace** removes the last chip. **Command Delete** still deletes the highlighted entry.

Start a search with **img:**, **txt:** (including rich text), **url:** or **pin:** (pinned entries). Type **app:** followed by a name and a space to make an app chip. Quote names containing spaces. For example, `txt: app:"Visual Studio Code" pin: return` finds pinned text from Visual Studio Code containing “return”. You can combine one type, one app and the pinned filter with a search phrase.

When history is empty, **Escape** closes the panel. If a search has no results, **Escape** clears the search and filters while keeping your selections.

Press **Tab** to preview the highlighted item. Browse individual items with the arrow keys. **Tab**, **Escape** or the back chevron returns to the original selection and scroll position. Text and URLs use the system font. Orbit uses a monospaced font for recognizable code and preserves indentation and line breaks. Orbit displays stored RTF when available and uses plain text for HTML.

Open **•••** or right-click a row for Copy, Pin or Unpin, Save as Prompt, Save as Snippet and Delete. The menu shows pin state. Pins have no row marker.

## Paste Together

**Paste Together** lets you combine copies in selection order. Use **Shift-click** or **Shift ↑ / ↓** to select a range from the highlighted row in either direction. Reverse direction to shrink the range. Use **Shift Return**, **Command Return** or **Command-click** to toggle individual entries. Earlier picks keep their order when you add a range. Small numbered badges overlay the icons and thumbnails in paste order. A light tint marks selected rows, and a stronger tint shows keyboard focus. The footer counts all selected entries, including those hidden by search. Use Clear to start over or Paste to send the selection. Search for more entries without losing your picks. While a group is active, clicks on row titles and numbered row shortcuts toggle membership. Press **Return** once to paste the group or **⌘ C** to copy it. Escape leaves preview first, clears a search with no results, then clears the group before closing the panel.

With two or more text entries selected, press **Tab** to preview the combined text in paste order, including selections hidden by filters. Changing the separator or editing the custom separator updates the preview immediately. Use **Copy** or **Paste** for the combined output, or go back to adjust the selection.

Multiple text entries become plain text separated by a new line, space, comma and space, blank line, no separator or a custom string. The combined text limit is 32 MiB. Select several images or several files to paste them as separate items in selection order. The separator menu appears only for text. Paragraph inserts two line breaks. Custom separator opens a text field. You can combine up to 20 images. A row containing several images counts each one toward this limit. **Return** sends one paste command per image, 250 ms apart. Keep the same input focused until the last image appears. Switching apps, copying something else, locking the session or reopening history cancels the remaining pastes. The last image written stays on the clipboard. If a later write fails, Orbit stops and tries to restore the preceding image, provided nothing else has changed the clipboard. Apps that process pastes slowly may miss images. **⌘ C** copies all images together, so a later manual paste depends on the app’s multi-image support. Text and files use one paste command. Mixed groups and entries without a compatible representation leave the clipboard unchanged. A single selection keeps its original formats. Closing the panel resets the separator to New line.

## Image recognition

Orbit recognizes PNG, TIFF, JPEG, HEIC, HEIF, WebP, GIF, BMP, AVIF and JPEG 2000 data that macOS can decode. File URLs keep Finder’s file behavior. An image with accompanying plain text uses the image for preview and grouping. Orbit tries alternate representations if the first preview fails. It uses a thumbnail for display and keeps the original data for paste, including animation when supported by the receiving app.

For a single image without a PNG or TIFF representation, Orbit can also offer a static PNG to receiving apps. It uses the first frame, respects image orientation, and keeps the source format. This fallback is limited to 8,388,608 pixels and the remaining image budget. Restoring a previous clipboard uses only its original formats.

## Recording and privacy

**Record Clipboard** is on by default. Turn it off in the menu bar to pause recording. Pausing keeps existing entries accessible. When saving is disabled, quitting clears them. Orbit checks for changes every half second and skips items marked concealed, transient or auto-generated. If the clipboard changes during a read, Orbit discards the stale result and checks once more immediately. Unmarked secrets can still appear. History holds up to 1,000 entries, including up to 100 entries containing images. The oldest unprotected entries expire when a limit is reached.

### Save history across restarts

On the last setup screen, choose whether to **Save clipboard history**. Saving is on by default. Turn it off to keep copies only until you quit. You can change this later under **Settings → Clipboard Storage → Save Future Copies**. If you re-enable it, only future copies are saved. Completed writes survive quits, rebuilds, updates, Mac restarts and unexpected exits in the same channel. A crash can lose queued changes. Stable and Local have separate databases and keys.

Choose **1, 7, 30 or 90 days** in the same submenu. The default is 7 days from capture. Expiration applies to pinned copies too. Orbit checks on startup and once a minute while running. Shortening retention removes expired entries. **Clear Clipboard History** clears the panel and saved history, including pins, and keeps the current recording and saving settings. Turning off **Save Future Copies** also clears both. Neither action changes the system clipboard. Pause **Record Clipboard** to keep existing history without recording new copies.

Orbit encrypts labels, source names, formats and images with AES-256-GCM using a key in the macOS Keychain. Capture times, order, pin state and approximate sizes are visible in the database. Keychain access may need approval after a rebuild. Check **Clipboard Storage** for errors. If opening fails, recording continues in memory. If you lose the key, saved copies cannot be recovered.

The SQLite database is limited to 1 GiB. Orbit reserves 96 MiB of that budget for non-image data and overhead. Transactions can temporarily require additional journal space. Restoring history loads labels and non-image formats first. Images load as rows appear. If an image is still loading, wait and retry the paste.

### Session cache

Image data shares a separate temporary cache of up to 1 GiB, with up to 50 MiB of image representations per copy. Orbit removes each temporary file’s name before writing data. The system releases the backing storage when the last reference closes, including on process exit. This is session-only storage. Thumbnails and metadata use additional memory. Other formats share 32 MiB in memory and up to 4 MiB per copy. All items from a single copy share these per-copy limits. Orbit reserves a representation for each item, so a file and separate text can be pasted together in their original order. Optional formats may be omitted. Retained formats keep their original order. If a duplicate from another app would hide your selected search result, Orbit keeps the matching app label. If a write fails, Orbit can only restore a complete backup within those limits while it still owns the clipboard.

Orbit reuses a complete history entry for rollback when it matches the current clipboard. Otherwise it prepares the backup in the background. The panel stays responsive during the wait. Closing it cancels the pending write. If you change the selection, wait for the pending read to finish before trying again.

## Verification

To check Paste Together manually, confirm icons and badges stay legible in Light and Dark Mode, including two-digit selections. Check the spacing above Paste and confirm the count stays visible alongside a custom separator. Then select text entries upward with Shift, then add another entry across searches, choose Custom separator, type a separator and press Return in TextEdit. Verify one combined insertion. Repeat with two file copies in a disposable Finder folder and three distinct screenshots in Codex. Check attachment order, then repeat and copy new text after the first image to check cancellation.

Run `make clipboard-test` in a desktop session for private pasteboard and panel checks. Run `make clipboard-bench` separately to measure search latency and CPU across 1,000 rows, handler return, main-queue delay, write completion and memory during rollover. It starts a disposable provider on a private pasteboard. For a physical input check, start composing Japanese or Chinese search text and confirm a candidate with Return. Verify the panel stays open and nothing is pasted. For a paste check, copy two distinct strings in TextEdit, open the panel immediately, verify the newest selection, then select the older string and confirm Return pastes it once into the intended document.
