/**
 * @file keypad_manager.cpp
 * @brief 4x4 keypad scanning through PCF8574 I2C expander.
 */

#include "keypad_manager.h"
#include "pins.h"
#include "display_manager.h"
#include "buzzer.h"
#include <Wire.h>

KeypadManager keypad;

// PCF8574 wiring assumption:
// P0-P3 = rows R1-R4, P4-P7 = columns C1-C4.
// Keys: * = backspace, # = enter.
static const char KEYMAP[4][4] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};

/** @brief Initialize I2C and release all PCF8574 pins high. */
void KeypadManager::begin() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.beginTransmission(KEYPAD_I2C_ADDR);
  Wire.write(0xFF);
  Wire.endTransmission();
}

/** @brief Matrix scan: drive one row low, read column inputs, debounce. */
char KeypadManager::scanPcf8574() {
  for (uint8_t row = 0; row < 4; row++) {
    uint8_t out = 0xFF;
    out &= ~(1 << row); // drive selected row low
    Wire.beginTransmission(KEYPAD_I2C_ADDR);
    Wire.write(out);
    if (Wire.endTransmission() != 0) return 0;
    delayMicroseconds(500);
    Wire.requestFrom(KEYPAD_I2C_ADDR, static_cast<uint8_t>(1));
    if (!Wire.available()) continue;
    uint8_t val = Wire.read();
    for (uint8_t col = 0; col < 4; col++) {
      if (!(val & (1 << (col + 4)))) {
        Wire.beginTransmission(KEYPAD_I2C_ADDR);
        Wire.write(0xFF);
        Wire.endTransmission();
        delay(180); // debounce and repeat limit
        return KEYMAP[row][col];
      }
    }
  }
  Wire.beginTransmission(KEYPAD_I2C_ADDR);
  Wire.write(0xFF);
  Wire.endTransmission();
  return 0;
}

/** @brief Return one debounced key or 0 if no key is pressed. */
char KeypadManager::getKey() {
#if USE_KEYPAD_EXPANDER
  return scanPcf8574();
#else
  return 0;
#endif
}

/** @brief Blocking keypad text entry helper used by admin flows. */
String KeypadManager::readString(const String& prompt, uint8_t maxLen, bool allowAlpha, uint32_t timeoutMs) {
  String input;
  uint32_t start = millis();
  display.showStatus(prompt, "#=OK  *=DEL", input);
  while (millis() - start < timeoutMs) {
    char k = getKey();
    if (!k) { delay(20); continue; }
    display.wake();
    if (k == '#') {
      buzzer.success();
      return input;
    }
    if (k == '*') {
      if (input.length()) input.remove(input.length() - 1);
    } else if (input.length() < maxLen) {
      if (allowAlpha) {
        // Simple keypad text mode: A/B/C/D become letters A/B/C/D; numbers remain numbers.
        // For real product, use portal for full names; keypad is best for worker ID/rate/PIN.
        input += k;
      } else if (isDigit(k) || k == 'A' || k == 'B' || k == 'C' || k == 'D') {
        input += k;
      }
    }
    display.showStatus(prompt, "#=OK  *=DEL", input);
  }
  return input;
}

/** @brief Blocking masked PIN entry. */
String KeypadManager::readPin(uint8_t len, uint32_t timeoutMs) {
  String input;
  uint32_t start = millis();
  display.showStatus("Enter Manager PIN", "#=OK  *=DEL", "");
  while (millis() - start < timeoutMs) {
    char k = getKey();
    if (!k) { delay(20); continue; }
    if (k == '#') return input;
    if (k == '*') {
      if (input.length()) input.remove(input.length() - 1);
    } else if (isDigit(k) && input.length() < len) {
      input += k;
    }
    String stars;
    for (uint8_t i = 0; i < input.length(); i++) stars += '*';
    display.showStatus("Enter Manager PIN", "#=OK  *=DEL", stars);
  }
  return input;
}
