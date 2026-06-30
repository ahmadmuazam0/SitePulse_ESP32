/**
 * @file main.cpp
 * @brief Application entry point and FreeRTOS task wiring for SitePulse demo.
 *
 * Architecture:
 * - setup() initializes hardware managers and creates queues/tasks.
 * - RFID and keypad tasks only collect input; they do not calculate attendance.
 * - Attendance task owns worker state transitions and SD logging.
 * - Connectivity task owns modem/MQTT sync and deletes queued rows only after
 *   publish success in this demo scaffold.
 * - Battery/UI tasks run periodically and keep power behavior isolated.
 *
 * This separation is intentional: it keeps field-event capture responsive even
 * when the SIM900A modem is slow or temporarily offline.
 */

#include <Arduino.h>
#include <SPI.h>
#include "pins.h"
#include "config.h"
#include "globals.h"
#include "storage.h"
#include "display_manager.h"
#include "buzzer.h"
#include "battery.h"
#include "keypad_manager.h"
#include "rfid_manager.h"
#include "gps_manager.h"
#include "connectivity.h"
#include "attendance.h"
#include "ota_manager.h"

static void taskRfid(void* pv);
static void taskKeypad(void* pv);
static void taskAttendance(void* pv);
static void taskConnectivity(void* pv);
static void taskUiPower(void* pv);
static void taskBattery(void* pv);

/**
 * @brief Initialize hardware managers and create FreeRTOS tasks.
 */
void setup() {
  Serial.begin(115200);
  delay(300);

  // Bring up user feedback first so boot failures are visible/audible.
  buzzer.begin();
  buzzer.powerOn();

  // One shared VSPI bus is used by TFT, RC522, and SD. Each device has its own CS.
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);

  battery.begin();
  display.begin();
  display.showBoot(DEFAULT_DEVICE_NAME);

  // SD is mandatory because offline attendance is a core product requirement.
  if (!storage.begin()) {
    display.showStatus("SD init failed", "Check wiring/CS", "Device halted");
    buzzer.error();
    while (true) delay(1000);
  }

  if (!storage.loadConfig(gConfig)) {
    display.showStatus("Config error", "Using defaults");
  }

  display.showBoot(gConfig.deviceName);

  keypad.begin();
  rfid.begin();
  gpsManager.begin();
  connectivity.begin();
  attendance.begin();
  otaManager.begin();

  // Queues decouple fast input capture from slower attendance/storage/sync work.
  gAttendanceQueue = xQueueCreate(12, sizeof(AttendanceEventMsg));
  gSyncRequestQueue = xQueueCreate(8, sizeof(SyncRequestMsg));

  if (!gAttendanceQueue || !gSyncRequestQueue) {
    display.showStatus("Queue init failed", "Restart device");
    buzzer.error();
    while (true) delay(1000);
  }

  xTaskCreatePinnedToCore(taskRfid,         "rfid",         TASK_STACK_SMALL,   nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(taskKeypad,       "keypad",       TASK_STACK_SMALL,   nullptr, 1, nullptr, 1);
  xTaskCreatePinnedToCore(taskAttendance,   "attendance",   TASK_STACK_MEDIUM,  nullptr, 3, nullptr, 1);
  xTaskCreatePinnedToCore(taskConnectivity, "connectivity", TASK_STACK_LARGE,   nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(taskUiPower,      "ui",           TASK_STACK_SMALL,   nullptr, 1, nullptr, 1);
  xTaskCreatePinnedToCore(taskBattery,      "battery",      TASK_STACK_SMALL,   nullptr, 1, nullptr, 0);

  display.showStatus("Ready", gConfig.deviceName, "Tap card or press A");
}

// Arduino loop is intentionally idle; application logic runs in FreeRTOS tasks.
void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}

/**
 * @brief Poll RC522 reader and push RFID UID events into the attendance queue.
 *
 * Keep this task lightweight.  It should never touch SD, modem, or wage logic.
 */
static void taskRfid(void* pv) {
  String uid;
  while (true) {
    if (rfid.readUid(uid)) {
      AttendanceEventMsg msg{};
      strncpy(msg.rfidUid, uid.c_str(), sizeof(msg.rfidUid) - 1);
      strncpy(msg.source, "RFID", sizeof(msg.source) - 1);
      xQueueSend(gAttendanceQueue, &msg, pdMS_TO_TICKS(100));
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

/**
 * @brief Handle front-panel keypad shortcuts.
 *
 * A = manual worker ID, B = battery screen, C = manual sync, D = device status.
 */
static void taskKeypad(void* pv) {
  while (true) {
    char k = keypad.getKey();
    if (k) {
      display.wake();
      if (k == 'A') {
        String id = keypad.readString("Manual Worker ID", 16, true, 30000);
        if (id.length()) attendance.processManualWorkerId(id);
      } else if (k == 'B') {
        display.showBattery(battery.percent());
      } else if (k == 'C') {
        SyncRequestMsg req{};
        strncpy(req.reason, "manual_sync", sizeof(req.reason) - 1);
        xQueueSend(gSyncRequestQueue, &req, 0);
        display.showStatus("Sync requested");
      } else if (k == 'D') {
        display.showStatus("Device", gConfig.deviceName, gInternetOnline ? "Online" : "Offline", String("FW ") + FW_VERSION);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(80));
  }
}

/**
 * @brief Serialize attendance decisions in one task.
 *
 * This avoids race conditions if RFID/manual input arrive close together.
 */
static void taskAttendance(void* pv) {
  AttendanceEventMsg msg{};
  while (true) {
    if (xQueueReceive(gAttendanceQueue, &msg, portMAX_DELAY) == pdTRUE) {
      attendance.processRfidTap(String(msg.rfidUid));
    }
  }
}

/**
 * @brief Own cellular modem, MQTT loop, pending file sync, and heartbeat.
 *
 * SIM900A operations can block/retry, so connectivity stays on its own task.
 */
static void taskConnectivity(void* pv) {
  uint32_t lastHeartbeat = 0;
  while (true) {
    connectivity.loop();

    SyncRequestMsg req{};
    bool syncNow = false;
    if (xQueueReceive(gSyncRequestQueue, &req, pdMS_TO_TICKS(1000)) == pdTRUE) {
      syncNow = true;
    }

    if (syncNow || storage.fileHasData(FILE_PENDING_LOGS) || storage.fileHasData(FILE_PENDING_EMP)) {
      connectivity.syncPendingFiles();
      connectivity.requestSleep();
    }

    if (millis() - lastHeartbeat > 10UL * 60UL * 1000UL) {
      connectivity.publishHeartbeat();
      lastHeartbeat = millis();
      connectivity.requestSleep();
    }

    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

/** @brief Apply LCD inactivity timeout once per second. */
static void taskUiPower(void* pv) {
  while (true) {
    display.tick();
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

/** @brief Publish real-time battery percentage at configured interval. */
static void taskBattery(void* pv) {
  uint32_t lastPost = 0;
  while (true) {
    if (millis() - lastPost > gConfig.batteryPostIntervalSec * 1000UL) {
      connectivity.publishBattery(battery.percent());
      lastPost = millis();
      connectivity.requestSleep();
    }
    vTaskDelay(pdMS_TO_TICKS(5000));
  }
}
