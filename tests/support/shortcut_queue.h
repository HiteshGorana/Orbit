#pragma once

static void checkBinding(int i) {
    EventRef event;
    assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, 0, 0, &event));
    EventHotKeyID key = {0x41455243, (UInt32)i};
    assert(!SetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
    assert(!hotkey(NULL, event, NULL));
    ReleaseEvent(event);
}
static void checkQueueOrder(void) {
    assert(!n && !pending);
    cfg.count = 2;
    cfg.binds[0] = (Binding){.count = 1, .cmd = {"resize width +12"}};
    cfg.binds[1] = (Binding){.count = 2, .cmd = {"resize width -12", "workspace 2"}};
    EventQueueRef queue = GetMainEventQueue();
    EventRef events[10];
    for (int i = 0; i < 10; i++) {
        assert(!CreateEvent(NULL, kEventClassKeyboard, kEventHotKeyPressed, 0, 0, &events[i]));
        EventHotKeyID key = {0x41455243, i == 8};
        assert(!SetEventParameter(events[i], kEventParamDirectObject, typeEventHotKeyID, sizeof key, &key));
        assert(!PostEventToQueue(queue, events[i], kEventPriorityHigh));
    }
    pending = true;
    checkBinding(0);
    assert(IsEventInQueue(queue, events[0]));
    pending = false;
    checkBinding(0);
    for (int i = 0; i < 10; i++)
        assert(IsEventInQueue(queue, events[i]) == (i >= 7));
    checkBinding(0);
    assert(!IsEventInQueue(queue, events[7]));
    assert(IsEventInQueue(queue, events[8]) && IsEventInQueue(queue, events[9]));
    for (int i = 0; i < 10; i++) {
        if (i >= 8)
            assert(!RemoveEventFromQueue(queue, events[i]));
        ReleaseEvent(events[i]);
    }
    cfg.count = 0;
}
