#pragma once
#include <Arduino.h>

/** @brief GPS location fix returned for an attendance event. */
struct GpsFix {
  bool valid;
  double lat;
  double lng;
};

/**
 * @brief NEO-6M GPS wrapper.
 *
 * GPS is captured only during attendance events to reduce power consumption.
 * If no valid fix is available within the timeout, the attendance event still
 * succeeds with lat/lng = 0 so worker attendance is not blocked by GPS issues.
 */
class GpsManager {
public:
  void begin();
  GpsFix capture(uint32_t timeoutMs = 8000);
  void sleep();
};

extern GpsManager gpsManager;
