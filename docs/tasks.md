# Orbit Tasks

Open Tasks with **⌃⌥T** or from Orbit’s menu. Press **⌘N**, type a line and press Return.
Choose **Save Selection as Task** in Orbit’s menu to start from selected text in another app.
Voice Typing inserts text in the focused editor. See [keyboard shortcuts](../SHORTCUTS.md#tasks).

## Writing tasks

Use plain text or the [todo.txt format](https://github.com/todotxt/todo.txt).

```text
Call the dentist
(A) 2026-12-22 Release Orbit 1.0 +Orbit @mac due:2026-12-25
x 2026-12-23 2026-12-22 Record demo +Orbit @home pri:B
```

An optional priority comes first, followed by an optional creation date. Start a word with
`+` for a project or `@` for a context. Type `(` at the start, a tag prefix or `due:` at the
end for suggestions. Use arrows and Tab to accept. Next Week adds seven calendar days.
Pick Date opens the native date control. Press Return to apply the date.
The editor wraps up to four lines, then scrolls. Each saved task occupies one file line.
Paste several lines with ⌘V in the list or an empty new task to add them together.

Click a circle to complete or reopen a task. Completion adds `x` and today’s date and moves
the priority into `pri:`. Click Completed to expand it. Double-click a task to edit its full line.

Search combines terms, for example `+Orbit @mac`, `+Orbit release`, `(A) today`, `tomorrow`,
`overdue` or `done`. Project and context filters match whole case-sensitive tags.
Click a tag to add a removable filter. Right-click a task for priority, due date and
Start Focus Session. Focus uses the existing Pomodoro settings. Open **More** (•••) in
the footer for sorting, Show Completed, Completion Sounds, Completion Animations,
archiving and file actions. Reduce Motion always skips the animation. Reopening is silent.
The final open task in the entire file has a distinct sound. Completed rows show
the completion date when available. Edit a row to see the original dates and metadata.

## Files

Orbit creates `~/Library/Application Support/Orbit/todo.txt` on first save. Orbit Local uses
`Orbit Local` instead. Choose File accepts an existing UTF-8 file or a folder, including a
downloaded iCloud Drive folder. The choice persists for this channel. Sorting and searching
leave the file order intact. Blank lines and lines starting with `#` stay in the file and
are hidden from the list.

Orbit watches the file while Tasks is open. If another editor changes it during an edit,
Orbit backs up the draft in the channel’s Application Support folder and blocks saving
over the changed file. **Reload** returns to the latest list. Press ⌘N to recover the
most recent draft for this file. **Keep My Draft** opens it immediately as a new task. Return appends it without
replacing the external edit. A successful save clears just that draft. Older conflict drafts remain available with ⌘N.

Press ⌘Z in the list to undo immediately, even during the completion animation.
Undo covers the latest change in this session and clears after an external edit or archive.

Archive Completed Tasks moves **all** completed lines, including filtered-out ones, to
`done.txt` in the same folder. Orbit writes the archive first. If the second write fails,
check both files for duplicates before retrying. Cloud synchronization is handled by macOS.
