/**
 * @file attendance.cpp
 * @brief Worker attendance state machine, wage estimation, and manager menu.
 *
 * Important business rule:
 * The firmware calculates an estimated wage only.  Final approval remains a
 * contractor/dashboard workflow, so every checkout record is marked as
 * PENDING_CONTRACTOR_REVIEW.
 */

#include "attendance.h"
#include "storage.h"
#include "gps_manager.h"
#include "time_utils.h"
#include "display_manager.h"
#include "buzzer.h"
#include "keypad_manager.h"
#include "globals.h"
#include "config.h"
#include "rfid_manager.h"

AttendanceManager attendance;

static String csvSafe(String s) {
  s.replace(",", " ");
  s.replace("\n", " ");
  s.replace("\r", " ");
  return s;
}

static void requestSync(const char* reason) {
  if (!gSyncRequestQueue) return;
  SyncRequestMsg msg{};
  strncpy(msg.reason, reason, sizeof(msg.reason) - 1);
  xQueueSend(gSyncRequestQueue, &msg, 0);
}

void AttendanceManager::begin() {}

/**
 * @brief Handle one RFID tap.
 *
 * Manager cards open protected admin mode. Worker cards toggle IN/OUT based on
 * whether an open session already exists on the SD card.
 */
void AttendanceManager::processRfidTap(const String& uid) {
  Manager mgr;
  if (storage.isManagerRfid(uid, mgr)) {
    if (managerLogin(uid)) adminMenu(uid);
    return;
  }

  Worker w;
  if (!storage.findWorkerByRfid(uid, w)) {
    display.showStatus("Unknown card", uid, "Ask manager");
    buzzer.error();
    return;
  }

  AttendanceSession s;
  if (storage.hasOpenSession(w.workerId, s)) checkOut(w, s);
  else checkIn(w);
}

/**
 * @brief Manual fallback when RFID card is unavailable.
 *
 * The worker ID is looked up in the same local SD cache used for RFID mode, so
 * this path also works offline.
 */
void AttendanceManager::processManualWorkerId(const String& workerId) {
  Worker w;
  if (!storage.findWorkerById(workerId, w)) {
    display.showStatus("Worker not found", workerId);
    buzzer.error();
    return;
  }
  AttendanceSession s;
  if (storage.hasOpenSession(w.workerId, s)) checkOut(w, s);
  else checkIn(w);
}

/**
 * @brief Create an open attendance session and queue an IN event for sync.
 *
 * GPS failure does not block attendance.  If no valid fix is captured within the
 * timeout, lat/lng are stored as 0.000000 and the contractor/backend can decide
 * how to treat that record.
 */
void AttendanceManager::checkIn(const Worker& w) {
  display.showStatus("Capturing GPS", w.name, "Please wait...");
  GpsFix fix = gpsManager.capture(8000);
  AttendanceSession s;
  s.workerId = w.workerId;
  s.rfidUid = w.rfidUid;
  s.checkInIso = nowIso();
  s.lat = fix.valid ? fix.lat : 0;
  s.lng = fix.valid ? fix.lng : 0;

  if (!storage.openSession(s)) {
    display.showStatus("SD Error", "Check-in failed");
    buzzer.error();
    return;
  }

  String line = "attendance," + gConfig.deviceName + "," + gConfig.siteId + "," + csvSafe(w.workerId) + "," + csvSafe(w.rfidUid) + ",IN," + s.checkInIso + ",," + "0,0,0,0,0,0," + String(s.lat, 6) + "," + String(s.lng, 6) + ",OPEN";
  storage.appendPendingLog(line);
  display.showAttendance(w.name, "CHECK-IN OK", s.checkInIso);
  buzzer.success();
  requestSync("attendance_in");
}

/**
 * @brief Close an open session, estimate wage, and queue an OUT event.
 */
void AttendanceManager::checkOut(const Worker& w, const AttendanceSession& session) {
  String checkoutIso = nowIso();
  AttendanceResult r = calculate(w, session, checkoutIso);
  storage.closeSession(w.workerId);

  String line = "attendance," + gConfig.deviceName + "," + gConfig.siteId + "," + csvSafe(w.workerId) + "," + csvSafe(w.rfidUid) + ",OUT," +
                session.checkInIso + "," + checkoutIso + "," + String(r.totalHours, 2) + "," +
                String(r.late ? 1 : 0) + "," + String(r.lateDeduction, 2) + "," +
                String(r.overtimeHours, 2) + "," + String(r.overtimePay, 2) + "," +
                String(r.finalPayEstimate, 2) + "," + String(session.lat, 6) + "," + String(session.lng, 6) + "," + r.approvalStatus;

  storage.appendPendingLog(line);
  display.showAttendance(w.name, "CHECK-OUT OK", String(r.totalHours, 2) + "h Pay:" + String(r.finalPayEstimate, 0));
  buzzer.success();
  requestSync("attendance_out");
}

/**
 * @brief Apply V1 wage rules.
 *
 * Rules implemented:
 * - Full-day pay when totalHours >= configured fullDayHours.
 * - Half-day pay is exactly 50% of full day when totalHours >= halfDayMinHours.
 * - Short attendance remains contractor review.
 * - Late deduction is fixed amount after grace period.
 * - Overtime is estimated automatically after full-day/shift grace, but final
 *   approval remains with contractor dashboard.
 */
AttendanceResult AttendanceManager::calculate(const Worker& w, const AttendanceSession& s, const String& checkoutIso) {
  AttendanceResult r{};
  r.totalHours = hoursBetweenIso(s.checkInIso, checkoutIso);
  r.late = isIsoLateAgainstShift(s.checkInIso, gConfig.shiftStart, gConfig.graceMinutes);
  r.lateDeduction = r.late ? gConfig.fixedLateDeduction : 0.0f;

  if (r.totalHours >= gConfig.fullDayHours) {
    r.dayStatus = "FULL_DAY";
    r.normalPay = w.hourlyRate * gConfig.fullDayHours;
  } else if (r.totalHours >= gConfig.halfDayMinHours) {
    r.dayStatus = "HALF_DAY";
    r.normalPay = (w.hourlyRate * gConfig.fullDayHours) * 0.5f;
  } else {
    r.dayStatus = "SHORT_REVIEW";
    r.normalPay = w.hourlyRate * r.totalHours;
  }

  bool overByTime = r.totalHours > (gConfig.fullDayHours + (gConfig.overtimeGraceMinutes / 60.0f));
  bool overByShift = isAfterShiftEndWithGrace(checkoutIso, gConfig.shiftEnd, gConfig.overtimeGraceMinutes);
  if (overByTime || overByShift) {
    r.overtimeHours = max(0.0f, r.totalHours - gConfig.fullDayHours);
    r.overtimePay = r.overtimeHours * w.hourlyRate; // Change multiplier/rate from portal if needed.
  }

  r.finalPayEstimate = max(0.0f, r.normalPay + r.overtimePay - r.lateDeduction);
  r.approvalStatus = "PENDING_CONTRACTOR_REVIEW";
  return r;
}

/**
 * @brief Second-factor manager login after manager RFID is detected.
 */
bool AttendanceManager::managerLogin(const String& managerUid) {
  display.showStatus("Manager Card OK", "Enter PIN");
  String pin = keypad.readPin(6, 30000);
  if (pin == gConfig.managerPin) {
    buzzer.success();
    return true;
  }
  display.showStatus("Wrong PIN", "Access denied");
  buzzer.error();
  return false;
}

/**
 * @brief Local station admin menu for offline configuration.
 *
 * This is intentionally minimal.  Portal/MQTT configuration should be the
 * primary method once the backend is available.
 */
void AttendanceManager::adminMenu(const String& managerUid) {
  while (true) {
    display.showStatus("Admin Menu", "1 Add  2 Rate", "3 Shift 4 Grace", "5 Deduct 0 Exit");
    char k = 0;
    uint32_t start = millis();
    while (millis() - start < 30000 && !k) { k = keypad.getKey(); delay(20); }
    if (!k || k == '0' || k == '*') return;
    if (k == '1') addWorkerFlow(managerUid);
    else if (k == '2') setRateFlow();
    else if (k == '3') setShiftFlow();
    else if (k == '4') setGraceFlow();
    else if (k == '5') setLateDeductionFlow();
  }
}

/**
 * @brief Register or update a worker locally and queue the change for backend.
 */
void AttendanceManager::addWorkerFlow(const String& managerUid) {
  display.showStatus("Tap worker card", "to register", "or press # manual");
  String uid;
  uint32_t start = millis();
  while (millis() - start < 30000 && uid.isEmpty()) {
    if (rfid.readUid(uid)) break;
    char k = keypad.getKey();
    if (k == '#') break;
    delay(30);
  }
  if (uid.isEmpty()) {
    uid = keypad.readString("Worker RFID UID", 16, true, 60000);
  }
  String id = keypad.readString("Worker ID", 16, true, 60000);
  String name = keypad.readString("Worker Name", 16, true, 60000);
  String rateStr = keypad.readString("Hourly Rate", 8, false, 60000);
  Worker w;
  w.workerId = id;
  w.name = name;
  w.rfidUid = uid;
  w.hourlyRate = rateStr.toFloat();
  w.active = true;
  if (!w.workerId.length() || !w.rfidUid.length()) {
    display.showStatus("Invalid input", "Worker not saved"); buzzer.error(); return;
  }
  if (storage.upsertWorker(w)) {
    String log = "employee_add," + gConfig.deviceName + "," + gConfig.siteId + "," + managerUid + "," + csvSafe(w.workerId) + "," + csvSafe(w.name) + "," + w.rfidUid + "," + String(w.hourlyRate, 2) + "," + nowIso();
    storage.appendEmployeeChange(log);
    display.showStatus("Worker saved", w.workerId, w.name);
    buzzer.success();
    requestSync("employee_add");
  } else {
    display.showStatus("SD Error", "Save failed"); buzzer.error();
  }
}

/** @brief Update hourly rate for an existing worker from manager menu. */
void AttendanceManager::setRateFlow() {
  String id = keypad.readString("Worker ID", 16, true, 60000);
  Worker w;
  if (!storage.findWorkerById(id, w)) { display.showStatus("Not found", id); buzzer.error(); return; }
  String rateStr = keypad.readString("New Hourly Rate", 8, false, 60000);
  w.hourlyRate = rateStr.toFloat();
  storage.upsertWorker(w);
  display.showStatus("Rate updated", w.workerId, String(w.hourlyRate, 2));
  buzzer.success();
}

/** @brief Update shift start/end time from manager menu. */
void AttendanceManager::setShiftFlow() {
  String start = keypad.readString("Start HHMM", 4, false, 60000);
  String end = keypad.readString("End HHMM", 4, false, 60000);
  if (start.length() == 4) gConfig.shiftStart = start.substring(0,2) + ":" + start.substring(2,4);
  if (end.length() == 4) gConfig.shiftEnd = end.substring(0,2) + ":" + end.substring(2,4);
  storage.saveConfig(gConfig);
  display.showStatus("Shift saved", gConfig.shiftStart, gConfig.shiftEnd);
  buzzer.success();
}

/** @brief Update late and overtime grace minutes from manager menu. */
void AttendanceManager::setGraceFlow() {
  String grace = keypad.readString("Grace minutes", 3, false, 60000);
  String ot = keypad.readString("OT grace min", 3, false, 60000);
  if (grace.length()) gConfig.graceMinutes = grace.toInt();
  if (ot.length()) gConfig.overtimeGraceMinutes = ot.toInt();
  storage.saveConfig(gConfig);
  display.showStatus("Grace saved", "Late:" + String(gConfig.graceMinutes), "OT:" + String(gConfig.overtimeGraceMinutes));
  buzzer.success();
}

/** @brief Update fixed late deduction amount from manager menu. */
void AttendanceManager::setLateDeductionFlow() {
  String amount = keypad.readString("Late Deduct", 6, false, 60000);
  if (amount.length()) gConfig.fixedLateDeduction = amount.toFloat();
  storage.saveConfig(gConfig);
  display.showStatus("Deduction saved", String(gConfig.fixedLateDeduction, 2));
  buzzer.success();
}
