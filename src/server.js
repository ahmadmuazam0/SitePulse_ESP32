/**
 * SitePulse Localhost Dashboard Server
 * -----------------------------------
 * Single-process local demo backend:
 *  1. Aedes MQTT broker on port 1883 for ESP32/SIM900A messages.
 *  2. MQTT subscriber that stores device messages into a JSON database.
 *  3. Express REST API + role-based browser dashboard on http://localhost:3000.
 *
 * The dashboard is intentionally localhost-first for LinkedIn/hardware demos.
 * Production can keep the same MQTT topic/API shape and replace db.json with
 * PostgreSQL/Supabase plus real authentication.
 */

const fs = require('fs');
const path = require('path');
const net = require('net');
const express = require('express');
const cors = require('cors');
const aedes = require('aedes');
const mqtt = require('mqtt');

const HTTP_PORT = Number(process.env.HTTP_PORT || 3000);
const MQTT_PORT = Number(process.env.MQTT_PORT || 1883);
const DB_FILE = path.join(__dirname, '..', 'data', 'db.json');

function loadDb() {
  const db = JSON.parse(fs.readFileSync(DB_FILE, 'utf8'));
  db.sites ||= {};
  db.devices ||= {};
  db.workers ||= {};
  db.managers ||= {};
  db.contractors ||= {};
  db.attendanceEvents ||= [];
  db.sessions ||= [];
  db.employeeChanges ||= [];
  db.siteRules ||= {};
  return db;
}

function saveDb(db) {
  const tmp = `${DB_FILE}.tmp`;
  fs.writeFileSync(tmp, JSON.stringify(db, null, 2));
  fs.renameSync(tmp, DB_FILE);
}

function nowIso() {
  return new Date().toISOString();
}

function uid() {
  return `${Date.now()}_${Math.random().toString(16).slice(2, 8)}`;
}

function minutesFromHHMM(hhmm) {
  const [h, m] = String(hhmm || '00:00').split(':').map(Number);
  return h * 60 + m;
}

function parseTimeToMinutes(dateIso) {
  const d = new Date(dateIso);
  return d.getHours() * 60 + d.getMinutes();
}

function hoursBetween(startIso, endIso) {
  const diffMs = new Date(endIso).getTime() - new Date(startIso).getTime();
  return Math.max(0, diffMs / 36e5);
}

function round2(n) {
  return Math.round((Number(n) || 0) * 100) / 100;
}

function getDeviceIdFromTopic(topic) {
  return topic.split('/')[1] || 'UNKNOWN_DEVICE';
}

function defaultRules(siteId) {
  return {
    siteId,
    shiftStart: '08:00',
    shiftEnd: '17:00',
    graceMinutes: 15,
    fixedLateDeduction: 100,
    fullDayHours: 8,
    halfDayMinHours: 4,
    overtimeGraceMinutes: 15,
    overtimeRate: 350,
    lcdTimeoutSec: 30
  };
}

function ensureSite(db, siteId, patch = {}) {
  if (!siteId) return null;
  db.sites[siteId] = {
    siteId,
    siteName: patch.siteName || db.sites[siteId]?.siteName || siteId,
    location: patch.location || db.sites[siteId]?.location || '',
    status: patch.status || db.sites[siteId]?.status || 'active',
    managerId: patch.managerId || db.sites[siteId]?.managerId || '',
    contractorId: patch.contractorId || db.sites[siteId]?.contractorId || '',
    createdAt: db.sites[siteId]?.createdAt || nowIso(),
    updatedAt: nowIso()
  };

  db.siteRules[siteId] ||= defaultRules(siteId);
  return db.sites[siteId];
}

function upsertDevice(db, deviceId, patch = {}) {
  const siteId = patch.siteId || db.devices[deviceId]?.siteId || 'SITE_A';
  ensureSite(db, siteId);

  db.devices[deviceId] = {
    deviceId,
    deviceName: patch.deviceName || db.devices[deviceId]?.deviceName || deviceId,
    siteId,
    batteryPercent: patch.batteryPercent ?? db.devices[deviceId]?.batteryPercent ?? null,
    signal: patch.signal ?? db.devices[deviceId]?.signal ?? null,
    firmwareVersion: patch.firmwareVersion || db.devices[deviceId]?.firmwareVersion || 'unknown',
    lastSeen: patch.lastSeen ?? nowIso(),
    status: patch.status || 'online',
    ...patch
  };
  return db.devices[deviceId];
}

function parsePayload(message) {
  const raw = message.toString().trim();
  if (!raw) return {};

  try {
    return JSON.parse(raw);
  } catch (_) {
    const parts = raw.split(',').map(v => v.trim());
    return {
      deviceId: parts[0],
      siteId: parts[1],
      workerId: parts[2],
      workerName: parts[3],
      event: parts[4],
      timestamp: parts[5],
      gpsLat: parts[6] ? Number(parts[6]) : null,
      gpsLng: parts[7] ? Number(parts[7]) : null,
      hourlyRate: parts[8] ? Number(parts[8]) : null,
      raw
    };
  }
}

/**
 * Backend wage estimate. Contractor approval remains the final payroll gate.
 */
function calculateWage({ checkInTime, checkOutTime, hourlyRate, rules }) {
  const totalHours = hoursBetween(checkInTime, checkOutTime);
  const fullDayHours = Number(rules.fullDayHours || 8);
  const fullDayPay = hourlyRate * fullDayHours;

  const shiftStartWithGrace = minutesFromHHMM(rules.shiftStart) + Number(rules.graceMinutes || 0);
  const inMinutes = parseTimeToMinutes(checkInTime);
  const late = inMinutes > shiftStartWithGrace;
  const lateDeduction = late ? Number(rules.fixedLateDeduction || 0) : 0;

  let dayStatus = 'SHORT_REVIEW';
  let basePay = totalHours * hourlyRate;

  if (totalHours >= fullDayHours) {
    dayStatus = 'FULL_DAY';
    basePay = fullDayPay;
  } else if (totalHours >= Number(rules.halfDayMinHours || 4)) {
    dayStatus = 'HALF_DAY';
    basePay = fullDayPay * 0.5;
  }

  const overtimeStartHours = fullDayHours + Number(rules.overtimeGraceMinutes || 15) / 60;
  const overtimeHours = Math.max(0, totalHours - overtimeStartHours);
  const overtimeAmount = overtimeHours * Number(rules.overtimeRate || hourlyRate);
  const estimatedWage = Math.max(0, basePay + overtimeAmount - lateDeduction);

  return {
    totalHours: round2(totalHours),
    dayStatus,
    late,
    lateDeduction: round2(lateDeduction),
    overtimeHours: round2(overtimeHours),
    overtimeAmount: round2(overtimeAmount),
    estimatedWage: round2(estimatedWage)
  };
}

function publishToDevice(deviceId, topicSuffix, payload) {
  const topic = `sitepulse/${deviceId}/${topicSuffix}`;
  mqttClient.publish(topic, JSON.stringify(payload));
  return topic;
}

function publishConfigToSiteDevices(db, siteId) {
  const targets = Object.values(db.devices).filter(d => d.siteId === siteId).map(d => d.deviceId);
  const rules = db.siteRules[siteId] || defaultRules(siteId);
  return targets.map(deviceId => publishToDevice(deviceId, 'config', rules));
}

function handleAttendanceMessage(topic, payload) {
  const deviceId = payload.deviceId || getDeviceIdFromTopic(topic);
  const db = loadDb();
  const siteId = payload.siteId || db.devices[deviceId]?.siteId || 'SITE_A';
  const timestamp = payload.timestamp || nowIso();
  const eventType = String(payload.event || payload.eventType || '').toUpperCase();
  const workerId = payload.workerId || payload.worker_id || payload.id;

  ensureSite(db, siteId);
  upsertDevice(db, deviceId, { siteId, status: 'online' });

  const worker = db.workers[workerId] || {
    workerId,
    name: payload.workerName || payload.name || 'Unknown Worker',
    hourlyRate: Number(payload.hourlyRate || 0),
    active: true,
    siteId
  };

  const event = {
    id: uid(),
    deviceId,
    siteId,
    workerId,
    workerName: payload.workerName || worker.name,
    eventType,
    timestamp,
    gpsLat: payload.gpsLat ?? payload.lat ?? null,
    gpsLng: payload.gpsLng ?? payload.lng ?? null,
    batteryPercent: payload.batteryPercent ?? null,
    receivedAt: nowIso(),
    raw: payload.raw || null
  };

  db.attendanceEvents.push(event);

  if (eventType === 'IN') {
    const existingOpen = db.sessions.find(s => s.workerId === workerId && !s.checkOutTime);
    if (!existingOpen) {
      db.sessions.push({
        id: uid(),
        deviceId,
        siteId,
        workerId,
        workerName: event.workerName,
        checkInTime: timestamp,
        checkOutTime: null,
        totalHours: 0,
        dayStatus: 'OPEN',
        lateDeduction: 0,
        overtimeHours: 0,
        overtimeAmount: 0,
        estimatedWage: 0,
        approvalStatus: 'OPEN',
        contractorNote: '',
        paymentStatus: 'UNPAID',
        createdAt: nowIso(),
        updatedAt: nowIso()
      });
    }
  }

  if (eventType === 'OUT') {
    const session = [...db.sessions].reverse().find(s => s.workerId === workerId && !s.checkOutTime);
    const rules = db.siteRules[siteId] || defaultRules(siteId);
    const hourlyRate = Number(payload.hourlyRate || worker.hourlyRate || 0);

    if (session) {
      Object.assign(session, {
        checkOutTime: timestamp,
        ...calculateWage({ checkInTime: session.checkInTime, checkOutTime: timestamp, hourlyRate, rules }),
        hourlyRate,
        approvalStatus: 'PENDING_CONTRACTOR_REVIEW',
        updatedAt: nowIso()
      });
    } else {
      db.sessions.push({
        id: uid(),
        deviceId,
        siteId,
        workerId,
        workerName: event.workerName,
        checkInTime: null,
        checkOutTime: timestamp,
        totalHours: 0,
        dayStatus: 'OUT_WITHOUT_IN',
        lateDeduction: 0,
        overtimeHours: 0,
        overtimeAmount: 0,
        estimatedWage: 0,
        approvalStatus: 'NEEDS_CORRECTION',
        contractorNote: 'Checkout received without an open check-in session.',
        paymentStatus: 'UNPAID',
        createdAt: nowIso(),
        updatedAt: nowIso()
      });
    }
  }

  saveDb(db);
}

function handleWorkerChangeMessage(topic, payload) {
  const deviceId = payload.deviceId || getDeviceIdFromTopic(topic);
  const db = loadDb();
  const siteId = payload.siteId || db.devices[deviceId]?.siteId || 'SITE_A';
  ensureSite(db, siteId);
  upsertDevice(db, deviceId, { siteId, status: 'online' });

  const workerId = payload.workerId || payload.worker_id;
  if (!workerId) return;

  db.workers[workerId] = {
    workerId,
    name: payload.name || payload.workerName || db.workers[workerId]?.name || 'Unnamed Worker',
    rfidUid: payload.rfidUid || payload.rfid_uid || db.workers[workerId]?.rfidUid || '',
    hourlyRate: Number(payload.hourlyRate || payload.hourly_rate || db.workers[workerId]?.hourlyRate || 0),
    active: payload.active !== false,
    siteId
  };

  db.employeeChanges.push({
    id: uid(),
    deviceId,
    workerId,
    siteId,
    source: 'device_offline_add_or_update',
    adminId: payload.adminId || payload.managerId || 'unknown_manager',
    receivedAt: nowIso(),
    payload
  });

  saveDb(db);
}

function handleBatteryMessage(topic, payload) {
  const deviceId = payload.deviceId || getDeviceIdFromTopic(topic);
  const db = loadDb();
  upsertDevice(db, deviceId, {
    siteId: payload.siteId || db.devices[deviceId]?.siteId || 'SITE_A',
    batteryPercent: Number(payload.batteryPercent ?? payload.battery ?? 0),
    signal: payload.signal || payload.csq || db.devices[deviceId]?.signal || null,
    status: 'online'
  });
  saveDb(db);
}

function handleHeartbeatMessage(topic, payload) {
  const deviceId = payload.deviceId || getDeviceIdFromTopic(topic);
  const db = loadDb();
  upsertDevice(db, deviceId, {
    siteId: payload.siteId || db.devices[deviceId]?.siteId || 'SITE_A',
    firmwareVersion: payload.firmwareVersion || payload.fw || db.devices[deviceId]?.firmwareVersion || 'unknown',
    signal: payload.signal || payload.csq || db.devices[deviceId]?.signal || null,
    status: 'online'
  });
  saveDb(db);
}

// MQTT broker for ESP32/simulator.
const broker = aedes();
const mqttServer = net.createServer(broker.handle);
mqttServer.listen(MQTT_PORT, () => console.log(`MQTT broker running on mqtt://localhost:${MQTT_PORT}`));
broker.on('client', client => console.log(`MQTT client connected: ${client?.id}`));
broker.on('clientDisconnect', client => console.log(`MQTT client disconnected: ${client?.id}`));

// Local backend MQTT subscriber.
const mqttClient = mqtt.connect(`mqtt://localhost:${MQTT_PORT}`, { clientId: 'sitepulse_local_backend' });
mqttClient.on('connect', () => {
  console.log('Backend MQTT subscriber connected');
  mqttClient.subscribe('sitepulse/+/attendance');
  mqttClient.subscribe('sitepulse/+/employee_changes');
  mqttClient.subscribe('sitepulse/+/battery');
  mqttClient.subscribe('sitepulse/+/heartbeat');
});

mqttClient.on('message', (topic, message) => {
  const payload = parsePayload(message);
  try {
    if (topic.endsWith('/attendance')) handleAttendanceMessage(topic, payload);
    if (topic.endsWith('/employee_changes')) handleWorkerChangeMessage(topic, payload);
    if (topic.endsWith('/battery')) handleBatteryMessage(topic, payload);
    if (topic.endsWith('/heartbeat')) handleHeartbeatMessage(topic, payload);
  } catch (err) {
    console.error(`Failed to handle MQTT topic ${topic}:`, err);
  }
});

// HTTP API + dashboard.
const app = express();
app.use(cors());
app.use(express.json({ limit: '1mb' }));
app.use(express.static(path.join(__dirname, '..', 'public')));

app.get('/api/summary', (req, res) => {
  const db = loadDb();
  const today = new Date().toISOString().slice(0, 10);
  const eventsToday = db.attendanceEvents.filter(e => String(e.timestamp || '').startsWith(today));
  const openSessions = db.sessions.filter(s => !s.checkOutTime).length;
  const pendingApprovals = db.sessions.filter(s => s.approvalStatus === 'PENDING_CONTRACTOR_REVIEW').length;
  const approvedToday = db.sessions.filter(s => s.approvalStatus === 'APPROVED' && String(s.updatedAt || '').startsWith(today));
  const approvedWageToday = approvedToday.reduce((sum, s) => sum + Number(s.finalApprovedWage ?? s.estimatedWage ?? 0), 0);

  res.json({
    sites: Object.keys(db.sites).length,
    devices: Object.keys(db.devices).length,
    workers: Object.keys(db.workers).length,
    managers: Object.keys(db.managers).length,
    eventsToday: eventsToday.length,
    openSessions,
    pendingApprovals,
    approvedWageToday: round2(approvedWageToday)
  });
});

app.get('/api/sites', (req, res) => res.json(Object.values(loadDb().sites)));
app.get('/api/devices', (req, res) => res.json(Object.values(loadDb().devices)));
app.get('/api/workers', (req, res) => res.json(Object.values(loadDb().workers)));
app.get('/api/managers', (req, res) => res.json(Object.values(loadDb().managers)));
app.get('/api/contractors', (req, res) => res.json(Object.values(loadDb().contractors)));
app.get('/api/attendance-events', (req, res) => res.json(loadDb().attendanceEvents.slice(-100).reverse()));
app.get('/api/sessions', (req, res) => res.json(loadDb().sessions.slice().reverse()));
app.get('/api/rules/:siteId', (req, res) => {
  const db = loadDb();
  res.json(db.siteRules[req.params.siteId] || defaultRules(req.params.siteId));
});

app.post('/api/sites', (req, res) => {
  const db = loadDb();
  const siteId = req.body.siteId;
  if (!siteId) return res.status(400).json({ error: 'siteId is required' });
  const site = ensureSite(db, siteId, req.body);
  saveDb(db);
  res.json({ ok: true, site, rules: db.siteRules[siteId] });
});

app.post('/api/devices/register', (req, res) => {
  const db = loadDb();
  const deviceId = req.body.deviceId;
  const siteId = req.body.siteId;
  if (!deviceId || !siteId) return res.status(400).json({ error: 'deviceId and siteId are required' });

  ensureSite(db, siteId, { siteName: req.body.siteName, location: req.body.location });
  const device = upsertDevice(db, deviceId, {
    deviceName: req.body.deviceName || deviceId,
    siteId,
    status: 'registered',
    registeredBy: req.body.registeredBy || 'LOCAL_MANAGER',
    registeredAt: nowIso()
  });
  saveDb(db);

  const topic = publishToDevice(deviceId, 'config', db.siteRules[siteId] || defaultRules(siteId));
  res.json({ ok: true, device, publishedTo: topic });
});

app.post('/api/workers', (req, res) => {
  const db = loadDb();
  const workerId = req.body.workerId;
  if (!workerId) return res.status(400).json({ error: 'workerId is required' });

  const siteId = req.body.siteId || 'SITE_A';
  ensureSite(db, siteId);
  db.workers[workerId] = {
    workerId,
    name: req.body.name || 'Unnamed Worker',
    rfidUid: req.body.rfidUid || '',
    hourlyRate: Number(req.body.hourlyRate || 0),
    active: req.body.active !== false,
    siteId
  };
  saveDb(db);

  const targets = req.body.deviceId
    ? [req.body.deviceId]
    : Object.values(db.devices).filter(d => d.siteId === siteId).map(d => d.deviceId);
  const topics = targets.map(deviceId => publishToDevice(deviceId, 'workers/upsert', db.workers[workerId]));
  res.json({ ok: true, worker: db.workers[workerId], publishedTo: topics });
});

app.post('/api/managers', (req, res) => {
  const db = loadDb();
  const managerId = req.body.managerId;
  if (!managerId) return res.status(400).json({ error: 'managerId is required' });

  const siteId = req.body.siteId || 'SITE_A';
  ensureSite(db, siteId);
  db.managers[managerId] = {
    managerId,
    name: req.body.name || 'Site Manager',
    rfidUid: req.body.rfidUid || '',
    pin: req.body.pin || '1234',
    siteId,
    active: req.body.active !== false
  };

  if (!db.sites[siteId].managerId) db.sites[siteId].managerId = managerId;
  saveDb(db);

  const targets = req.body.deviceId
    ? [req.body.deviceId]
    : Object.values(db.devices).filter(d => d.siteId === siteId).map(d => d.deviceId);
  const topics = targets.map(deviceId => publishToDevice(deviceId, 'managers/upsert', db.managers[managerId]));
  res.json({ ok: true, manager: db.managers[managerId], publishedTo: topics });
});

app.post('/api/contractors', (req, res) => {
  const db = loadDb();
  const contractorId = req.body.contractorId;
  if (!contractorId) return res.status(400).json({ error: 'contractorId is required' });

  const siteId = req.body.siteId || 'SITE_A';
  ensureSite(db, siteId);
  db.contractors[contractorId] = {
    contractorId,
    name: req.body.name || 'Contractor',
    siteId,
    active: req.body.active !== false
  };
  db.sites[siteId].contractorId = contractorId;
  saveDb(db);
  res.json({ ok: true, contractor: db.contractors[contractorId] });
});

app.post('/api/rules/:siteId', (req, res) => {
  const db = loadDb();
  const siteId = req.params.siteId;
  ensureSite(db, siteId);
  const current = db.siteRules[siteId] || defaultRules(siteId);
  db.siteRules[siteId] = {
    ...current,
    ...req.body,
    siteId,
    graceMinutes: Number(req.body.graceMinutes ?? current.graceMinutes),
    fixedLateDeduction: Number(req.body.fixedLateDeduction ?? current.fixedLateDeduction),
    fullDayHours: Number(req.body.fullDayHours ?? current.fullDayHours),
    halfDayMinHours: Number(req.body.halfDayMinHours ?? current.halfDayMinHours),
    overtimeGraceMinutes: Number(req.body.overtimeGraceMinutes ?? current.overtimeGraceMinutes),
    overtimeRate: Number(req.body.overtimeRate ?? current.overtimeRate),
    lcdTimeoutSec: Number(req.body.lcdTimeoutSec ?? current.lcdTimeoutSec)
  };
  delete db.siteRules[siteId].deviceId;
  saveDb(db);

  let topics = [];
  if (req.body.deviceId) topics = [publishToDevice(req.body.deviceId, 'config', db.siteRules[siteId])];
  else topics = publishConfigToSiteDevices(db, siteId);

  res.json({ ok: true, rules: db.siteRules[siteId], publishedTo: topics });
});

app.post('/api/sessions/:id/approve', (req, res) => {
  const db = loadDb();
  const session = db.sessions.find(s => s.id === req.params.id);
  if (!session) return res.status(404).json({ error: 'Session not found' });

  session.approvalStatus = req.body.status || 'APPROVED';
  session.contractorNote = req.body.note || '';
  session.finalApprovedWage = Number(req.body.finalApprovedWage ?? session.estimatedWage ?? 0);
  session.approvedBy = req.body.approvedBy || 'LOCAL_CONTRACTOR';
  session.approvedAt = nowIso();
  session.updatedAt = nowIso();
  saveDb(db);

  res.json({ ok: true, session });
});

app.post('/api/sessions/:id/paid', (req, res) => {
  const db = loadDb();
  const session = db.sessions.find(s => s.id === req.params.id);
  if (!session) return res.status(404).json({ error: 'Session not found' });

  session.paymentStatus = 'PAID';
  session.paidAt = nowIso();
  session.updatedAt = nowIso();
  saveDb(db);

  res.json({ ok: true, session });
});

app.post('/api/simulate/attendance', (req, res) => {
  const deviceId = req.body.deviceId || 'SITE001';
  const topic = `sitepulse/${deviceId}/attendance`;
  const payload = {
    deviceId,
    siteId: req.body.siteId || 'SITE_A',
    workerId: req.body.workerId || 'W001',
    workerName: req.body.workerName || undefined,
    event: req.body.event || 'IN',
    timestamp: req.body.timestamp || nowIso(),
    gpsLat: req.body.gpsLat ?? 31.5204,
    gpsLng: req.body.gpsLng ?? 74.3587,
    hourlyRate: req.body.hourlyRate || undefined
  };
  mqttClient.publish(topic, JSON.stringify(payload));
  res.json({ ok: true, topic, payload });
});

app.listen(HTTP_PORT, () => {
  console.log(`Dashboard running on http://localhost:${HTTP_PORT}`);
  console.log(`For ESP32 MQTT host, use your computer LAN IP and port ${MQTT_PORT}, not localhost.`);
});
