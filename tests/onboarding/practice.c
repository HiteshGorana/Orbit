// Exercise tutorial binding selection without an AppKit session or global shortcuts.
#include "onboarding/onboarding.h"
#include <assert.h>

int main(void) {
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
