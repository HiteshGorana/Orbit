# Text Expander

Open **Text Expander** with **⌃ ⌥ S**. It shares one library with **Prompt Manager**.
Press **⌘ N**, enter a name, type `:sig` in Triggers and enter a multiline signature.
Save with **⌘ S**. In a supported text field, type `:sig` to replace it. The menu's
**Undo Last Expansion** restores the trigger while the original field, text and caret still match.

- Separate aliases with commas. Each trigger can use up to 63 UTF-8 bytes. Spaces, tabs and commas separate triggers.
  Leave Triggers empty for manual insertion. Duplicate entries start without a trigger.
- Apps accepts comma-separated bundle identifiers such as `com.apple.mail`. Blank means all apps.
  **Advanced** adds exclusions, ASCII case matching, whole-word matching, expansion after Space
  and a Disabled checkbox. Exclusions win. Disabled snippets remain available manually.
- Whole word checks the preceding character at the caret. Use After Space to require a trailing
  delimiter too. Orbit consumes the Space. An immediate trigger cannot prefix another trigger.
  Enabled triggers must be unambiguous across the library, even for different app scopes.
- Search by name, trigger, folder or content. Use Tab for a full preview, Return to insert,
  or ⌘ C to copy. See [all shortcuts](../SHORTCUTS.md).
- In Clipboard History use **⌘ ⇧ S** on a text row. In Scratchpad choose **Save as Snippet**
  for the selection or the entire note. To assign a trigger to a prompt, edit it with **⌘ E**.

## Prompt Manager

Open **Prompt Manager** with **⌃ ⌥ P**. Click a folder badge to narrow the library, then
type to search inside it. Click the chip or press Backspace with an empty search to remove it.
When nothing matches, Return starts a prompt with the search text as its title in the selected folder.

Use **+** for a new prompt. The **•••** menu and right-click offer Rename, Move to Folder,
pinning and other actions. Tab previews the selection. Escape returns to the same results.
The editor saves a draft automatically. Use **Advanced** for triggers and app restrictions.
Press **⌘ S** to save, or Escape to choose whether to keep or discard changes.

In Prompt Manager, an input can include a default, for example `{{input:Language|Swift}}`.
Click a chip to change its type, edit an input’s name or default, or remove it.
Choose **Done** to apply changes. A prompt needs a title and body with non-whitespace
content to save. Incomplete edits still save as drafts.

**Fill Variables** shows one field per distinct input token. Repeat the same token
to reuse a value. Tab and Shift-Tab move between fields. Scroll for longer forms.
Unfilled inputs appear as chips in the live preview. Return focuses a missing value
or inserts the prompt when every input has a value.
Shift-Return adds a line break. Escape cancels the form.

## Templates

Use **Insert variable** or type a token. Date and tomorrow use the local calendar.
Time uses a 24-hour clock. The first cursor marker sets the insertion point during expansion.

```text
Hi {{input:name}},

Following up on our discussion from {{date}}.
Can we meet on {{tomorrow}} at {{time}}?

{{cursor}}
Best regards,
Parth
```

`{{clipboard}}` reads plain text and `{{app}}` uses the application name.
`{{input}}` and `{{input:name}}` open the inline form. Each distinct name asks once. Escape cancels and leaves the trigger intact.
Use Prompt Manager for templates that require selected text.

## Privacy and compatibility

Automatic expansion needs macOS Accessibility and keyboard listening access.
After granting access, reopen Orbit. It stays off without access, during Secure Event Input,
in identified secure text fields, and for IME input sources. In apps with editable
Accessibility text attributes, Orbit verifies and replaces the trigger directly. In other apps
such as terminals and custom editors, Orbit falls back to sending Backspace and Unicode
keystrokes without writing the clipboard (no AX undo record in fallback mode). If the app
cannot confirm the text or typing continues before verification, expansion can be skipped.
Avoid storing secrets in snippets.

The channel's local Application Support directory contains `prompts.json` and
`prompts-draft.json` as plain text. The shared library holds up to 1,024 entries
and 4 MiB of JSON. Imported JSON triggers start disabled. Orbit keeps matching state
and one undo record in memory. Automatic replacement does not write the clipboard.
See [measurements and fixture limitations](../PERFORMANCE.md).
