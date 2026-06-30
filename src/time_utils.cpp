/**
 * @file time_utils.cpp
 * @brief Timestamp and shift-rule helper functions.
 */

#include "time_utils.h"

/** @brief Return UTC ISO timestamp if system time is set, otherwise BOOT+seconds. */
String nowIso() {
  time_t now = time(nullptr);
  if (now > 1700000000) {
    struct tm t;
    gmtime_r(&now, &t);
    char buf[25];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
             t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
    return String(buf);
  }
  // Fallback until modem/GPS/network time is available.
  char buf[32];
  snprintf(buf, sizeof(buf), "BOOT+%lu", static_cast<unsigned long>(millis() / 1000));
  return String(buf);
}

/** @brief Timestamp string safe for CSV fields/file names. */
String safeTimestampForLog() {
  String s = nowIso();
  s.replace(",", "_");
  return s;
}

/** @brief Convert HH:MM string to minutes after midnight. */
uint32_t minutesOfDay(const String& hhmm) {
  int sep = hhmm.indexOf(':');
  if (sep < 0) return 0;
  uint32_t h = hhmm.substring(0, sep).toInt();
  uint32_t m = hhmm.substring(sep + 1).toInt();
  return h * 60 + m;
}

static int isoMinuteOfDay(const String& iso) {
  int t = iso.indexOf('T');
  if (t < 0 || iso.length() < t + 6) return -1;
  int h = iso.substring(t + 1, t + 3).toInt();
  int m = iso.substring(t + 4, t + 6).toInt();
  return h * 60 + m;
}

/** @brief Calculate elapsed hours for ISO or BOOT+ timestamps. */
float hoursBetweenIso(const String& startIso, const String& endIso) {
  // Full ISO parsing is intentionally lightweight for demo firmware.
  // If timestamps are BOOT+seconds, calculate from those.
  if (startIso.startsWith("BOOT+") && endIso.startsWith("BOOT+")) {
    uint32_t a = startIso.substring(5).toInt();
    uint32_t b = endIso.substring(5).toInt();
    if (b < a) return 0.0f;
    return (b - a) / 3600.0f;
  }
  int sm = isoMinuteOfDay(startIso);
  int em = isoMinuteOfDay(endIso);
  if (sm < 0 || em < 0) return 0.0f;
  if (em < sm) em += 24 * 60;
  return (em - sm) / 60.0f;
}

/** @brief True when check-in is later than shift start plus grace period. */
bool isIsoLateAgainstShift(const String& checkInIso, const String& shiftStart, uint16_t graceMinutes) {
  int check = isoMinuteOfDay(checkInIso);
  if (check < 0) return false;
  return check > static_cast<int>(minutesOfDay(shiftStart) + graceMinutes);
}

/** @brief True when checkout is after shift end plus overtime grace. */
bool isAfterShiftEndWithGrace(const String& checkOutIso, const String& shiftEnd, uint16_t overtimeGraceMinutes) {
  int check = isoMinuteOfDay(checkOutIso);
  if (check < 0) return false;
  return check > static_cast<int>(minutesOfDay(shiftEnd) + overtimeGraceMinutes);
}
