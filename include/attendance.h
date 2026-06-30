#pragma once
#include <Arduino.h>
#include "models.h"

/**
 * @brief Owns the attendance state machine and manager station menu.
 *
 * Responsibilities:
 * - Decide whether an RFID tap is a manager card or worker card.
 * - Open/close worker sessions on SD card.
 * - Calculate full-day, half-day, late deduction, and overtime estimate.
 * - Append offline-first logs that the connectivity task later syncs.
 * - Provide station-side manager flows for adding workers and changing rules.
 *
 * Contractor approval is intentionally not finalized on-device.  The firmware
 * generates a PENDING_CONTRACTOR_REVIEW record for the backend/dashboard.
 */
class AttendanceManager {
public:
  void begin();

  /** Process RFID card tap from the RFID task. */
  void processRfidTap(const String& uid);

  /** Process manual worker ID entry from keypad task. */
  void processManualWorkerId(const String& workerId);

  /** Validate manager card by requesting the station PIN. */
  bool managerLogin(const String& managerUid);

  /** Show local manager menu after successful manager RFID + PIN. */
  void adminMenu(const String& managerUid);

private:
  void checkIn(const Worker& w);
  void checkOut(const Worker& w, const AttendanceSession& session);
  AttendanceResult calculate(const Worker& w, const AttendanceSession& s, const String& checkoutIso);

  // Local admin flows.  In production, portal provisioning should be preferred;
  // these station flows are mainly for offline or emergency operation.
  void addWorkerFlow(const String& managerUid);
  void setRateFlow();
  void setShiftFlow();
  void setGraceFlow();
  void setLateDeductionFlow();
};

extern AttendanceManager attendance;
