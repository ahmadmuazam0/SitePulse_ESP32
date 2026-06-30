/**
 * @file display_manager.cpp
 * @brief TFT display status screens and inactivity sleep handling.
 */

#include "display_manager.h"
#include "globals.h"
#include "pins.h"
#include <TFT_eSPI.h>

DisplayManager display;
static TFT_eSPI tft = TFT_eSPI();

/** @brief Initialize TFT controller and show first awake state. */
void DisplayManager::begin() {
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  lastActivityMs = millis();
  wake();
}

/** @brief Wake display/backlight and reset inactivity timer. */
void DisplayManager::wake() {
  gLcdAwake = true;
  lastActivityMs = millis();
  if (PIN_LCD_BACKLIGHT >= 0) {
    pinMode(PIN_LCD_BACKLIGHT, OUTPUT);
    digitalWrite(PIN_LCD_BACKLIGHT, HIGH);
  }
  tft.writecommand(TFT_DISPON);
}

/** @brief Put TFT/backlight into low-power display-off state. */
void DisplayManager::sleep() {
  gLcdAwake = false;
  if (PIN_LCD_BACKLIGHT >= 0) {
    digitalWrite(PIN_LCD_BACKLIGHT, LOW);
  }
  tft.writecommand(TFT_DISPOFF);
}

/** @brief Called periodically to enforce configurable LCD timeout. */
void DisplayManager::tick() {
  if (gLcdAwake && (millis() - lastActivityMs > gConfig.lcdTimeoutSec * 1000UL)) {
    sleep();
  }
}

/** @brief Boot splash screen. */
void DisplayManager::showBoot(const String& deviceName) {
  wake();
  tft.fillScreen(TFT_BLACK);
  tft.setCursor(8, 20);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.println("SitePulse IoT");
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(8, 55);
  tft.println(deviceName);
  tft.setCursor(8, 90);
  tft.println("Booting...");
}

/** @brief Generic four-line status screen. */
void DisplayManager::showStatus(const String& line1, const String& line2, const String& line3, const String& line4) {
  wake();
  tft.fillScreen(TFT_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(8, 20);  tft.println(line1);
  tft.setCursor(8, 55);  tft.println(line2);
  tft.setCursor(8, 90);  tft.println(line3);
  tft.setCursor(8, 125); tft.println(line4);
}

/** @brief Attendance confirmation screen shown after IN/OUT. */
void DisplayManager::showAttendance(const String& name, const String& state, const String& timeText) {
  wake();
  tft.fillScreen(TFT_BLACK);
  tft.setTextSize(2);
  tft.setCursor(8, 20);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.println(state);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(8, 55);
  tft.println(name);
  tft.setCursor(8, 90);
  tft.println(timeText);
  tft.setCursor(8, 125);
  tft.println(gInternetOnline ? "Online" : "Offline saved");
}

/** @brief Battery status screen. */
void DisplayManager::showBattery(uint8_t percent) {
  wake();
  tft.fillScreen(TFT_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(8, 25);
  tft.printf("Battery: %u%%", percent);
}
