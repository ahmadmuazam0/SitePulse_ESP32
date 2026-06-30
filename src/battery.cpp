/**
 * @file battery.cpp
 * @brief Battery voltage and simple percentage estimation through ADC divider.
 */

#include "battery.h"
#include "pins.h"

BatteryMonitor battery;

// Adjust these values for your real voltage divider and battery chemistry.
static constexpr float ADC_REF = 3.3f;
static constexpr float ADC_MAX = 4095.0f;
static constexpr float DIVIDER_RATIO = 2.0f; // Example: 100k/100k divider. Vbat = Vadc * 2.
static constexpr float BAT_EMPTY = 3.20f;
static constexpr float BAT_FULL  = 4.20f;

/** @brief Configure ADC resolution and input pin. */
void BatteryMonitor::begin() {
  analogReadResolution(12);
  pinMode(PIN_BATTERY_ADC, INPUT);
}

/** @brief Average multiple ADC samples to reduce noise from LTE current spikes. */
float BatteryMonitor::voltage() {
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) {
    sum += analogRead(PIN_BATTERY_ADC);
    delay(2);
  }
  float adc = sum / 16.0f;
  return (adc / ADC_MAX) * ADC_REF * DIVIDER_RATIO;
}

/** @brief Convert measured voltage to approximate Li-ion percentage. */
uint8_t BatteryMonitor::percent() {
  float v = voltage();
  float p = (v - BAT_EMPTY) * 100.0f / (BAT_FULL - BAT_EMPTY);
  if (p < 0) p = 0;
  if (p > 100) p = 100;
  return static_cast<uint8_t>(p + 0.5f);
}
