#pragma once
#include <Arduino.h>
#include "models.h"

/**
 * @file globals.h
 * @brief Small set of global runtime objects shared between FreeRTOS tasks.
 *
 * The code keeps globals limited to configuration, queues, and coarse status
 * flags.  Hardware ownership remains inside each manager class to reduce
 * coupling and make later refactoring easier.
 */

extern SiteConfig gConfig;
extern QueueHandle_t gAttendanceQueue;
extern QueueHandle_t gSyncRequestQueue;
extern volatile bool gInternetOnline;
extern volatile bool gLcdAwake;

/** @brief Message sent by RFID/manual input tasks to the attendance task. */
struct AttendanceEventMsg {
  char rfidUid[24];
  char source[16]; // RFID or KEYPAD.
};

/** @brief Lightweight request used to wake the connectivity task for sync. */
struct SyncRequestMsg {
  char reason[32];
};
