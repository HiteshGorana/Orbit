#include "prompts/trigger.h"
#include <assert.h>
#include <mach/mach.h>
#include <malloc/malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <strings.h>

static unsigned heapCalls;
#define malloc(...) (heapCalls++, malloc(__VA_ARGS__))
#define calloc(...) (heapCalls++, calloc(__VA_ARGS__))
#define realloc(...) (heapCalls++, realloc(__VA_ARGS__))
#define free(...) (heapCalls++, free(__VA_ARGS__))
#include "prompts/trigger.c"
#undef malloc
#undef calloc
#undef realloc
#undef free

static uint64_t footprint(void) {
    task_vm_info_data_t info;
    mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
    assert(task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &n) == KERN_SUCCESS);
    return info.phys_footprint;
}
static int order(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}
static void cases(void) {
    TriggerRule mail = {.keys = ":sig, :bye", .apps = "mail, chat", .excluded = "chat"};
    TriggerRule other = {.keys = ":SIG", .excluded = "MAIL"};
    assert(!triggerConflicts(&mail, &other) && !triggerConflicts(&other, &mail));
    other = (TriggerRule){.keys = ":sig", .apps = "chat, MAIL"};
    assert(triggerConflicts(&mail, &other));
    other.flags = TriggerOff;
    assert(!triggerConflicts(&mail, &other));
    other = (TriggerRule){.keys = ":byeNow"};
    assert(triggerConflicts(&mail, &other));
    mail.flags = TriggerSpace;
    assert(!triggerConflicts(&mail, &other));
    mail = (TriggerRule){.keys = ":Hi :hi", .flags = TriggerCase};
    assert(!triggerConflicts(&mail, &mail));
    mail.flags = 0;
    assert(triggerConflicts(&mail, &mail));
    TriggerIndex index = {0};
    TriggerBuffer b = {0};
    TriggerRule rule = {.keys = ":é, :x",
                        .apps = "com.apple.Mail, dev.app",
                        .excluded = "dev.app",
                        .flags = TriggerSpace | TriggerCase};
    assert(triggerAllows(&rule, "com.apple.Mail") && !triggerAllows(&rule, "dev.app") &&
           !triggerAllows(&rule, "other"));
    assert(triggerAdd(&index, &rule, 3) && triggerCompile(&index));
    assert(!triggerFeed(&index, &b, ":") && !triggerFeed(&index, &b, "é") && !triggerFeed(&index, &b, "\b"));
    assert(!triggerFeed(&index, &b, "X") && !triggerFeed(&index, &b, " "));
    assert(!triggerFeed(&index, &b, ":") && !triggerFeed(&index, &b, "é") && triggerFeed(&index, &b, " ")->item == 3);
    assert(triggerAdd(&index, &rule, 4) && !triggerCompile(&index));
    triggerFree(&index);
    rule = (TriggerRule){.keys = ":sig :signature"};
    assert(triggerAdd(&index, &rule, 1) && !triggerCompile(&index));
    triggerFree(&index);
}
int main(int argc, char **argv) {
    cases();
    int count = argc > 1 ? atoi(argv[1]) : 0;
    TriggerIndex index = {0};
    uint64_t base = footprint();
    for (int i = 0; i < count; i++) {
        TriggerRule rule = {0};
        snprintf(rule.keys, sizeof rule.keys, ":id%06d", i);
        assert(triggerAdd(&index, &rule, i));
    }
    assert(triggerCompile(&index));
    uint64_t after = footprint();
    struct timespec pause = {0, 500000000};
    uint64_t cpu = clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID);
    nanosleep(&pause, NULL);
    cpu = clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID) - cpu;
    enum { N = 90000 };
    static uint64_t samples[N];
    malloc_statistics_t pre, post;
    char key[32];

    malloc_zone_statistics(NULL, &pre);
    heapCalls = 0;
    for (int i = 0; i < N / 9; i++) {
        int item = count ? (int)(((unsigned)i * 7919u) % (unsigned)count) : 0;
        snprintf(key, sizeof key, ":ID%06d", item);
        TriggerBuffer b = {0};
        for (int j = 0; j < 9; j++) {
            char c[] = {key[j], 0};
            uint64_t t = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW);
            const TriggerEntry *hit = count ? triggerFeed(&index, &b, c) : NULL;
            samples[i * 9 + j] = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) - t;
            if (count)
                assert(j == 8 ? hit && hit->item == item : !hit);
        }
    }
    assert(!heapCalls);
    malloc_zone_statistics(NULL, &post);
    qsort(samples, N, sizeof *samples, order);
    printf("%d footprint %llu -> %llu idle cpu ns %llu live block delta %ld p50/95/99 ns %llu %llu %llu\n", count, base,
           after, cpu, (long)post.blocks_in_use - pre.blocks_in_use, samples[N / 2], samples[N * 95 / 100],
           samples[N * 99 / 100]);
    triggerFree(&index);
}
