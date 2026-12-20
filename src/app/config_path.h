#pragma once
#include <limits.h>
#include <stdbool.h>

bool resolveConfigPath(char destination[PATH_MAX], const char *home, bool migrate);
