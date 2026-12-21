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
    writeValue(".aerospace.toml", 'S');
    assert(resolveConfigPath(path, home, false) && access(path, F_OK));
    assert(resolveConfigPath(path, home, true));
#ifdef ORBIT_LOCAL
    assert(access(path, F_OK));
#else
    FILE *file = fopen(path, "r");
    assert(file && fgetc(file) == 'S');
    fclose(file);
    writeValue(path, 'X');
    assert(resolveConfigPath(path, home, true));
    file = fopen(path, "r");
    assert(file && fgetc(file) == 'X');
    fclose(file);
    assert(!unlink(path));
    assert(!unlink(".aerospace.toml") && !mkdir(".config/aerospace", 0700));
    writeValue(".config/aerospace/aerospace.toml", 'F');
    assert(resolveConfigPath(path, home, true) && !unlink(path));
    assert(!unlink(".config/aerospace/aerospace.toml") && !rmdir(".config/aerospace"));
    assert(!mkdir(".aerospace.toml", 0700));
    assert(!resolveConfigPath(path, home, true) && !rmdir(".aerospace.toml"));
    assert(!rmdir(".config/orbit") && !rmdir(".config"));
#endif
#ifdef ORBIT_LOCAL
    assert(!unlink(".aerospace.toml"));
#endif
    assert(!chdir("/") && !rmdir(home));
}
