#pragma once

#ifdef ORBIT_DEV
#define ORBIT_NAME "Orbit Dev"
#define OTHER_ID "local.orbit.manager"
#define OTHER_NAME "Orbit"
#define UPDATE_TITLE "Check for Dev Updates…"
#else
#define ORBIT_NAME "Orbit"
#define OTHER_ID "local.orbit.dev"
#define OTHER_NAME "Orbit Dev"
#define UPDATE_TITLE "Check for Updates…"
#endif
