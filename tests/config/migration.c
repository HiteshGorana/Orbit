#include "app/config_path.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void writeValue(const char *name, int value) {
    FILE *file = fopen(name, "w");
    assert(file && fputc(value, file) == value && !fclose(file));
}

int main(void) {
    char home[] = "/tmp/orbit-config.XXXXXX", path[PATH_MAX];
    assert(mkdtemp(home) && !chdir(home));
    writeValue(".orbit-dev.toml", 'D');
    writeValue(".aerospace.toml", 'S');
    assert(resolveConfigPath(path, home, false) && access(path, F_OK));
    assert(resolveConfigPath(path, home, true));
#ifdef ORBIT_LOCAL
    assert(access(path, F_OK));
#else
    FILE *file = fopen(path, "r");
#ifdef ORBIT_DEV
    assert(file && fgetc(file) == 'D');
#else
    assert(file && fgetc(file) == 'S');
#endif
    fclose(file);
    writeValue(path, 'X');
    assert(resolveConfigPath(path, home, true));
    file = fopen(path, "r");
    assert(file && fgetc(file) == 'X');
    fclose(file);
    assert(!unlink(path));
#ifdef ORBIT_DEV
    assert(!rmdir(".config/orbit/dev"));
#else
    assert(!unlink(".aerospace.toml") && !mkdir(".config/aerospace", 0700));
    writeValue(".config/aerospace/aerospace.toml", 'F');
    assert(resolveConfigPath(path, home, true) && !unlink(path));
    assert(!unlink(".config/aerospace/aerospace.toml") && !rmdir(".config/aerospace"));
    assert(!mkdir(".aerospace.toml", 0700));
    assert(!resolveConfigPath(path, home, true) && !rmdir(".aerospace.toml"));
#endif
    assert(!rmdir(".config/orbit") && !rmdir(".config"));
#endif
#ifndef ORBIT_STABLE
    assert(!unlink(".aerospace.toml"));
#endif
    assert(!unlink(".orbit-dev.toml") && !chdir("/") && !rmdir(home));
}
