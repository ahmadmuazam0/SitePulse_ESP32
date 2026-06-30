#pragma once
#include <Arduino.h>
#include <time.h>

/**
 * @file time_utils.h
 * @brief Small time helpers for attendance calculation.
 *
 * In production, set ESP32 system time from GSM network time, GPS time, or a
 * backend timestamp after connectivity comes online.  Until then, BOOT+seconds
 * is used so demo sessions can still calculate elapsed time after boot.
 */

String nowIso();
String safeTimestampForLog();
uint32_t minutesOfDay(const String& hhmm);
float hoursBetweenIso(const String& startIso, const String& endIso);
bool isIsoLateAgainstShift(const String& checkInIso, const String& shiftStart, uint16_t graceMinutes);
bool isAfterShiftEndWithGrace(const String& checkOutIso, const String& shiftEnd, uint16_t overtimeGraceMinutes);
