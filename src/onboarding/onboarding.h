#pragma once
#include "orbit.h"

typedef enum { SetupFirstLaunch, SetupAfterInstall, SetupPreview, SetupAccessOnly, SetupReplay } SetupMode;

typedef struct {
    SetupMode mode;
    Config *config;
    const char *configPath; // NULL when no configuration file was found.
    bool validFile;
    bool loginEnabled;
    bool sessionOnly;
    long retentionDays;
} SetupRequest;

typedef struct {
    bool accepted;
    bool preferStarter; // Explicit choice to ignore an existing file.
    bool automatic;
    bool login;
    bool saveClipboard;
} SetupResult;

// Returned binding belongs to config and is valid until reload.
const Binding *practiceBinding(const Config *config, const char *commandName, const char *name);

// Runs on the main thread. A configuration choice loads the supplied config for the tutorial.
// The caller decides whether to persist choices and start the manager.
SetupResult runOnboarding(SetupRequest request);
// Consume global shortcuts during replay, including those unrelated to practice.
bool onboardingHandlesKey(const Binding *binding);

bool matchingTranslocatedCopy(const char *sourcePath, const char *destinationPath);
bool reopenInstalledOrbit(void);
