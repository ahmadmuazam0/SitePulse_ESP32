/**
 * @file storage.cpp
 * @brief SD-card local database and offline sync queue implementation.
 *
 * The device is designed to work when cellular connectivity is unavailable.
 * Attendance, employee additions, active sessions, managers, and configuration
 * are persisted on the SD card.  Queue files keep pending rows until the
 * connectivity layer successfully publishes them.
 *
 * Demo note: CSV is used for readability.  For production, add CRC per row,
 * atomic rename patterns, brownout protection, and wear strategy.
 */

#include "storage.h"
#include "config.h"
#include "pins.h"
#include <SD.h>
#include <ArduinoJson.h>

StorageManager storage;

static String fieldAt(const String& line, int index) {
  int start = 0;
  int current = 0;
  for (int i = 0; i <= line.length(); i++) {
    if (i == line.length() || line[i] == ',') {
      if (current == index) return line.substring(start, i);
      current++;
      start = i + 1;
    }
  }
  return "";
}

static String csvSafe(String s) {
  s.replace(",", " ");
  s.replace("\n", " ");
  s.replace("\r", " ");
  return s;
}

/**
 * @brief Mount SD card and create missing default database files.
 */
bool StorageManager::begin() {
  if (!SD.begin(PIN_SD_CS)) {
    return false;
  }
  ensureDefaultFiles();
  return true;
}

/**
 * @brief Create first-boot config and CSV files if SD card is blank.
 */
void StorageManager::ensureDefaultFiles() {
  if (!SD.exists(FILE_CONFIG)) {
    SiteConfig cfg;
    cfg.deviceName = DEFAULT_DEVICE_NAME;
    cfg.siteId = DEFAULT_SITE_ID;
    cfg.apn = DEFAULT_APN;
    cfg.gprsUser = DEFAULT_GPRS_USER;
    cfg.gprsPass = DEFAULT_GPRS_PASS;
    cfg.mqttHost = DEFAULT_MQTT_HOST;
    cfg.mqttPort = DEFAULT_MQTT_PORT;
    cfg.mqttUser = DEFAULT_MQTT_USER;
    cfg.mqttPass = DEFAULT_MQTT_PASS;
    cfg.apiToken = DEFAULT_API_TOKEN;
    cfg.shiftStart = "08:00";
    cfg.shiftEnd = "17:00";
    cfg.graceMinutes = 15;
    cfg.overtimeGraceMinutes = 15;
    cfg.halfDayMinHours = 4.0f;
    cfg.fullDayHours = 8.0f;
    cfg.fixedLateDeduction = 100.0f;
    cfg.lcdTimeoutSec = 30;
    cfg.batteryPostIntervalSec = 1800;
    cfg.managerPin = "1234";
    cfg.otaAllowedHost = DEFAULT_OTA_HOST_ALLOW;
    cfg.otaManagerApprovalRequired = true;
    saveConfig(cfg);
  }
  if (!SD.exists(FILE_WORKERS)) {
    File f = SD.open(FILE_WORKERS, FILE_WRITE);
    f.println("worker_id,name,rfid_uid,hourly_rate,active");
    f.close();
  }
  if (!SD.exists(FILE_MANAGERS)) {
    File f = SD.open(FILE_MANAGERS, FILE_WRITE);
    f.println("name,rfid_uid,active");
    f.println("Site Manager,FFFFFFFF,true"); // Replace by portal/config/manual SD edit.
    f.close();
  }
  if (!SD.exists(FILE_SESSIONS)) {
    File f = SD.open(FILE_SESSIONS, FILE_WRITE);
    f.println("worker_id,rfid_uid,check_in_iso,lat,lng");
    f.close();
  }
  if (!SD.exists(FILE_PENDING_LOGS)) {
    File f = SD.open(FILE_PENDING_LOGS, FILE_WRITE);
    f.println("type,device,site,worker_id,rfid,event,ts_in,ts_out,hours,late,late_deduction,overtime_hours,overtime_pay,final_pay,lat,lng,status");
    f.close();
  }
  if (!SD.exists(FILE_PENDING_EMP)) {
    File f = SD.open(FILE_PENDING_EMP, FILE_WRITE);
    f.println("type,device,site,admin_rfid,worker_id,name,worker_rfid,hourly_rate,timestamp");
    f.close();
  }
}

/**
 * @brief Load site/device configuration from /config.json.
 */
bool StorageManager::loadConfig(SiteConfig& cfg) {
  File f = SD.open(FILE_CONFIG, FILE_READ);
  if (!f) return false;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) return false;

  cfg.deviceName = doc["deviceName"] | DEFAULT_DEVICE_NAME;
  cfg.siteId = doc["siteId"] | DEFAULT_SITE_ID;
  cfg.apn = doc["apn"] | DEFAULT_APN;
  cfg.gprsUser = doc["gprsUser"] | "";
  cfg.gprsPass = doc["gprsPass"] | "";
  cfg.mqttHost = doc["mqttHost"] | DEFAULT_MQTT_HOST;
  cfg.mqttPort = doc["mqttPort"] | DEFAULT_MQTT_PORT;
  cfg.mqttUser = doc["mqttUser"] | DEFAULT_MQTT_USER;
  cfg.mqttPass = doc["mqttPass"] | DEFAULT_MQTT_PASS;
  cfg.apiToken = doc["apiToken"] | DEFAULT_API_TOKEN;
  cfg.shiftStart = doc["shiftStart"] | "08:00";
  cfg.shiftEnd = doc["shiftEnd"] | "17:00";
  cfg.graceMinutes = doc["graceMinutes"] | 15;
  cfg.overtimeGraceMinutes = doc["overtimeGraceMinutes"] | 15;
  cfg.halfDayMinHours = doc["halfDayMinHours"] | 4.0;
  cfg.fullDayHours = doc["fullDayHours"] | 8.0;
  cfg.fixedLateDeduction = doc["fixedLateDeduction"] | 100.0;
  cfg.lcdTimeoutSec = doc["lcdTimeoutSec"] | 30;
  cfg.batteryPostIntervalSec = doc["batteryPostIntervalSec"] | 1800;
  cfg.managerPin = doc["managerPin"] | "1234";
  cfg.otaAllowedHost = doc["otaAllowedHost"] | DEFAULT_OTA_HOST_ALLOW;
  cfg.otaManagerApprovalRequired = doc["otaManagerApprovalRequired"] | true;
  return true;
}

/**
 * @brief Save site/device configuration atomically enough for demo use.
 */
bool StorageManager::saveConfig(const SiteConfig& cfg) {
  // Arduino-ESP32 fs::File does not support truncate().
  // Remove and recreate the file so FILE_WRITE cannot append to old JSON.
  if (SD.exists(FILE_CONFIG)) {
    SD.remove(FILE_CONFIG);
  }
  File f = SD.open(FILE_CONFIG, FILE_WRITE);
  if (!f) return false;
  JsonDocument doc;
  doc["deviceName"] = cfg.deviceName;
  doc["siteId"] = cfg.siteId;
  doc["apn"] = cfg.apn;
  doc["gprsUser"] = cfg.gprsUser;
  doc["gprsPass"] = cfg.gprsPass;
  doc["mqttHost"] = cfg.mqttHost;
  doc["mqttPort"] = cfg.mqttPort;
  doc["mqttUser"] = cfg.mqttUser;
  doc["mqttPass"] = cfg.mqttPass;
  doc["apiToken"] = cfg.apiToken;
  doc["shiftStart"] = cfg.shiftStart;
  doc["shiftEnd"] = cfg.shiftEnd;
  doc["graceMinutes"] = cfg.graceMinutes;
  doc["overtimeGraceMinutes"] = cfg.overtimeGraceMinutes;
  doc["halfDayMinHours"] = cfg.halfDayMinHours;
  doc["fullDayHours"] = cfg.fullDayHours;
  doc["fixedLateDeduction"] = cfg.fixedLateDeduction;
  doc["lcdTimeoutSec"] = cfg.lcdTimeoutSec;
  doc["batteryPostIntervalSec"] = cfg.batteryPostIntervalSec;
  doc["managerPin"] = cfg.managerPin;
  doc["otaAllowedHost"] = cfg.otaAllowedHost;
  doc["otaManagerApprovalRequired"] = cfg.otaManagerApprovalRequired;
  serializeJsonPretty(doc, f);
  f.close();
  return true;
}

/** @brief Find active worker by RFID UID from local workers.csv. */
bool StorageManager::findWorkerByRfid(const String& uid, Worker& out) {
  File f = SD.open(FILE_WORKERS, FILE_READ);
  if (!f) return false;
  bool first = true;
  while (f.available()) {
    String line = f.readStringUntil('\n'); line.trim();
    if (line.isEmpty()) continue;
    if (first) { first = false; continue; }
    if (fieldAt(line, 2).equalsIgnoreCase(uid)) {
      out.workerId = fieldAt(line, 0);
      out.name = fieldAt(line, 1);
      out.rfidUid = fieldAt(line, 2);
      out.hourlyRate = fieldAt(line, 3).toFloat();
      out.active = fieldAt(line, 4) == "true";
      f.close();
      return out.active;
    }
  }
  f.close();
  return false;
}

/** @brief Find active worker by manual worker ID from local workers.csv. */
bool StorageManager::findWorkerById(const String& workerId, Worker& out) {
  File f = SD.open(FILE_WORKERS, FILE_READ);
  if (!f) return false;
  bool first = true;
  while (f.available()) {
    String line = f.readStringUntil('\n'); line.trim();
    if (line.isEmpty()) continue;
    if (first) { first = false; continue; }
    if (fieldAt(line, 0).equalsIgnoreCase(workerId)) {
      out.workerId = fieldAt(line, 0);
      out.name = fieldAt(line, 1);
      out.rfidUid = fieldAt(line, 2);
      out.hourlyRate = fieldAt(line, 3).toFloat();
      out.active = fieldAt(line, 4) == "true";
      f.close();
      return out.active;
    }
  }
  f.close();
  return false;
}

/**
 * @brief Insert or update one worker in workers.csv using temp-file rewrite.
 */
bool StorageManager::upsertWorker(const Worker& w) {
  File in = SD.open(FILE_WORKERS, FILE_READ);
  File out = SD.open("/workers.tmp", FILE_WRITE);
  if (!out) { if (in) in.close(); return false; }
  bool updated = false;
  bool headerWritten = false;
  if (in) {
    while (in.available()) {
      String line = in.readStringUntil('\n'); line.trim();
      if (line.isEmpty()) continue;
      if (!headerWritten) { out.println("worker_id,name,rfid_uid,hourly_rate,active"); headerWritten = true; continue; }
      if (fieldAt(line, 0).equalsIgnoreCase(w.workerId)) {
        out.printf("%s,%s,%s,%.2f,%s\n", csvSafe(w.workerId).c_str(), csvSafe(w.name).c_str(), csvSafe(w.rfidUid).c_str(), w.hourlyRate, w.active ? "true" : "false");
        updated = true;
      } else {
        out.println(line);
      }
    }
    in.close();
  }
  if (!headerWritten) out.println("worker_id,name,rfid_uid,hourly_rate,active");
  if (!updated) {
    out.printf("%s,%s,%s,%.2f,%s\n", csvSafe(w.workerId).c_str(), csvSafe(w.name).c_str(), csvSafe(w.rfidUid).c_str(), w.hourlyRate, w.active ? "true" : "false");
  }
  out.close();
  SD.remove(FILE_WORKERS);
  return SD.rename("/workers.tmp", FILE_WORKERS);
}

/** @brief Check whether UID belongs to an active manager card. */
bool StorageManager::isManagerRfid(const String& uid, Manager& out) {
  File f = SD.open(FILE_MANAGERS, FILE_READ);
  if (!f) return false;
  bool first = true;
  while (f.available()) {
    String line = f.readStringUntil('\n'); line.trim();
    if (line.isEmpty()) continue;
    if (first) { first = false; continue; }
    if (fieldAt(line, 1).equalsIgnoreCase(uid)) {
      out.name = fieldAt(line, 0);
      out.rfidUid = fieldAt(line, 1);
      out.active = fieldAt(line, 2) == "true";
      f.close();
      return out.active;
    }
  }
  f.close();
  return false;
}

/** @brief Return true if worker currently has an open check-in session. */
bool StorageManager::hasOpenSession(const String& workerId, AttendanceSession& out) {
  File f = SD.open(FILE_SESSIONS, FILE_READ);
  if (!f) return false;
  bool first = true;
  while (f.available()) {
    String line = f.readStringUntil('\n'); line.trim();
    if (line.isEmpty()) continue;
    if (first) { first = false; continue; }
    if (fieldAt(line, 0).equalsIgnoreCase(workerId)) {
      out.workerId = fieldAt(line, 0);
      out.rfidUid = fieldAt(line, 1);
      out.checkInIso = fieldAt(line, 2);
      out.lat = fieldAt(line, 3).toDouble();
      out.lng = fieldAt(line, 4).toDouble();
      f.close();
      return true;
    }
  }
  f.close();
  return false;
}

/** @brief Persist a new open session so power loss does not erase check-in. */
bool StorageManager::openSession(const AttendanceSession& s) {
  File f = SD.open(FILE_SESSIONS, FILE_APPEND);
  if (!f) return false;
  f.printf("%s,%s,%s,%.6f,%.6f\n", s.workerId.c_str(), s.rfidUid.c_str(), s.checkInIso.c_str(), s.lat, s.lng);
  f.close();
  return true;
}

/** @brief Remove worker open session during checkout using temp-file rewrite. */
bool StorageManager::closeSession(const String& workerId) {
  File in = SD.open(FILE_SESSIONS, FILE_READ);
  File out = SD.open("/sessions.tmp", FILE_WRITE);
  if (!in || !out) { if (in) in.close(); if (out) out.close(); return false; }
  bool first = true;
  while (in.available()) {
    String line = in.readStringUntil('\n'); line.trim();
    if (line.isEmpty()) continue;
    if (first) { out.println("worker_id,rfid_uid,check_in_iso,lat,lng"); first = false; continue; }
    if (!fieldAt(line, 0).equalsIgnoreCase(workerId)) out.println(line);
  }
  in.close(); out.close();
  SD.remove(FILE_SESSIONS);
  return SD.rename("/sessions.tmp", FILE_SESSIONS);
}

/** @brief Append one attendance event to the offline sync queue. */
bool StorageManager::appendPendingLog(const String& csvLine) {
  File f = SD.open(FILE_PENDING_LOGS, FILE_APPEND);
  if (!f) return false;
  f.println(csvLine);
  f.close();
  return true;
}

/** @brief Append one local employee change for later backend sync. */
bool StorageManager::appendEmployeeChange(const String& csvLine) {
  File f = SD.open(FILE_PENDING_EMP, FILE_APPEND);
  if (!f) return false;
  f.println(csvLine);
  f.close();
  return true;
}

/**
 * @brief Read the oldest pending row from a queue file without removing it.
 */
bool StorageManager::readFirstPendingLine(const char* path, String& lineOut) {
  File f = SD.open(path, FILE_READ);
  if (!f) return false;
  bool first = true;
  while (f.available()) {
    String line = f.readStringUntil('\n'); line.trim();
    if (line.isEmpty()) continue;
    if (first) { first = false; continue; }
    lineOut = line;
    f.close();
    return true;
  }
  f.close();
  return false;
}

/**
 * @brief Delete the oldest pending row after successful sync.
 *
 * Header row is preserved. If publish fails, this function must not be called,
 * so the same line will be retried later.
 */
bool StorageManager::removeFirstLine(const char* path) {
  File in = SD.open(path, FILE_READ);
  File out = SD.open("/remove.tmp", FILE_WRITE);
  if (!in || !out) { if (in) in.close(); if (out) out.close(); return false; }
  String header = in.readStringUntil('\n');
  header.trim();
  out.println(header);
  bool skipped = false;
  while (in.available()) {
    String line = in.readStringUntil('\n'); line.trim();
    if (line.isEmpty()) continue;
    if (!skipped) { skipped = true; continue; }
    out.println(line);
  }
  in.close(); out.close();
  SD.remove(path);
  return SD.rename("/remove.tmp", path);
}

/** @brief Check whether queue file contains at least one unsynced data row. */
bool StorageManager::fileHasData(const char* path) {
  String line;
  return readFirstPendingLine(path, line);
}
