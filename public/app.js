async function api(path, options) {
  const res = await fetch(path, {
    headers: { 'Content-Type': 'application/json' },
    ...options
  });
  if (!res.ok) throw new Error(await res.text());
  return res.json();
}

function fmtTime(iso) {
  if (!iso) return '-';
  return new Date(iso).toLocaleString();
}

function money(v) {
  return `Rs. ${Number(v || 0).toFixed(0)}`;
}

function badge(text) {
  const t = String(text || '').toUpperCase();
  let cls = 'badge';
  if (t.includes('APPROVED') || t.includes('FULL') || t.includes('PAID') || t.includes('ACTIVE') || t.includes('ONLINE')) cls += ' good';
  if (t.includes('PENDING') || t.includes('HALF') || t.includes('OPEN') || t.includes('REGISTERED')) cls += ' warn';
  if (t.includes('REJECT') || t.includes('SHORT') || t.includes('CORRECTION') || t.includes('OFFLINE')) cls += ' bad';
  return `<span class="${cls}">${text || '-'}</span>`;
}

function showRole(id, btn) {
  document.querySelectorAll('.role-page').forEach(el => el.classList.remove('active'));
  document.querySelectorAll('.role-switch button').forEach(el => el.classList.remove('active'));
  document.getElementById(id).classList.add('active');
  btn.classList.add('active');
}

function getFormData(form) {
  const data = Object.fromEntries(new FormData(form).entries());
  for (const key of Object.keys(data)) {
    if (data[key] === '') delete data[key];
  }
  return data;
}

async function loadSummary() {
  const s = await api('/api/summary');
  const items = [
    ['Sites', s.sites],
    ['Devices', s.devices],
    ['Workers', s.workers],
    ['Managers', s.managers],
    ['Events Today', s.eventsToday],
    ['Open Sessions', s.openSessions],
    ['Pending Approval', s.pendingApprovals],
    ['Approved Wage Today', money(s.approvedWageToday)]
  ];
  document.getElementById('summaryCards').innerHTML = items.map(([label, value]) => `
    <div class="card"><div class="label">${label}</div><div class="value">${value}</div></div>
  `).join('');
}

async function loadSites() {
  const sites = await api('/api/sites');
  document.getElementById('companySiteRows').innerHTML = sites.map(s => `
    <tr>
      <td>${s.siteId}</td>
      <td>${s.siteName || '-'}</td>
      <td>${s.location || '-'}</td>
      <td>${s.managerId || '-'}</td>
      <td>${s.contractorId || '-'}</td>
      <td>${badge(s.status)}</td>
    </tr>
  `).join('');
}

async function loadAttendance() {
  const rows = await api('/api/attendance-events');
  document.getElementById('attendanceRows').innerHTML = rows.map(e => `
    <tr>
      <td>${fmtTime(e.timestamp)}</td>
      <td>${e.workerName || e.workerId}</td>
      <td>${badge(e.eventType)}</td>
      <td>${e.siteId}</td>
      <td>${e.deviceId}</td>
      <td>${e.gpsLat ? `${e.gpsLat}, ${e.gpsLng}` : '-'}</td>
    </tr>
  `).join('');
}

async function loadDevices() {
  const rows = await api('/api/devices');
  document.getElementById('deviceRows').innerHTML = rows.map(d => `
    <tr>
      <td>${d.deviceName || d.deviceId}<br><small>${d.deviceId}</small></td>
      <td>${d.siteId || '-'}</td>
      <td>${d.batteryPercent ?? '-'}%</td>
      <td>${d.signal ?? '-'}</td>
      <td>${d.firmwareVersion || '-'}</td>
      <td>${fmtTime(d.lastSeen)}</td>
      <td>${badge(d.status)}</td>
    </tr>
  `).join('');
}

async function loadManagers() {
  const rows = await api('/api/managers');
  document.getElementById('managerRows').innerHTML = rows.map(m => `
    <tr>
      <td>${m.managerId}</td>
      <td>${m.name}</td>
      <td>${m.rfidUid || '-'}</td>
      <td>${m.siteId || '-'}</td>
      <td>${m.active ? 'Yes' : 'No'}</td>
    </tr>
  `).join('');
}

async function loadWorkers() {
  const rows = await api('/api/workers');
  document.getElementById('workerRows').innerHTML = rows.map(w => `
    <tr>
      <td>${w.workerId}</td>
      <td>${w.name}</td>
      <td>${w.rfidUid || '-'}</td>
      <td>${money(w.hourlyRate)}/hr</td>
      <td>${w.siteId || '-'}</td>
      <td>${w.active ? 'Yes' : 'No'}</td>
    </tr>
  `).join('');
}

async function approveSession(id, status) {
  const note = status === 'APPROVED' ? 'Approved from contractor dashboard.' : 'Rejected from contractor dashboard.';
  await api(`/api/sessions/${id}/approve`, {
    method: 'POST',
    body: JSON.stringify({ status, note })
  });
  await refresh();
}

async function markPaid(id) {
  await api(`/api/sessions/${id}/paid`, { method: 'POST', body: '{}' });
  await refresh();
}

async function loadSessions() {
  const rows = await api('/api/sessions');
  document.getElementById('sessionRows').innerHTML = rows.map(s => `
    <tr>
      <td>${s.workerName || s.workerId}</td>
      <td>${s.siteId || '-'}</td>
      <td>${fmtTime(s.checkInTime)}</td>
      <td>${fmtTime(s.checkOutTime)}</td>
      <td>${s.totalHours ?? 0}</td>
      <td>${badge(s.dayStatus)}</td>
      <td>${s.overtimeHours || 0}h<br>${money(s.overtimeAmount)}</td>
      <td>${money(s.lateDeduction)}</td>
      <td>${money(s.finalApprovedWage ?? s.estimatedWage)}</td>
      <td>${badge(s.approvalStatus)}<br>${badge(s.paymentStatus)}</td>
      <td>
        <button class="small" onclick="approveSession('${s.id}', 'APPROVED')">Approve</button>
        <button class="small danger" onclick="approveSession('${s.id}', 'REJECTED')">Reject</button>
        <button class="small secondary" onclick="markPaid('${s.id}')">Paid</button>
      </td>
    </tr>
  `).join('');
  loadWorkerPortal();
}

async function loadRules() {
  const siteId = document.querySelector('#rulesForm input[name="siteId"]').value || 'SITE_A';
  const r = await api(`/api/rules/${siteId}`);
  document.getElementById('rulesPreview').textContent = JSON.stringify(r, null, 2);
  for (const [k, v] of Object.entries(r)) {
    const el = document.querySelector(`#rulesForm [name="${k}"]`);
    if (el) el.value = v;
  }
}

async function loadWorkerPortal() {
  const workerId = document.querySelector('#workerLookupForm input[name="workerId"]').value || 'W001';
  const sessions = await api('/api/sessions');
  const rows = sessions.filter(s => String(s.workerId) === String(workerId));
  document.getElementById('workerPortalTitle').textContent = `Worker Records: ${workerId}`;
  document.getElementById('workerPortalRows').innerHTML = rows.map(s => `
    <tr>
      <td>${s.siteId || '-'}</td>
      <td>${fmtTime(s.checkInTime)}</td>
      <td>${fmtTime(s.checkOutTime)}</td>
      <td>${s.totalHours ?? 0}</td>
      <td>${badge(s.dayStatus)}</td>
      <td>${money(s.finalApprovedWage ?? s.estimatedWage)}</td>
      <td>${badge(s.approvalStatus)}</td>
      <td>${badge(s.paymentStatus)}</td>
    </tr>
  `).join('');
}

async function refresh() {
  await Promise.all([
    loadSummary(),
    loadSites(),
    loadAttendance(),
    loadDevices(),
    loadManagers(),
    loadWorkers(),
    loadSessions(),
    loadRules().catch(() => {})
  ]);
}

async function simulateInOut() {
  const now = new Date();
  const inTime = new Date(now.getTime() - 9.4 * 60 * 60 * 1000).toISOString();
  await api('/api/simulate/attendance', {
    method: 'POST',
    body: JSON.stringify({ deviceId: 'SITE001', siteId: 'SITE_A', workerId: 'W002', workerName: 'Ahmed Raza', event: 'IN', timestamp: inTime, hourlyRate: 300 })
  });
  await api('/api/simulate/attendance', {
    method: 'POST',
    body: JSON.stringify({ deviceId: 'SITE001', siteId: 'SITE_A', workerId: 'W002', workerName: 'Ahmed Raza', event: 'OUT', timestamp: now.toISOString(), hourlyRate: 300 })
  });
  await refresh();
}

document.getElementById('siteForm').addEventListener('submit', async (e) => {
  e.preventDefault();
  await api('/api/sites', { method: 'POST', body: JSON.stringify(getFormData(e.target)) });
  e.target.reset();
  await refresh();
});

document.getElementById('deviceRegisterForm').addEventListener('submit', async (e) => {
  e.preventDefault();
  await api('/api/devices/register', { method: 'POST', body: JSON.stringify(getFormData(e.target)) });
  e.target.reset();
  await refresh();
});

document.getElementById('managerForm').addEventListener('submit', async (e) => {
  e.preventDefault();
  await api('/api/managers', { method: 'POST', body: JSON.stringify(getFormData(e.target)) });
  e.target.reset();
  await refresh();
});

document.getElementById('workerForm').addEventListener('submit', async (e) => {
  e.preventDefault();
  const data = getFormData(e.target);
  data.hourlyRate = Number(data.hourlyRate || 0);
  await api('/api/workers', { method: 'POST', body: JSON.stringify(data) });
  e.target.reset();
  await refresh();
});

document.getElementById('rulesForm').addEventListener('submit', async (e) => {
  e.preventDefault();
  const data = getFormData(e.target);
  const siteId = data.siteId || 'SITE_A';
  await api(`/api/rules/${siteId}`, { method: 'POST', body: JSON.stringify(data) });
  await refresh();
});

document.getElementById('workerLookupForm').addEventListener('submit', async (e) => {
  e.preventDefault();
  await loadWorkerPortal();
});

refresh();
setInterval(refresh, 2500);
