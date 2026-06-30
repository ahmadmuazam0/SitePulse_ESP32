/**
 * @file ota_manager.cpp
 * @brief OTA policy checks and placeholder for secure ESP32 update flow.
 */

#include "ota_manager.h"
#include "globals.h"
#include "config.h"
#include "battery.h"
#include "display_manager.h"
#include "buzzer.h"
#include <Update.h>

OtaManager otaManager;

/** @brief Keep OTA disabled until a secure backend command path is connected. */
void OtaManager::begin() {
  // OTA command parsing is intentionally not enabled by default.
  // Recommended production flow:
  // 1) backend sends signed manifest to MQTT command topic
  // 2) device checks deviceName/siteId/API token/allowed host/battery
  // 3) device downloads binary over trusted channel
  // 4) device verifies SHA256/signature
  // 5) Update.begin + Update.writeStream + Update.end
  // 6) watchdog confirms boot or rollback flag is kept.
}

/** @brief Apply OTA firewall/policy checks before any firmware download. */
bool OtaManager::isAllowed(const OtaCommand& cmd) {
  if (!cmd.host.equalsIgnoreCase(gConfig.otaAllowedHost)) return false;
  if (gConfig.otaManagerApprovalRequired && !cmd.managerApproved) return false;
  if (battery.percent() < 40) return false;
  if (!cmd.version.length() || !cmd.url.length() || !cmd.sha256.length()) return false;
  return true;
}

/** @brief Placeholder update entry point; intentionally returns false in demo. */
bool OtaManager::performUpdate(const OtaCommand& cmd) {
  // This scaffold keeps OTA guarded but not auto-executed.
  // Reason: SIM900A is GPRS/2G and often lacks practical TLS performance.
  // For production, use a stronger LTE module and implement signed firmware.
  if (!isAllowed(cmd)) {
    display.showStatus("OTA blocked", "Policy failed");
    buzzer.error();
    return false;
  }
  display.showStatus("OTA ready", "Implement downloader", cmd.version);
  return false;
}
