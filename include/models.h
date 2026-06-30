#pragma once
#include <Arduino.h>

/**
 * @file models.h
 * @brief Shared data models used across the SitePulse firmware.
 *
 * Keep this file free of hardware access code.  These structs represent the
 * firmware's business/domain data: site configuration, workers, managers,
 * active attendance sessions, and calculated wage results.
 */

/**
 * @brief Runtime configuration for one registered site device.
 *
 * The values are loaded from /config.json on the SD card during boot and can be
 * updated locally from Manager Mode or remotely from the MQTT configuration
 * topic.  In the industrial version these values should be authenticated and
 * versioned by the backend before being accepted by the device.
 */
struct SiteConfig {
  // Device identity and backend registration.
  String deviceName;
  String siteId;

  // SIM900A/GPRS and MQTT settings.  These are placeholders until the backend
  // portal provisions real APN, broker, token, and credential values.
  String apn;
  String gprsUser;
  String gprsPass;
  String mqttHost;
  uint16_t mqttPort;
  String mqttUser;
  String mqttPass;
  String apiToken;

  // Attendance policy.  Shift times are stored as HH:MM in 24-hour format.
  String shiftStart;
  String shiftEnd;
  uint16_t graceMinutes;          ///< Late grace period before fixed deduction.
  uint16_t overtimeGraceMinutes;  ///< Overtime starts after shift/full-day + grace.
  float halfDayMinHours;          ///< Minimum hours required for 50% pay.
  float fullDayHours;             ///< Normal paid hours for one full day.
  float fixedLateDeduction;       ///< Fixed deduction amount for late attendance.

  // Power and telemetry policy.
  uint32_t lcdTimeoutSec;
  uint32_t batteryPostIntervalSec;

  // Local manager authorization.  Manager RFID cards are stored separately in
  // /managers.csv; this PIN is the second factor for station-side admin access.
  String managerPin;

  // OTA policy guard.  This is not a complete security solution by itself; it
  // prevents accidental updates from untrusted hosts in the demo scaffold.
  String otaAllowedHost;
  bool otaManagerApprovalRequired;
};

/** @brief Worker record cached locally for offline attendance operation. */
struct Worker {
  String workerId;
  String name;
  String rfidUid;
  float hourlyRate;
  bool active;
};

/** @brief Manager RFID record used to enter protected station admin mode. */
struct Manager {
  String name;
  String rfidUid;
  bool active;
};

/**
 * @brief Active check-in session persisted on SD card until checkout.
 *
 * Open sessions are stored in /sessions.csv so a power cycle does not lose the
 * fact that a worker is currently checked in.
 */
struct AttendanceSession {
  String workerId;
  String rfidUid;
  String checkInIso;
  double lat;
  double lng;
};

/**
 * @brief Calculated attendance/wage summary generated at checkout.
 *
 * The value is an estimate until the contractor reviews and approves the work.
 * The backend should treat this as PENDING_CONTRACTOR_REVIEW, not final payroll.
 */
struct AttendanceResult {
  float totalHours;
  float normalPay;
  float lateDeduction;
  float overtimeHours;
  float overtimePay;
  float finalPayEstimate;
  String dayStatus;       ///< FULL_DAY, HALF_DAY, or SHORT_REVIEW.
  String approvalStatus;  ///< PENDING_CONTRACTOR_REVIEW for V1.
  bool late;
};
