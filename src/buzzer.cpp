/**
 * @file buzzer.cpp
 * @brief Blocking buzzer feedback patterns for demo user interaction.
 */

#include "buzzer.h"
#include "pins.h"

Buzzer buzzer;

/** @brief Initialize active buzzer output. */
void Buzzer::begin() {
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
}

/** @brief Generate a simple blocking beep pattern. */
void Buzzer::beep(uint16_t onMs, uint16_t offMs, uint8_t count) {
  for (uint8_t i = 0; i < count; i++) {
    digitalWrite(PIN_BUZZER, HIGH);
    delay(onMs);
    digitalWrite(PIN_BUZZER, LOW);
    if (offMs) delay(offMs);
  }
}

/** @brief Startup indication. */
void Buzzer::powerOn() { beep(80, 80, 2); }
/** @brief Positive feedback for valid attendance/admin action. */
void Buzzer::success() { beep(70, 60, 1); }
/** @brief Error feedback for invalid card/input/storage failure. */
void Buzzer::error() { beep(200, 100, 3); }
