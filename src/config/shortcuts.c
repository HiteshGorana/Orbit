#include "config/shortcuts.h"

static const char *const keys[] = {"a",
                                   "s",
                                   "d",
                                   "f",
                                   "h",
                                   "g",
                                   "z",
                                   "x",
                                   "c",
                                   "v",
                                   NULL,
                                   "b",
                                   "q",
                                   "w",
                                   "e",
                                   "r",
                                   "y",
                                   "t",
                                   "1",
                                   "2",
                                   "3",
                                   "4",
                                   "6",
                                   "5",
                                   "equal",
                                   "9",
                                   "7",
                                   "minus",
                                   "8",
                                   "0",
                                   "rightSquareBracket",
                                   "o",
                                   "u",
                                   "leftSquareBracket",
                                   "i",
                                   "p",
                                   "enter",
                                   "l",
                                   "j",
                                   "quote",
                                   "k",
                                   "semicolon",
                                   "backslash",
                                   "comma",
                                   "slash",
                                   "n",
                                   "m",
                                   "period",
                                   "tab",
                                   "space",
                                   "backtick",
                                   "backspace",
                                   NULL,
                                   "esc",
                                   [123] = "left",
                                   "right",
                                   "down",
                                   "up"};
const char *bindingKeyName(unsigned key) { return key < sizeof keys / sizeof *keys ? keys[key] : NULL; }
bool parseShortcut(const char *name, Binding *b) {
    while (strchr(name, '-')) {
        if (!strncmp(name, "alt-", 4))
            b->mods |= optionKey;
        else if (!strncmp(name, "ctrl-", 5))
            b->mods |= controlKey;
        else if (!strncmp(name, "cmd-", 4))
            b->mods |= cmdKey;
        else if (!strncmp(name, "shift-", 6))
            b->mods |= shiftKey;
        else
            return false;
        name = strchr(name, '-') + 1;
    }
    for (unsigned i = 0; i < sizeof(keys) / sizeof(*keys); i++)
        if (keys[i] && !strcmp(keys[i], name)) {
            b->key = i;
            return true;
        }
    return false;
}
