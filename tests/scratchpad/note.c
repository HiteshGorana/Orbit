#include "scratchpad/scratch_note.h"
#include "shared/native.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void expect(id value, const char *s) { assert(ONE(BOOL, value, "isEqualToString:", id, STR(s))); }

int main(void) {
    id pool = GET(CLS("NSAutoreleasePool"), "new");
    char home[] = "/tmp/orbit-note.XXXXXX";
    assert(mkdtemp(home));
    assert(!scratchNoteLoad(NULL) && !scratchNoteSave("", STR("")));
    assert(!scratchNoteLoad(home));
    assert(!chdir(home));
    assert(!mkdir("Library", 0700));
    assert(!mkdir("Library/Application Support", 0700));
    expect(scratchNoteLoad(home), "");
#ifdef ORBIT_LOCAL
    const char *folder = "Library/Application Support/Orbit Local";
#elif defined(ORBIT_DEV)
    const char *folder = "Library/Application Support/Orbit Dev";
#else
    const char *folder = "Library/Application Support/Orbit";
#endif
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/scratchpad.txt", folder);
    expect(scratchNoteCounts(STR("")), "");
    expect(scratchNoteCounts(STR("🎯")), "1 word · 1 char");
    expect(scratchNoteCounts(STR("go\tα\r\n🎯 ")), "3 words · 8 chars");
    assert(scratchNoteSave(home, STR("first\n第二")));
    expect(scratchNoteLoad(home), "first\n第二");
    struct stat st;
    assert(!stat(path, &st) && !(st.st_mode & 077));
    char *big = malloc(ScratchMaxBytes + 2);
    assert(big);
    memset(big, 'x', ScratchMaxBytes + 1);
    big[ScratchMaxBytes + 1] = 0;
    assert(!scratchNoteSave(home, STR(big)));
    expect(scratchNoteLoad(home), "first\n第二");
    assert(!scratchNoteLoad(big));
    // Within the UTF-16 limit, but one byte over the UTF-8 budget.
    memcpy(big + ScratchMaxBytes - 1, "é", 3);
    assert(!scratchNoteSave(home, STR(big)));
    expect(scratchNoteLoad(home), "first\n第二");
    big[ScratchMaxBytes - 1] = 'x';
    big[ScratchMaxBytes] = 0;
    assert(scratchNoteSave(home, STR(big)));
    expect(scratchNoteLoad(home), big);
    free(big);
    assert(!truncate(path, ScratchMaxBytes + 1));
    assert(!scratchNoteLoad(home));
    assert(scratchNoteSave(home, STR("")));
    expect(scratchNoteLoad(home), "");
    assert(!unlink(path));
    assert(!symlink("/dev/null", path));
    assert(!scratchNoteLoad(home));
    assert(!unlink(path));
    assert(!mkdir(path, 0700));
    assert(!scratchNoteLoad(home) && !scratchNoteSave(home, STR("test")));
    assert(!rmdir(path));
    assert(!rmdir(folder));
    assert(!rmdir("Library/Application Support"));
    assert(!rmdir("Library"));
    assert(!chdir("/") && !rmdir(home));
    MSG(void, pool, "drain");
    puts("Scratchpad storage and counts passed");
}
