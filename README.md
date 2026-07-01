# SitePulse Local Dashboard

Localhost role-based dashboard for the **Smart Construction Site Workforce & Wage Monitoring System** demo.

This project runs everything locally:

- MQTT broker on port `1883`
- Backend MQTT subscriber
- JSON database
- Web dashboard on `http://localhost:3000`
- Simulator for testing without ESP32

## Role-Based Dashboard

The UI is split into four demo workspaces:

1. **Construction Company**
   - View all sites
   - View all devices
   - View live attendance
   - View payroll/approval summary

2. **Manager / Site Setup**
   - Create a new site
   - Register a device to a specific site
   - Add manager RFID + PIN
   - Add/update workers
   - Configure site rules
   - Push rules/workers/managers to the assigned device through MQTT

3. **Contractor Review**
   - Review attendance sessions
   - Approve/reject wage records
   - Mark records as paid

4. **Worker View**
   - Enter worker ID
   - View own attendance, wage, approval, and payment status

## 1. Install

```bash
cd sitepulse_local_dashboard
npm install
```

## 2. Start local backend + dashboard

```bash
npm start
```

Open:

```text
http://localhost:3000
```

## 3. Test without ESP32

Open a second terminal:

```bash
npm run simulate
```

Or use the **Simulate IN/OUT** button on the dashboard.

## 4. ESP32 MQTT Settings

The ESP32 cannot connect to `localhost` because `localhost` means the ESP32 itself.

Use your computer LAN IP address instead.

Example:

```cpp
mqtt_host = "192.168.1.50";
mqtt_port = 1883;
```

Find your IP:

Windows:

```bash
ipconfig
```

Linux/macOS:

```bash
ifconfig
```

## MQTT Topics

Device publishes:

```text
sitepulse/{deviceId}/attendance
sitepulse/{deviceId}/employee_changes
sitepulse/{deviceId}/battery
sitepulse/{deviceId}/heartbeat
```

Dashboard/backend publishes to device:

```text
sitepulse/{deviceId}/config
sitepulse/{deviceId}/workers/upsert
sitepulse/{deviceId}/managers/upsert
```

## Device Registration Flow

1. Manager creates or selects a site.
2. Manager registers device ID to that site.
3. Dashboard stores the mapping in `db.json`.
4. Dashboard publishes the site rules to `sitepulse/{deviceId}/config`.
5. ESP32 should save the received config locally on SD card.

This allows multiple devices and multiple sites to be shown in the local demo without deploying anything online.
