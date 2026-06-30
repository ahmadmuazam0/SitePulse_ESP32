#pragma once
#include <Arduino.h>

/** @brief OTA command manifest received from backend/MQTT in a future version. */
struct OtaCommand {
  String version;
  String url;
  String sha256;
  String host;
  bool managerApproved;
};

/**
 * @brief OTA policy and update scaffold.
 *
 * The current demo intentionally blocks automatic firmware downloads.  It shows
 * the correct safety gates: allowed host, firmware hash, manager approval, and
 * minimum battery level.  A production version should add signed manifests,
 * HTTPS-capable modem/transport, and ESP32 rollback confirmation.
 */
class OtaManager {
public:
  void begin();
  bool isAllowed(const OtaCommand& cmd);
  bool performUpdate(const OtaCommand& cmd);
};

extern OtaManager otaManager;
