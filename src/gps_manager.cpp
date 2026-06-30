/**
 * @file gps_manager.cpp
 * @brief NEO-6M GPS capture wrapper used only during attendance events.
 */

#include "gps_manager.h"
#include "pins.h"
#include <TinyGPSPlus.h>

GpsManager gpsManager;
static TinyGPSPlus gps;
static HardwareSerial gpsSerial(1);

/** @brief Initialize GPS UART; optional enable pin is kept off until capture. */
void GpsManager::begin() {
  if (PIN_GPS_ENABLE >= 0) {
    pinMode(PIN_GPS_ENABLE, OUTPUT);
    digitalWrite(PIN_GPS_ENABLE, LOW);
  }
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
}

/** @brief Try to capture a recent GPS fix within timeout. */
GpsFix GpsManager::capture(uint32_t timeoutMs) {
  if (PIN_GPS_ENABLE >= 0) {
    digitalWrite(PIN_GPS_ENABLE, HIGH);
  }
  uint32_t start = millis();
  GpsFix fix{false, 0, 0};
  while (millis() - start < timeoutMs) {
    while (gpsSerial.available()) gps.encode(gpsSerial.read());
    if (gps.location.isValid() && gps.location.age() < 5000) {
      fix.valid = true;
      fix.lat = gps.location.lat();
      fix.lng = gps.location.lng();
      break;
    }
    delay(20);
  }
  if (PIN_GPS_ENABLE >= 0) {
    digitalWrite(PIN_GPS_ENABLE, LOW);
  }
  return fix;
}

/** @brief Power down GPS if an enable pin is available. */
void GpsManager::sleep() {
  if (PIN_GPS_ENABLE >= 0) {
    digitalWrite(PIN_GPS_ENABLE, LOW);
  }
}
