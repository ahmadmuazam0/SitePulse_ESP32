#pragma once
#include <Arduino.h>

// ESP32 DevKit pin plan for SPI TFT + RC522 + SD + SIM900A + GPS.
// NOTE: This design uses an I2C PCF8574 module for the 4x4 keypad to avoid
// boot-strap pin problems and pin shortage on ESP32 DevKit.

// Shared VSPI bus: TFT, RC522 RFID, and SD card share SCK/MISO/MOSI.
static constexpr uint8_t PIN_SPI_SCK  = 18;
static constexpr uint8_t PIN_SPI_MISO = 19;
static constexpr uint8_t PIN_SPI_MOSI = 23;

// RC522 RFID
static constexpr uint8_t PIN_RFID_CS  = 27;
static constexpr uint8_t PIN_RFID_RST = 33;

// SPI microSD card module
static constexpr uint8_t PIN_SD_CS = 13;

// SPI TFT display pins are also defined in platformio.ini for TFT_eSPI.
static constexpr uint8_t PIN_TFT_CS  = 32;
static constexpr uint8_t PIN_TFT_DC  = 25;
static constexpr uint8_t PIN_TFT_RST = 26;

// I2C keypad expander, PCF8574 recommended. Address often 0x20 or 0x27.
static constexpr uint8_t PIN_I2C_SDA = 21;
static constexpr uint8_t PIN_I2C_SCL = 22;
static constexpr uint8_t KEYPAD_I2C_ADDR = 0x20;

// GPS NEO-6M: connect GPS TX -> ESP32 GPIO34. GPS RX is not required.
static constexpr int PIN_GPS_RX = 34;
static constexpr int PIN_GPS_TX = -1;
static constexpr uint32_t GPS_BAUD = 9600;

// SIM900A modem UART. ESP32 TX -> SIM900 RX, SIM900 TX -> ESP32 RX.
static constexpr int PIN_MODEM_RX = 35;
static constexpr int PIN_MODEM_TX = 17;
static constexpr int PIN_MODEM_PWRKEY = 4;    // Optional, set to -1 if not used.
static constexpr int PIN_MODEM_RESET  = -1;   // Optional.
static constexpr uint32_t MODEM_BAUD = 9600;

// Battery voltage divider input.
static constexpr uint8_t PIN_BATTERY_ADC = 36;

// Active buzzer.
static constexpr uint8_t PIN_BUZZER = 14;

// Optional external enable pins. Set to -1 if hardware does not support it.
static constexpr int PIN_GPS_ENABLE = -1;
static constexpr int PIN_LCD_BACKLIGHT = -1;

// If you absolutely do not want PCF8574 keypad expander, define USE_DIRECT_KEYPAD=1
// and remap safe pins in KeypadManager. PCF8574 is strongly recommended.
#define USE_KEYPAD_EXPANDER 1
