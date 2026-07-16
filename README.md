# Autonomous Ground Delivery Vehicle (AGDV)

> **Offline autonomous delivery rover with ESP32 navigation, Raspberry Pi 5 OSRM routing, GPS+IMU sensor fusion, and GSM mission control — no internet required.**

A final-year B.Tech project from the School of Electronics Engineering, **Vellore Institute of Technology Chennai** (April 2026).

**Authors:** Vishvaa A · Joel Martin J · Sreejjesh K V  
**Supervisor:** Dr. Patri Upender

---

<p align="center">
  <img src="media/rover_front.jpg" alt="Assembled AGDV Rover" width="600"/>
</p>

---

## Table of Contents

- [Overview](#overview)
- [System Architecture](#system-architecture)
- [Hardware Components](#hardware-components)
- [Repository Layout](#repository-layout)
- [Quick Start](#quick-start)
  - [Raspberry Pi 5 Setup](#raspberry-pi-5-setup)
  - [ESP32 Firmware](#esp32-firmware)
- [Control Interfaces](#control-interfaces)
- [SMS Commands](#sms-commands)
- [Configuration](#configuration)
- [Known Limitations](#known-limitations)
- [License](#license)

---

## Overview

Last-mile delivery in confined environments (university campuses, hospitals, industrial parks) is hard to automate reliably because:

- Cloud-based maps and navigation require stable internet — unreliable indoors or on busy campuses.
- Standard GPS accuracy (~1–2 m) needs sensor fusion to be usable.
- A rover needs a fallback communication channel independent of Wi-Fi.

This project solves all three with a **dual-controller, fully offline design**:

| Layer | Hardware | Role |
|---|---|---|
| Edge Routing | Raspberry Pi 5 | Runs OSRM offline, generates waypoints, serves navigation bridge on port 5001 |
| Navigation Execution | ESP32 | Reads GPS + IMU + compass, drives motors, hosts the web control panel, handles SMS |

The Raspberry Pi and ESP32 communicate over a local Wi-Fi network. No cloud connection is needed at any point during a delivery mission.

---

## System Architecture

```
User Mobile App / SMS
        │
        ▼
  SIM800L GSM Module ──► ESP32 (rover.local)
                              │
              ┌───────────────┤
              │               │
        Ultrasonic         WiFi POST every 5 s
        HC-SR04            (curr pos + dest)
              │               │
        Stop if         ┌─────▼──────┐
        obstacle < 25cm │ Pi 5        │  pi.local:5001
                        │ Flask       │──► OSRM :5000
                        │ Bridge      │    (offline map)
                        └─────┬──────┘
                              │
                        targetH (bearing °)
                              │
                        ESP32 proportional
                        navigation loop
                              │
                        TB6612FNG motor driver
                              │
                        4 × DC motors (tank steer)
```

---

## Hardware Components

| Component | Part | Interface |
|---|---|---|
| Microcontroller | ESP32 Dev Module | — |
| Edge Computer | Raspberry Pi 5 | — |
| GPS | Ublox NEO-M8N | UART (GPIO 34) |
| IMU | MPU6050 | I2C (SDA 21 / SCL 22) |
| Compass | HMC5883L | I2C |
| GSM | SIM800L | UART (GPIO 16/17) |
| Obstacle sensor | HC-SR04 ultrasonic | GPIO 4 (TRIG) / 5 (ECHO) |
| Camera | Raspberry Pi Camera v2 | CSI |
| Motor driver | TB6612FNG | GPIO 12/13/14/25/26/27/33 |
| Drive motors | 4 × DC motors | Differential / tank steer |
| Battery | 2500 mAh 60C LiPo | — |
| Voltage regulator | XL4015E1 | — |

---

## Repository Layout

```
autonomous_ground_delivery_vehicle/
├── esp32_firmware/
│   ├── rover_controller.ino   # Main ESP32 sketch
│   └── README.md              # Wiring, libraries, endpoints
├── raspberry_pi/
│   ├── navigation_bridge/
│   │   ├── app.py             # Flask: OSRM → bearing → ESP32
│   │   └── requirements.txt
│   ├── osrm_engine/
│   │   ├── start_osrm.sh      # Launch osrm-routed
│   │   └── test_route_request.sh
│   ├── scripts/
│   │   ├── install_osrm.sh    # Build OSRM from source
│   │   ├── prepare_map.sh     # Pre-process a .osm.pbf extract
│   │   ├── setup_pi.sh        # venv + hostname + systemd
│   │   └── systemd/
│   │       ├── osrm-routed.service
│   │       └── navigation-bridge.service
│   └── README.md
├── config/
│   └── system_config.yaml     # All system parameters in one place
├── docs/
│   └── Project_Report.pdf
├── media/
│   ├── rover_front.jpg
│   ├── app_telemetry.jpg
│   ├── app_destination.jpg
│   ├── app_map.jpg
│   └── project_demo.mp4
├── .github/
│   ├── ISSUE_TEMPLATE/
│   └── PULL_REQUEST_TEMPLATE.md
├── .gitignore
├── CONTRIBUTING.md
└── LICENSE
```

---

## Quick Start

### Raspberry Pi 5 Setup

```bash
git clone https://github.com/joelmartin11/autonomous-ground-delivery-vehicle.git
cd autonomous-ground-delivery-vehicle/raspberry_pi/scripts

# 1. Build the OSRM routing engine (one-time, takes ~30 min on a Pi 5)
./install_osrm.sh

# 2. Download a map extract for your region from https://download.geofabrik.de
#    and pre-process it into routing graph files
./prepare_map.sh /path/to/tamil-nadu-latest.osm.pbf

# 3. Install the Python venv, set hostname to 'pi', and enable systemd services
./setup_pi.sh

# 4. Start both services (or just reboot)
sudo systemctl start osrm-routed.service
sudo systemctl start navigation-bridge.service
```

Verify the navigation bridge is working:

```bash
curl -X POST http://pi.local:5001/update \
  -H "Content-Type: application/json" \
  -d '{"curr_lat":12.8406,"curr_lon":80.1535,"dest_lat":12.8341,"dest_lon":80.1304,"heading":90.0}'
# Expected: {"targetH": <bearing_degrees>}
```

### ESP32 Firmware

1. Open `esp32_firmware/rover_controller.ino` in the **Arduino IDE**.
2. Install the required libraries (see `esp32_firmware/README.md`).
3. Edit the Wi-Fi credentials and Pi server URL at the top of the sketch if needed.
4. Select board **ESP32 Dev Module** and flash.

The ESP32 will appear on your network as `rover.local` and serve the web control panel on port `80`.

---

## Control Interfaces

### Web Control Panel (served by the ESP32 at `http://rover.local`)

Access from any browser on the same Wi-Fi network.

<p align="center">
  <img src="media/app_telemetry.jpg" alt="App telemetry screen" width="300"/>
  &nbsp;&nbsp;
  <img src="media/app_destination.jpg" alt="App destination screen" width="300"/>
</p>

Features:
- Live heading, obstacle distance, and GPS coordinates
- Manual drive controls (FWD / REV / L / R / STOP)
- Adjustable drive speed (PWM 120–255)
- Compass calibration and north-zeroing
- Enable/disable obstacle sensor
- Enter destination lat/lon and start autonomous navigation
- Abort mission button

### Map View

<p align="center">
  <img src="media/app_map.jpg" alt="App map view" width="300"/>
</p>

The app's Map tab shows the rover's real-time GPS position on a Mapbox dark map.

---

## SMS Commands

Send any of the following via SMS to the SIM800L SIM number (works even when Wi-Fi is unavailable):

| Command | Action |
|---|---|
| `STATUS` | Reply with current GPS position, obstacle distance, and heading |
| `LOC` | Reply with a Google Maps link to the rover's current position |
| `CAL` | Run compass calibration (rover spins for 8 s) |
| `SETNORTH` | Zero the heading offset to the rover's current facing |
| `STOP` | Emergency stop — cancels any active autonomous mission |
| `GO<lat>,<lon>` | Set destination and start autonomous navigation (e.g. `GO12.8341,80.1304`) |

---

## Configuration

All tunable parameters are documented in [`config/system_config.yaml`](config/system_config.yaml). Key values:

| Parameter | Default | Description |
|---|---|---|
| `heading_tolerance_deg` | 8° | Drive straight if heading error is within this range |
| `turn_threshold_deg` | 30° | Spin in place if heading error exceeds this |
| `obstacle_threshold_cm` | 25 cm | Stop the rover if an obstacle is detected within this distance |
| `pi_sync_interval_ms` | 5000 ms | How often the ESP32 polls the Pi for a new waypoint bearing |
| `default_speed_pwm` | 180 | Default motor PWM (range 120–255) |

---

## Known Limitations

- GSM commands have an inherent 3–10 s delay due to the SMS protocol.
- GPS accuracy outdoors is 1–2 m; performance degrades indoors.
- Tank steering produces rotational-in-place turns rather than smooth arcs.
- Camera-based obstacle avoidance (Pi Camera v2 + OpenCV) is implemented on the hardware but not included in this repository — noted as future work in the project report.
- OSRM map files are not included in the repo (too large); generate them with `prepare_map.sh`.

---

## License

[MIT](LICENSE) © 2026 Joel Martin J
