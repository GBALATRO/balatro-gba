/**
 * @file version.h
 *
 * @brief Game ROM version global var declaration.
 */
#ifndef VERSION_H
#define VERSION_H

#include <tonc_types.h>

#define GBALATRO_VERSION_MAJOR 0
#define GBALATRO_VERSION_MINOR 4
#define GBALATRO_VERSION_PATCH 0

#define GBALATRO_MAKE_VERSION(major, minor, patch) \
    (((u32)(major) << 16) | ((u32)(minor) << 8) | (u32)(patch))

#define GBALATRO_GAME_VERSION \
    GBALATRO_MAKE_VERSION(GBALATRO_VERSION_MAJOR, GBALATRO_VERSION_MINOR, GBALATRO_VERSION_PATCH)

#define GBALATRO_GAME_VERSION_STR "0.4.0"

extern const char gbalatro_version[];

#endif // VERSION_H
