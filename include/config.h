#pragma once
#include <Arduino.h>

/**
 * @file config.h
 * @brief Compile-time defaults and SD file paths.
 *
 * These constants are fallback values only.  The site-specific values should be
 * changed through /config.json or remote MQTT configuration once the device is
 * registered to an actual construction site.
 */

static constexpr const char* FW_VERSION = "0.1.1-commented";
static constexpr const char* DEFAULT_DEVICE_NAME = "SITEPULSE-DEMO-001";
static constexpr const char* DEFAULT_SITE_ID = "SITE-DEMO-001";

// SD files used as the local offline database.  CSV is intentionally used for
// the LinkedIn demo because it is easy to inspect on a PC; a production version
// could move to LittleFS/SQLite-style records with CRC per record.
static constexpr const char* FILE_CONFIG       = "/config.json";
static constexpr const char* FILE_WORKERS      = "/workers.csv";
static constexpr const char* FILE_MANAGERS     = "/managers.csv";
static constexpr const char* FILE_SESSIONS     = "/sessions.csv";
static constexpr const char* FILE_PENDING_LOGS = "/pending_logs.csv";
static constexpr const char* FILE_PENDING_EMP  = "/pending_employee_changes.csv";

// Default GPRS and MQTT placeholders. Change later from SD config or portal.
static constexpr const char* DEFAULT_APN = "internet";
static constexpr const char* DEFAULT_GPRS_USER = "";
static constexpr const char* DEFAULT_GPRS_PASS = "";
static constexpr const char* DEFAULT_MQTT_HOST = "broker.example.com";
static constexpr uint16_t DEFAULT_MQTT_PORT = 1883;
static constexpr const char* DEFAULT_MQTT_USER = "device_user";
static constexpr const char* DEFAULT_MQTT_PASS = "device_pass";
static constexpr const char* DEFAULT_API_TOKEN = "CHANGE_ME_DEVICE_TOKEN";

// OTA host allow-list placeholder.  SIM900A/GPRS typically does not provide a
// robust TLS path for large firmware downloads, so this demo keeps OTA guarded
// and disabled until a proper secure downloader is connected.
static constexpr const char* DEFAULT_OTA_HOST_ALLOW = "firmware.example.com";

// FreeRTOS stack sizes.  Connectivity needs more stack due to TinyGSM, MQTT,
// and JSON serialization.
static constexpr uint32_t TASK_STACK_SMALL  = 4096;
static constexpr uint32_t TASK_STACK_MEDIUM = 8192;
static constexpr uint32_t TASK_STACK_LARGE  = 12288;
