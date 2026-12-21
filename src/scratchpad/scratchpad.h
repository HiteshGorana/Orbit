#pragma once
#include <objc/objc.h>
#include <stdbool.h>

// Main queue only. Orbit owns the status button for the manager's lifetime.
void scratchpadToggle(id button, void (*refresh)(void));
void scratchpadSetSnippetHandler(void (*handler)(const char *));
void scratchpadClose(void);
bool scratchpadVisible(void);
double scratchpadWidth(void);
void scratchpadAppendIcon(id title, id divider);
