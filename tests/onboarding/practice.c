// Exercise tutorial binding selection without an AppKit session or global shortcuts.
#include "onboarding/onboarding.h"
#include <assert.h>
#include <sys/stat.h>
#include <unistd.h>

static void checkInstalledCopy(void) {
    char root[] = "/tmp/orbit-install-XXXXXX";
    assert(mkdtemp(root));
    char source[256], destination[256], extra[256];
    snprintf(source, sizeof source, "%s/AppTranslocation", root);
    snprintf(destination, sizeof destination, "%s/Orbit.app", root);
    snprintf(extra, sizeof extra, "%s/Orbit.app/extra", root);
    assert(!mkdir(source, 0700));
    strcat(source, "/Orbit.app");
    assert(!mkdir(source, 0700));
    assert(!matchingTranslocatedCopy(source, destination));
    assert(!mkdir(destination, 0700));
    assert(matchingTranslocatedCopy(source, destination));
    assert(!matchingTranslocatedCopy(destination, source));
    assert(!mkdir(extra, 0700));
    assert(!matchingTranslocatedCopy(source, destination));
    assert(!rmdir(extra) && !rmdir(destination) && !rmdir(source));
    *strrchr(source, '/') = 0;
    assert(!rmdir(source) && !rmdir(root));
}

int main(void) {
    checkInstalledCopy();
    static Config config;
    assert(load(NULL, &config));
    const Binding *move = practiceBinding(&config, "move-node-to-workspace", "1");
    assert(move && move->key == kVK_ANSI_1 && move->mods == (controlKey | optionKey));
    const Binding *next = practiceBinding(&config, "workspace", "2");
    assert(next && next->key == kVK_ANSI_2 && next->mods == optionKey);
    assert(!onboardingHandlesKey(next));

    assert(load("tests/fixtures/example.toml", &config));
    move = practiceBinding(&config, "move-node-to-workspace", "2");
    assert(move && move->mods == (optionKey | shiftKey));
    assert(!practiceBinding(&config, "move-node-to-workspace", "1"));
    assert(!practiceBinding(&config, "workspace", "2"));
    puts("Onboarding starter and imported practice bindings passed");
    return 0;
}
