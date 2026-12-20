#pragma once
#include <stdbool.h>

bool captureRunning(void);
void stopCaptureWorker(void);
// On success the main queue receives one completion after the child exits.
bool spawnCaptureWorker(void (*finished)(void));
int runCaptureWorker(void);
