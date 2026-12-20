#pragma once
#include <sys/types.h>

// Takes responsibility for reaping the child. Delivers completion once on the main queue.
void observeChild(pid_t pid, void (^finished)(void));
