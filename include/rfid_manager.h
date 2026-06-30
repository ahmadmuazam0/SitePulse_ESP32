#pragma once
#include <Arduino.h>

/**
 * @brief RC522 RFID reader wrapper.
 *
 * Returns uppercase UID strings so worker/manager matching is consistent with
 * the CSV records stored on the SD card and records provisioned from the portal.
 */
class RfidManager {
public:
  void begin();
  bool readUid(String& uidOut);
};

extern RfidManager rfid;
