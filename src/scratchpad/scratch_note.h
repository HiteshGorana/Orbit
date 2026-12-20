#pragma once
#include <objc/objc.h>
#include <stdbool.h>

enum { ScratchMaxBytes = 256 * 1024 };
// Returns an autoreleased string, empty for a new note and nil on a read error.
id scratchNoteLoad(const char *home);
bool scratchNoteSave(const char *home, id text);
id scratchNoteCounts(id text);
