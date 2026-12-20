#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <objc/objc.h>

bool captureActive(void);
void beginCapture(void (*finished)(void), id icon);
void cancelCapture(void);
void beginHistory(void (*finished)(void));
size_t captureStyles(void *out, size_t capacity);
void restoreCaptureStyles(const void *data, size_t size);
