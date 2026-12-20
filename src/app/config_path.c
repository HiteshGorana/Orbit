#include "app/config_path.h"
#include "shared/channel.h"
#include <copyfile.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

bool resolveConfigPath(char destination[PATH_MAX], const char *home, bool migrate) {
    char directory[PATH_MAX];
    int length = snprintf(directory, sizeof directory, "%s/.config/orbit" CONFIG_SUFFIX, home);
    if (length < 0 || length >= PATH_MAX || snprintf(destination, PATH_MAX, "%s/config.toml", directory) >= PATH_MAX)
        return false;
#ifdef ORBIT_LOCAL
    (void)migrate;
#else
    struct stat info;
    if (!migrate || !lstat(destination, &info))
        return true;
    if (errno != ENOENT)
        return false;
#ifdef ORBIT_DEV
    const char *legacy[] = {"/.orbit-dev.toml"};
#else
    const char *legacy[] = {"/.aerospace.toml", "/.config/aerospace/aerospace.toml"};
#endif
    for (size_t i = 0; i < sizeof legacy / sizeof *legacy; i++) {
        char source[PATH_MAX], temp[PATH_MAX];
        if (snprintf(source, sizeof source, "%s%s", home, legacy[i]) >= PATH_MAX)
            return false;
        if (stat(source, &info)) {
            if (errno == ENOENT)
                continue;
            return false;
        }
        if (!S_ISREG(info.st_mode))
            return false;
        int error = mkpath_np(directory, 0700);
        if ((error && error != EEXIST) || snprintf(temp, sizeof temp, "%s/.import.XXXXXX", directory) >= PATH_MAX)
            return false;
        // Publish only a complete copy and never replace a concurrent edit.
        int fd = mkstemp(temp);
        if (fd < 0)
            return false;
        close(fd);
        bool ok = !copyfile(source, temp, NULL, COPYFILE_DATA) &&
                  (!renamex_np(temp, destination, RENAME_EXCL) || errno == EEXIST);
        unlink(temp);
        return ok;
    }
#endif
    return true;
}
