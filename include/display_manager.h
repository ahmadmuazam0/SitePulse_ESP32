#pragma once
#include <Arduino.h>

/**
 * @brief Small TFT UI wrapper.
 *
 * The firmware deliberately keeps display logic simple: the display is only a
 * status/feedback surface.  Business logic stays in AttendanceManager and
 * StorageManager so the LCD can be replaced later without touching payroll
 * rules or sync logic.
 */
class DisplayManager {
public:
  void begin();
  void tick();       ///< Called periodically to apply LCD inactivity timeout.
  void wake();       ///< Turn display/backlight on and refresh activity timer.
  void sleep();      ///< Turn display/backlight off to save battery.
  void showBoot(const String& deviceName);
  void showStatus(const String& line1, const String& line2 = "", const String& line3 = "", const String& line4 = "");
  void showAttendance(const String& name, const String& state, const String& timeText);
  void showBattery(uint8_t percent);
private:
  uint32_t lastActivityMs = 0;
};

extern DisplayManager display;
