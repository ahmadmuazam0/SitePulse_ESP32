#pragma once
#include <Arduino.h>

/** @brief Active buzzer feedback patterns for power, success, and errors. */
class Buzzer {
public:
  void begin();
  void beep(uint16_t onMs = 80, uint16_t offMs = 0, uint8_t count = 1);
  void powerOn();
  void success();
  void error();
};

extern Buzzer buzzer;
