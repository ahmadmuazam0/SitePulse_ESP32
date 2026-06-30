#pragma once
#include <Arduino.h>

/**
 * @brief Battery voltage and percentage estimation using an ADC divider.
 *
 * This is good enough for the demo.  For production, use a fuel gauge IC such
 * as MAX17048/MAX17055 to avoid inaccurate percentage estimates under LTE load.
 */
class BatteryMonitor {
public:
  void begin();
  float voltage();
  uint8_t percent();
};

extern BatteryMonitor battery;
