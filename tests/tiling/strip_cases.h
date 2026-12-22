#pragma once
static bool allowTestMotion(void) { return true; }
static bool reduceTestMotion(void) { return false; }
static void stripTests(void) {
    cfg.n = cfg.persistent = 2;
    strcpy(cfg.names[0], "1");
    strcpy(cfg.names[1], "2");
    cfg.x = 8;
    addWindow();
    addWindow();
    layout();
    recordFocus(0);
    CGRect original = wins[0].last;
    command("scroll smart");
    assert(scrollMode() == 1);
    pid_t second = wins[1].pid;
    wins[1].pid = wins[0].pid;
    countEnhanced = true;
    command("scroll width 60");
    assert(enhancedReads == 1 && stripPlainApp == -1);
    enhancedError = kAXErrorCannotComplete;
    command("scroll width 50");
    assert(enhancedReads == 3);
    enhancedError = kAXErrorSuccess;
    countEnhanced = false;
    wins[1].pid = second;
    command("scroll width 60");
    addWindow();
    recordFocus(2);
    layout();
    assert(wins[2].rank == 2 && wins[0].stripWidth == 600);
    command("scroll width 33");
    command("resize smart +50");
    assert(wins[2].stripWidth == 380);
    sampleWindow = wins[2].ax;
    sampleFrame = wins[2].last;
    tilePointer(kCGEventLeftMouseDown, CGPointMake(CGRectGetMaxX(sampleFrame), 100));
    noteTileMotion(&wins[2]);
    sampleFrame.size.width += 30;
    tilePointer(kCGEventLeftMouseUp, CGPointMake(CGRectGetMaxX(sampleFrame), 100));
    assert(wins[2].stripWidth == 410 && wins[0].stripWidth == 600);
    sampleWindow = NULL;
    command("move right");
    assert(wins[2].rank == 3 && wins[1].rank == 2);
    assert(scrollRepeatLimit("focus left") == 8 && scrollRepeatLimit("move left") == 1);
    scrollRepeat("focus left", 8);
    assert(selected() == 0);
    command("focus last");
    assert(selected() == 1);
    command("focus right");
    command("focus left");
    assert(selected() == 1);
    command("scroll center");
    assert(CGRectGetMidX(wins[1].last) == 500);
    scrollMotion = allowTestMotion;
    for (int j = 0; j < 1000; j++) {
        command(j % 2 ? "focus left" : "focus right");
        assert(strip.pending && selected() == (j % 2 ? 1 : 2));
    }
    scrollMotion = reduceTestMotion;
    command("focus left");
    assert(!strip.began && selected() == 0);
    command("focus right");
    assert(!strip.began && selected() == 1);
    scrollMotion = NULL;
    double saved = spaces[0].offset;
    switchTo(1);
    assert(!scrollMode());
    switchTo(0);
    assert(selected() == 1 && spaces[0].offset == saved);
    screenCount = 2;
    layout();
    assert(!scrollMode());
    command("scroll off");
    screenCount = 1;
    layout();
    assert(scrollMode() == 2);
    command("scroll smart");
    for (int j = 0; j < 100; j++) {
        command(j % 2 ? "focus left" : "focus right");
        assert(selected() == (j % 2 ? 1 : 2));
    }
    int before = writes;
    layout();
    assert(writes == before);
    scrollSelect(wins[2].token, wins[0].token);
    assert(wins[2].rank == 1 && wins[0].rank == 2);
    scrollSelect(wins[2].token, wins[1].token);
    command("scroll width 100");
    assert(wins[2].stripWidth == 1000);
    double offset = spaces[0].offset;
    for (int k = 0; k < 100; k++)
        scrollPan(-1);
    assert(strip.pending && strip.delta == -100);
    stripTick();
    assert(spaces[0].offset == offset - 100 && !strip.delta);
    command("scroll width 75");
    assert(wins[2].stripWidth == 750);
    wins[2].minimum.width = 550;
    command("scroll width 50");
    assert(wins[2].last.size.width == 550);
    recordFocus(1);
    drop(2);
    layout();
    assert(wins[1].last.origin.x == CGRectGetMaxX(wins[0].last) + cfg.x);
    command("scroll off");
    assert(CGRectEqualToRect(wins[0].last, original));
    while (n)
        drop(n - 1);
    memset(spaces, 0, sizeof spaces);
    memset(&cfg, 0, sizeof cfg);
    previous = -1;
}

static void stripScale(void) {
    const int counts[] = {1, 3, 5, 10, 20, 50};
    const char *modes[] = {"scroll off", "scroll smart", "scroll center"};
    const char *widths[] = {"scroll width 33", "scroll width 50", "scroll width 60", "scroll width 75",
                            "scroll width 100"};
    cfg.n = cfg.persistent = 2;
    cfg.x = 6;
    for (int c = 0; c < 6; c++) {
        int count = counts[c];
        for (int j = 0; j < count; j++)
            addWindow();
        layout();
        for (int m = 0; m < 3; m++) {
            command(modes[m]);
            for (int preset = 0; preset < (m ? 5 : 1); preset++) {
                if (m)
                    for (int j = 0; j < count; j++) {
                        recordFocus(j);
                        command(widths[preset]);
                    }
                recordFocus(0);
                layout();
                int index = 0, dir = 1;
                int initial = writes;
                uint64_t start = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
                for (int j = 0; j < 1000; j++) {
                    if (j % 20 < 6)
                        dir = -dir;
                    if (index + dir < 0 || index + dir >= count)
                        dir = -dir;
                    command(dir > 0 ? "focus right" : "focus left");
                    if (count > 1)
                        index += dir;
                    assert(selected() == index && !wins[index].hidden);
                    if (m == 2)
                        assert(fabs(CGRectGetMidX(wins[index].last) - 500) <= 1);
                }
                printf("matrix %d %d %d %.3f %d\n", count, m, m ? preset : -1,
                       (clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - start) / 1e6, writes - initial);
            }
        }
        command("scroll off");
        assert(checkTree(&spaces[current].root, current) == count);
        while (n)
            drop(n - 1);
        memset(spaces, 0, sizeof spaces);
    }
}
