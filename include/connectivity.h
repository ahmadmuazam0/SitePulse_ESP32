#pragma once
#include <Arduino.h>

/**
 * @brief Cellular internet, MQTT sync, and remote configuration manager.
 *
 * This demo uses SIM900A through TinyGSM, so the transport is GPRS, not LTE.
 * The interface is intentionally wrapped behind ConnectivityManager so the same
 * attendance/storage code can later move to SIM7600, A7670, or EC200U LTE.
 */
class ConnectivityManager {
public:
  void begin();
  void loop();

  bool connectInternet();
  bool connectMqtt();
  bool publish(const String& topic, const String& payload, bool retained = false);

  /** Upload pending attendance/employee queues and remove rows after success. */
  void syncPendingFiles();

  void publishHeartbeat();
  void publishBattery(uint8_t percent);

  /** Disconnect MQTT/GPRS and put modem into sleep mode after sync. */
  void requestSleep();
  bool online() const;

private:
  bool modemReady = false;
  uint32_t lastMqttAttempt = 0;
  uint32_t lastLoopMs = 0;
};

extern ConnectivityManager connectivity;
