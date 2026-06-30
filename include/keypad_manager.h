#pragma once
#include <Arduino.h>

/**
 * @brief 4x4 keypad driver using a PCF8574 I2C expander.
 *
 * The expander is recommended because ESP32 DevKit pin count becomes tight when
 * TFT, RC522, SD, GPS, SIM900A, buzzer, and battery ADC are all connected.
 */
class KeypadManager {
public:
  void begin();
  char getKey();

  /** Blocking text/number input helper used by admin station menus. */
  String readString(const String& prompt, uint8_t maxLen, bool allowAlpha = false, uint32_t timeoutMs = 60000);

  /** Masked PIN entry for manager authentication. */
  String readPin(uint8_t len = 4, uint32_t timeoutMs = 30000);
private:
  char scanPcf8574();
};

extern KeypadManager keypad;
