#pragma once

// AX window lists can span native desktops. Resolve the private WindowServer
// entry points once, keeping the single-desktop path on systems without them.
static int connection;
static uint64_t (*activeSpace)(int);
static CFArrayRef (*windowSpaces)(int, int, CFArrayRef);
static CFArrayRef (*managedDisplays)(int);

// Only consult the desktop inventory when the table fills. Never recycle
// a live desktop or one that still owns windows, even after a failed lookup.
static int vacantDesktop(void) {
    if (!managedDisplays)
        return -1;
    CFArrayRef displays = managedDisplays(connection);
    if (!displays)
        return -1;
    bool busy[SPACES] = {0};
    busy[activeDesktop] = true;
    for (int i = 0; i < n; i++)
        busy[wins[i].desktop] = true;
    int slot = -1;
    if (CFGetTypeID(displays) != CFArrayGetTypeID() || !CFArrayGetCount(displays))
        goto done;
    for (CFIndex i = 0; i < CFArrayGetCount(displays); i++) {
        CFDictionaryRef display = CFArrayGetValueAtIndex(displays, i);
        if (CFGetTypeID(display) != CFDictionaryGetTypeID())
            goto done;
        CFArrayRef list = CFDictionaryGetValue(display, CFSTR("Spaces"));
        if (!list || CFGetTypeID(list) != CFArrayGetTypeID() || !CFArrayGetCount(list))
            goto done;
        for (CFIndex j = 0; j < CFArrayGetCount(list); j++) {
            CFDictionaryRef entry = CFArrayGetValueAtIndex(list, j);
            if (CFGetTypeID(entry) != CFDictionaryGetTypeID())
                goto done;
            CFNumberRef value = CFDictionaryGetValue(entry, CFSTR("ManagedSpaceID"));
            uint64_t key;
            if (!value || CFGetTypeID(value) != CFNumberGetTypeID() ||
                !CFNumberGetValue(value, kCFNumberSInt64Type, &key) || !key)
                goto done;
            for (int k = 0; k < SPACES; k++)
                if (desktops[k].id == key)
                    busy[k] = true;
        }
    }
    for (int k = 0; k < SPACES; k++)
        if (!busy[k]) {
            slot = k;
            break;
        }
done:
    CFRelease(displays);
    return slot;
}
static int desktopSlot(uint64_t id) {
    int i = 0;
    while (i < SPACES && desktops[i].id) {
        if (desktops[i].id == id)
            return i;
        i++;
    }
    if (i == SPACES)
        i = vacantDesktop();
    if (i >= 0)
        desktops[i] = (Desktop){.id = id, .back = -1};
    return i;
}
static int ownerDesktop(CGWindowID id, int fallback) {
    if (!windowSpaces)
        return activeDesktop;
    CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &id);
    const void *value = number;
    CFArrayRef ids = CFArrayCreate(NULL, &value, 1, &kCFTypeArrayCallBacks);
    CFArrayRef list = windowSpaces(connection, 7, ids);
    CFRelease(ids);
    CFRelease(number);
    if (!list)
        return fallback;
    if (CFGetTypeID(list) != CFArrayGetTypeID()) {
        CFRelease(list);
        return fallback;
    }
    uint64_t owner = 0;
    for (CFIndex i = 0; i < CFArrayGetCount(list); i++) {
        CFTypeRef item = CFArrayGetValueAtIndex(list, i);
        uint64_t key = 0;
        if (!item || CFGetTypeID(item) != CFNumberGetTypeID() || !CFNumberGetValue(item, kCFNumberSInt64Type, &key) ||
            !key)
            continue;
        if (!owner || key == desktops[activeDesktop].id)
            owner = key;
    }
    CFRelease(list);
    int slot = owner ? desktopSlot(owner) : -1;
    return slot < 0 ? fallback : slot;
}
static void selectDesktop(int slot) {
    if (slot == activeDesktop)
        return;
    cancelTileDrag();
    desktops[activeDesktop].active = current;
    desktops[activeDesktop].back = previous;
    activeDesktop = slot;
    current = desktops[slot].active;
    previous = desktops[slot].back;
    cursor = editCount = 0;
    endResize();
}
static void transferDesktop(Window *w, int slot) {
    if (w->desktop == slot)
        return;
    unlinkWindow(w);
    w->manualFrame = CGRectZero;
    w->masterRank = 0;
    w->desktop = slot;
    w->ws = slot == activeDesktop ? current : desktops[slot].active;
    cursor = editCount = 0;
    endResize();
}
static void reconcileWindow(Window *w) { transferDesktop(w, ownerDesktop(w->id, w->desktop)); }
static void refreshDesktop(void);
void desktopChanged(void) {
    if (!activeSpace)
        return;
    uint64_t id = activeSpace(connection);
    int slot = id ? desktopSlot(id) : -1;
    if (slot < 0)
        return;
    selectDesktop(slot);
    for (int i = 0; i < n; i++)
        reconcileWindow(&wins[i]);
    refreshDesktop();
}
void startDesktops(void) {
    int (*connect)(void) = dlsym(RTLD_DEFAULT, "CGSMainConnectionID");
    managedDisplays = dlsym(RTLD_DEFAULT, "CGSCopyManagedDisplaySpaces");
    activeSpace = dlsym(RTLD_DEFAULT, "CGSGetActiveSpace");
    windowSpaces = dlsym(RTLD_DEFAULT, "CGSCopySpacesForWindows");
    if (!connect || !activeSpace || !windowSpaces || !(connection = connect()) ||
        !(desktops[0].id = activeSpace(connection))) {
        activeSpace = NULL;
        windowSpaces = NULL;
        fprintf(stderr, "Native desktop isolation unavailable.\n");
    }
}
