/**
 * @file connectivity.cpp
 * @brief SIM900A/GPRS + MQTT communication layer.
 *
 * SIM900A is used for the LinkedIn demo.  It is GSM/GPRS, not LTE.  The class
 * hides modem details so the same upper-level firmware can later migrate to an
 * LTE module such as SIM7600, A7670, or EC200U.
 */

#include "connectivity.h"
#include "globals.h"
#include "config.h"
#include "storage.h"
#include "battery.h"
#include "pins.h"
#include <TinyGsmClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

ConnectivityManager connectivity;
static HardwareSerial modemSerial(2);
static TinyGsm modem(modemSerial);
static TinyGsmClient gsmClient(modem);
static PubSubClient mqtt(gsmClient);

/** Build per-device MQTT topic: sitepulse/<deviceName>/<suffix>. */
static String deviceTopic(const String& suffix) {
  return String("sitepulse/") + gConfig.deviceName + "/" + suffix;
}

/**
 * @brief Handle downlink commands from portal.
 *
 * Current supported topics:
 * - .../config: update shift/rule/display settings and save to SD.
 * - .../workers/upsert: cache or update worker record for offline use.
 */
static void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String t(topic);
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += static_cast<char>(payload[i]);

  if (t.endsWith("/config")) {
    JsonDocument doc;
    if (deserializeJson(doc, msg) == DeserializationError::Ok) {
      if (doc["shiftStart"].is<const char*>()) gConfig.shiftStart = doc["shiftStart"].as<const char*>();
      if (doc["shiftEnd"].is<const char*>()) gConfig.shiftEnd = doc["shiftEnd"].as<const char*>();
      if (doc["graceMinutes"].is<int>()) gConfig.graceMinutes = doc["graceMinutes"].as<int>();
      if (doc["overtimeGraceMinutes"].is<int>()) gConfig.overtimeGraceMinutes = doc["overtimeGraceMinutes"].as<int>();
      if (doc["fixedLateDeduction"].is<float>()) gConfig.fixedLateDeduction = doc["fixedLateDeduction"].as<float>();
      if (doc["lcdTimeoutSec"].is<int>()) gConfig.lcdTimeoutSec = doc["lcdTimeoutSec"].as<int>();
      storage.saveConfig(gConfig);
    }
  }

  // Worker download/update from portal.
  if (t.endsWith("/workers/upsert")) {
    JsonDocument doc;
    if (deserializeJson(doc, msg) == DeserializationError::Ok) {
      Worker w;
      w.workerId = doc["workerId"] | "";
      w.name = doc["name"] | "";
      w.rfidUid = doc["rfidUid"] | "";
      w.hourlyRate = doc["hourlyRate"] | 0.0;
      w.active = doc["active"] | true;
      if (w.workerId.length() && w.rfidUid.length()) storage.upsertWorker(w);
    }
  }

  // Managers are normally provisioned from portal. For demo, edit /managers.csv.
  // OTA command is handled by OtaManager in a future endpoint/command layer.
}

/** @brief Initialize modem UART and MQTT client callback/buffer. */
void ConnectivityManager::begin() {
  if (PIN_MODEM_PWRKEY >= 0) {
    pinMode(PIN_MODEM_PWRKEY, OUTPUT);
    digitalWrite(PIN_MODEM_PWRKEY, HIGH);
  }
  if (PIN_MODEM_RESET >= 0) {
    pinMode(PIN_MODEM_RESET, OUTPUT);
    digitalWrite(PIN_MODEM_RESET, HIGH);
  }
  modemSerial.begin(MODEM_BAUD, SERIAL_8N1, PIN_MODEM_RX, PIN_MODEM_TX);
  mqtt.setCallback(mqttCallback);
  mqtt.setBufferSize(1024);
}

/**
 * @brief Bring up SIM900A GPRS connection.
 *
 * Returns false without modifying pending files if network/APN is unavailable.
 */
bool ConnectivityManager::connectInternet() {
  if (modem.isGprsConnected()) {
    gInternetOnline = true;
    return true;
  }
  if (!modemReady) {
    modem.restart();
    modemReady = true;
  }
  if (!modem.waitForNetwork(15000L)) {
    gInternetOnline = false;
    return false;
  }
  if (!modem.gprsConnect(gConfig.apn.c_str(), gConfig.gprsUser.c_str(), gConfig.gprsPass.c_str())) {
    gInternetOnline = false;
    return false;
  }
  gInternetOnline = true;
  return true;
}

/** @brief Connect to MQTT broker and subscribe to device command topics. */
bool ConnectivityManager::connectMqtt() {
  if (mqtt.connected()) return true;
  if (!connectInternet()) return false;
  mqtt.setServer(gConfig.mqttHost.c_str(), gConfig.mqttPort);
  String clientId = gConfig.deviceName + "-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  bool ok = mqtt.connect(clientId.c_str(), gConfig.mqttUser.c_str(), gConfig.mqttPass.c_str());
  if (ok) {
    mqtt.subscribe(deviceTopic("config").c_str());
    mqtt.subscribe(deviceTopic("workers/upsert").c_str());
    mqtt.subscribe(deviceTopic("ota/command").c_str());
  }
  return ok;
}

/** @brief Publish one MQTT message after ensuring GPRS + MQTT are connected. */
bool ConnectivityManager::publish(const String& topic, const String& payload, bool retained) {
  if (!connectMqtt()) return false;
  return mqtt.publish(topic.c_str(), payload.c_str(), retained);
}

/** @brief Service MQTT client when connected. */
void ConnectivityManager::loop() {
  if (mqtt.connected()) mqtt.loop();
}

bool ConnectivityManager::online() const {
  return gInternetOnline && mqtt.connected();
}

/** @brief Publish device health/status payload. */
void ConnectivityManager::publishHeartbeat() {
  JsonDocument doc;
  doc["type"] = "heartbeat";
  doc["device"] = gConfig.deviceName;
  doc["site"] = gConfig.siteId;
  doc["fw"] = FW_VERSION;
  doc["battery"] = battery.percent();
  doc["freeHeap"] = ESP.getFreeHeap();
  String payload;
  serializeJson(doc, payload);
  publish(deviceTopic("heartbeat"), payload, false);
}

/** @brief Publish real-time battery percentage without keeping historical log. */
void ConnectivityManager::publishBattery(uint8_t percent) {
  JsonDocument doc;
  doc["type"] = "battery";
  doc["device"] = gConfig.deviceName;
  doc["site"] = gConfig.siteId;
  doc["percent"] = percent;
  String payload;
  serializeJson(doc, payload);
  publish(deviceTopic("battery"), payload, false);
}

/**
 * @brief Upload pending attendance and employee-change queues.
 *
 * Demo ACK rule: remove line after mqtt.publish() returns true.
 * Production ACK rule: backend should publish/return an application-level ACK
 * containing a record hash/sequence before removeFirstLine() is called.
 */
void ConnectivityManager::syncPendingFiles() {
  if (!connectMqtt()) return;

  String line;
  while (storage.readFirstPendingLine(FILE_PENDING_LOGS, line)) {
    JsonDocument doc;
    doc["raw"] = line;
    doc["device"] = gConfig.deviceName;
    doc["site"] = gConfig.siteId;
    doc["token"] = gConfig.apiToken;
    String payload;
    serializeJson(doc, payload);
    bool ok = publish(deviceTopic("attendance"), payload, false);
    if (!ok) break;
    // For real backend, wait for app-level ACK before deleting.
    // Demo behavior: delete only after mqtt.publish returns true.
    storage.removeFirstLine(FILE_PENDING_LOGS);
    mqtt.loop();
    delay(50);
  }

  while (storage.readFirstPendingLine(FILE_PENDING_EMP, line)) {
    JsonDocument doc;
    doc["raw"] = line;
    doc["device"] = gConfig.deviceName;
    doc["site"] = gConfig.siteId;
    doc["token"] = gConfig.apiToken;
    String payload;
    serializeJson(doc, payload);
    bool ok = publish(deviceTopic("employee_changes"), payload, false);
    if (!ok) break;
    storage.removeFirstLine(FILE_PENDING_EMP);
    mqtt.loop();
    delay(50);
  }
}

/** @brief Disconnect modem after sync to reduce battery drain. */
void ConnectivityManager::requestSleep() {
  if (mqtt.connected()) mqtt.disconnect();
  if (modem.isGprsConnected()) modem.gprsDisconnect();
  modem.sleepEnable(true);
  gInternetOnline = false;
}
