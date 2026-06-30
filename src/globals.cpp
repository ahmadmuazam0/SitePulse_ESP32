/**
 * @file globals.cpp
 * @brief Definitions for shared application configuration, queues, and flags.
 */

#include "globals.h"

SiteConfig gConfig;
QueueHandle_t gAttendanceQueue = nullptr;
QueueHandle_t gSyncRequestQueue = nullptr;
volatile bool gInternetOnline = false;
volatile bool gLcdAwake = true;
