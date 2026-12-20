// Exercise tutorial binding selection without an AppKit session or global shortcuts.
#include "onboarding/onboarding.c"
#include <assert.h>

int main(void) {
    static Config config;
    setup.request.config = &config;
    assert(load(NULL, &config));
    const Binding *move = practiceBinding("move-node-to-workspace", "1");
    assert(move && move->key == kVK_ANSI_1 && move->mods == (controlKey | optionKey));
    const Binding *next = practiceBinding("workspace", "2");
    assert(next && next->key == kVK_ANSI_2 && next->mods == optionKey);
    assert(!onboardingHandlesKey(next));

    assert(load("tests/fixtures/example.toml", &config));
    move = practiceBinding("move-node-to-workspace", "2");
    assert(move && move->mods == (optionKey | shiftKey));
    assert(!practiceBinding("move-node-to-workspace", "1"));
    assert(!practiceBinding("workspace", "2"));
    puts("Onboarding starter and imported practice bindings passed");
    return 0;
}
