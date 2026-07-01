/**
 * Simple MQTT simulator for testing dashboard without ESP32 hardware.
 * Usage:
 *   npm run simulate
 */
const mqtt = require('mqtt');
const client = mqtt.connect('mqtt://localhost:1883', { clientId: 'sitepulse_simulator' });

const deviceId = 'SITE001';
const siteId = 'SITE_A';

function isoWithOffsetMinutes(offsetMinutes) {
  return new Date(Date.now() + offsetMinutes * 60 * 1000).toISOString();
}

function publish(topicSuffix, payload) {
  const topic = `sitepulse/${deviceId}/${topicSuffix}`;
  console.log('publish', topic, payload);
  client.publish(topic, JSON.stringify(payload));
}

client.on('connect', () => {
  console.log('Simulator connected to local MQTT broker');

  publish('heartbeat', {
    deviceId,
    siteId,
    firmwareVersion: 'demo-1.0.0',
    signal: 24
  });

  publish('battery', {
    deviceId,
    siteId,
    batteryPercent: 87,
    signal: 24
  });

  publish('attendance', {
    deviceId,
    siteId,
    workerId: 'W001',
    workerName: 'Ali Khan',
    event: 'IN',
    timestamp: isoWithOffsetMinutes(-560),
    gpsLat: 31.5204,
    gpsLng: 74.3587,
    hourlyRate: 250
  });

  setTimeout(() => {
    publish('attendance', {
      deviceId,
      siteId,
      workerId: 'W001',
      workerName: 'Ali Khan',
      event: 'OUT',
      timestamp: isoWithOffsetMinutes(0),
      gpsLat: 31.5204,
      gpsLng: 74.3587,
      hourlyRate: 250
    });
  }, 1000);

  setTimeout(() => {
    publish('employee_changes', {
      deviceId,
      siteId,
      workerId: 'W003',
      name: 'Usman Malik',
      rfidUid: '55AA88CC',
      hourlyRate: 280,
      adminId: 'MGR001',
      active: true
    });
  }, 2000);

  setTimeout(() => {
    console.log('Simulation complete');
    client.end();
  }, 3000);
});
