#pragma once
#include <stdbool.h>
#include <stddef.h>

enum { TriggerBytes = 64, TriggerCase = 1, TriggerWord = 2, TriggerSpace = 4, TriggerOff = 8 };
typedef struct {
    char keys[128], apps[128], excluded[128];
    unsigned flags;
} TriggerRule;

typedef struct {
    char key[TriggerBytes];
    unsigned flags;
    int item;
} TriggerEntry;

typedef struct {
    TriggerEntry *entries;
    size_t count, capacity;
    bool starts[256];
} TriggerIndex;

typedef struct {
    char bytes[TriggerBytes + 1];
    size_t length;
} TriggerBuffer;

bool triggerAllows(const TriggerRule *rule, const char *bundle);
bool triggerAdd(TriggerIndex *index, const TriggerRule *rule, int item);
bool triggerCompile(TriggerIndex *index);
void triggerFree(TriggerIndex *index);
const TriggerEntry *triggerFeed(const TriggerIndex *index, TriggerBuffer *buffer, const char *scalar);
bool triggerScopesOverlap(const TriggerRule *a, const TriggerRule *b);
bool triggerConflicts(const TriggerRule *a, const TriggerRule *b);
