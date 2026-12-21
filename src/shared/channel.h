#pragma once

#ifdef ORBIT_LOCAL
#define ORBIT_NAME "Orbit Local"
#define CONFIG_SUFFIX "/local"
#define OTHER_ID "local.orbit.manager"
#define OTHER_NAME "Orbit"
#define ORBIT_INSTALLABLE 0
#else
#define CONFIG_SUFFIX ""
#define ORBIT_NAME "Orbit"
#define OTHER_ID "local.orbit.local"
#define OTHER_NAME "Orbit Local"
#define UPDATE_TITLE "Check for Updates…"
#endif

#ifndef ORBIT_INSTALLABLE
#define ORBIT_INSTALLABLE 1
#endif
