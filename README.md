# SitePulse ESP32 Demo Firmware

PlatformIO Arduino firmware scaffold for the Smart Construction Site Workforce & Wage Monitoring System demo.

## Hardware Assumptions

- ESP32 DevKit
- RC522 RFID over SPI
- SPI microSD module
- SPI TFT 3.2 inch display using TFT_eSPI, default driver set to ILI9341 in `platformio.ini`
- NEO-6M GPS connected GPS TX -> GPIO34
- SIM900A cellular modem over UART2. Note: SIM900A is GSM/GPRS, not LTE.
- 4x4 keypad through PCF8574 I2C expander at 0x20
- Active buzzer
- Battery voltage divider on GPIO36

## Pin Map

| Device | ESP32 Pin |
|---------------|----|
| SPI SCK       | 18 |
| SPI MISO      | 19 |
| SPI MOSI      | 23 |
| RC522 CS      | 27 |
| RC522 RST     | 33 |
| SD CS         | 13 |
| TFT CS        | 32 |
| TFT DC        | 25 |
| TFT RST       | 26 |
| PCF8574 SDA   | 21 |
| PCF8574 SCL   | 22 |
| GPS RX        | 34 |
| SIM900 RX     | 35 |
| SIM900 TX     | 17 |
| SIM900 PWRKEY | 4  |
| Battery ADC   | 36 |
| Buzzer        | 14 |

## Keypad Shortcuts

- `A`: Manual worker ID check-in/check-out
- `B`: Show battery percentage
- `C`: Request sync
- `D`: Device status
- Manager RFID + PIN opens admin menu

## Admin Menu

- `1`: Add worker
- `2`: Set worker hourly rate
- `3`: Set shift start/end time
- `4`: Set grace/overtime grace
- `5`: Set fixed late deduction
- `0` or `*`: Exit

## SD Card Files

Place these on SD card root or upload the `data/` folder contents manually:

- `/config.json`
- `/workers.csv`
- `/managers.csv`
- `/sessions.csv`
- `/pending_logs.csv`
- `/pending_employee_changes.csv`

## MQTT Topics

Device publishes/subscribes using:

- `sitepulse/<deviceName>/attendance`
- `sitepulse/<deviceName>/employee_changes`
- `sitepulse/<deviceName>/heartbeat`
- `sitepulse/<deviceName>/battery`
- `sitepulse/<deviceName>/config`
- `sitepulse/<deviceName>/workers/upsert`
- `sitepulse/<deviceName>/ota/command`

## OTA Note

OTA is guarded by an `OtaManager` scaffold. It intentionally does not auto-flash firmware yet because SIM900A/GPRS is not ideal for secure large firmware download. Recommended production OTA:

1. Backend sends signed OTA manifest over MQTT.
2. Device checks device/site/token/host allowlist/battery/manager approval.
3. Device downloads firmware.
4. Device verifies SHA256/signature.
5. ESP32 `Update` writes firmware and reboots.
6. Backend confirms new firmware heartbeat.

For real LTE OTA, replace SIM900A with SIM7600/A7670/EC200U.

## Firmware Code Structure

The project is intentionally split into small manager modules instead of one large Arduino sketch:

- `main.cpp`: FreeRTOS task creation and application scheduling.
- `AttendanceManager`: RFID/manual attendance state machine, manager menu, wage estimate logic.
- `StorageManager`: SD-card local database, active sessions, offline sync queues.
- `ConnectivityManager`: SIM900A/GPRS, MQTT sync, remote config and worker download placeholders.
- `GpsManager`: GPS capture only during attendance events.
- `DisplayManager`: TFT UI and inactivity timeout.
- `BatteryMonitor`: ADC-based battery percentage estimate.
- `OtaManager`: guarded OTA policy scaffold.

The source files now include Doxygen-style module and function comments so the code can be understood and extended more easily.
