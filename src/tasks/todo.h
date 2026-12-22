#pragma once
#include <stdbool.h>
#include <stddef.h>
typedef struct {
    const char *text;
    size_t start, end;
    char priority, due[11], created[11], completed[11];
    bool done;
} Todo;
typedef struct {
    char *raw, *split;
    Todo *rows, **results;
    size_t count, active, completed;
    bool exists;
} TodoFile;
bool todoDate(const char *s);
void todoDay(char out[11], int offset);
bool todoRead(const char *path, TodoFile *file);
void todoFree(TodoFile *file);
void todoFilter(TodoFile *file, const char *query, bool byDate);
char *todoCompletedLabel(const Todo *row);
char *todoToggle(const Todo *row);
char *todoChange(const TodoFile *file, const Todo *row, const char *replacement, bool archive);
bool todoWrite(const char *path, const TodoFile *file, const char *next);
bool todoArchive(const char *path, const TodoFile *file);
