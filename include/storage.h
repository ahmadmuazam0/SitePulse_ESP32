#pragma once
#include <Arduino.h>
#include "models.h"

/**
 * @brief SD-card backed local database and offline queue manager.
 *
 * Design rule for V1:
 * - Keep worker/manager/config records available offline.
 * - Never lose attendance events when cellular internet is down.
 * - Delete pending rows only after a successful publish/ACK decision.
 *
 * Files are line-oriented CSV/JSON for demo visibility.  This is easy to debug
 * on a laptop, but production firmware should add per-line CRC, wear control,
 * and a safer append-only journal format.
 */
class StorageManager {
public:
  bool begin();
  bool loadConfig(SiteConfig& cfg);
  bool saveConfig(const SiteConfig& cfg);
  void ensureDefaultFiles();

  bool findWorkerByRfid(const String& uid, Worker& out);
  bool findWorkerById(const String& workerId, Worker& out);
  bool upsertWorker(const Worker& w);
  bool isManagerRfid(const String& uid, Manager& out);

  bool hasOpenSession(const String& workerId, AttendanceSession& out);
  bool openSession(const AttendanceSession& s);
  bool closeSession(const String& workerId);

  bool appendPendingLog(const String& csvLine);
  bool appendEmployeeChange(const String& csvLine);

  /** Read first unsynced data row from a queue file, skipping the CSV header. */
  bool readFirstPendingLine(const char* path, String& lineOut);

  /** Remove first unsynced data row after it has been accepted for sync. */
  bool removeFirstLine(const char* path);

  /** True when queue file contains at least one data row after the header. */
  bool fileHasData(const char* path);
};

extern StorageManager storage;
