# ESP32 Firmware — Navigation Execution Unit

This sketch runs on the ESP32 and is responsible for real-time motor control,
sensor fusion, obstacle avoidance, the on-board Wi-Fi control panel, and SMS
mission control via SIM800L. It receives target headings from the Raspberry Pi
5 OSRM bridge (see `../raspberry_pi/`) over Wi-Fi.

## Required Arduino Libraries

Install these via the Arduino IDE Library Manager (or `arduino-cli lib install`):

| Library | Purpose |
|---|---|
| `TinyGPSPlus` | Parsing NMEA sentences from the Ublox NEO-M8N GPS |
| `Adafruit Unified Sensor` | Sensor abstraction layer required by the HMC5883 driver |
| `Adafruit HMC5883 Unified` | Compass / magnetometer driver |
| `MPU6050` (Electronic Cats / jrowberg i2cdevlib fork) | IMU driver |
| `WiFi`, `WebServer`, `HTTPClient`, `ESPmDNS`, `Wire` | Bundled with the ESP32 Arduino core |

Board package: **esp32 by Espressif Systems** (tested on ESP32 Dev Module).

## Wiring / Pin Map

| Function | ESP32 Pin |
|---|---|
| Motor A PWM (`PWMA`) | GPIO 25 |
| Motor A IN1 (`AIN1`) | GPIO 26 |
| Motor A IN2 (`AIN2`) | GPIO 27 |
| Motor B PWM (`PWMB`) | GPIO 14 |
| Motor B IN1 (`BIN1`) | GPIO 12 |
| Motor B IN2 (`BIN2`) | GPIO 13 |
| Motor driver Standby (`STBY`) | GPIO 33 |
| Ultrasonic Trigger (`TRIG_PIN`) | GPIO 4 |
| Ultrasonic Echo (`ECHO_PIN`) | GPIO 5 |
| GPS RX (module TX → ESP32) | GPIO 34 (`HardwareSerial(2)`, RX only) |
| SIM800L RX | GPIO 16 |
| SIM800L TX | GPIO 17 |
| IMU + Compass (I2C) | SDA = GPIO 21, SCL = GPIO 22 |

Motor driver: **TB6612FNG** dual H-bridge, one channel per side (tank steer,
left side and right side wired in parallel to the corresponding channel).

## Configuration

Edit the top of `rover_controller.ino` before flashing:

```cpp
const char* ssid = "HOMEAUTO";        // Wi-Fi network shared with the Raspberry Pi
const char* password = "1234567890";
const char* piServer = "http://pi.local:5001/update"; // Raspberry Pi navigation bridge
```

The Raspberry Pi advertises itself on the network as `pi.local` via Avahi/mDNS
(see `../raspberry_pi/README.md`), and the ESP32 registers itself as `rover.local`.

## Runtime Endpoints (served by the ESP32 web server on port 80)

| Route | Description |
|---|---|
| `/` | Rover Master Console web UI |
| `/data` | JSON telemetry: heading, GPS, distance, auto-mode state |
| `/cmd?m=F\|B\|L\|R\|S` | Manual drive command |
| `/settarget?lat=...&lon=...` | Start autonomous navigation to a coordinate |
| `/abort` | Abort the current autonomous mission |
| `/toggleobs` | Enable/disable the ultrasonic obstacle sensor |
| `/speed?v=120-255` | Set drive PWM speed |
| `/cal` | Run compass calibration routine (rotates rover for 8s) |
| `/setnorth` | Zero the compass heading to the rover's current facing |

## SMS Commands (via SIM800L, independent of Wi-Fi)

| SMS Text | Effect |
|---|---|
| `STATUS` | Replies with GPS position, obstacle distance, and heading |
| `LOC` | Replies with a Google Maps link to the current position |
| `CAL` | Runs compass calibration |
| `SETNORTH` | Zeroes north offset to current heading |
| `STOP` | Emergency stop, cancels any active mission |
| `GO<lat>,<lon>` | Sets destination and starts autonomous navigation |

## Flashing

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 rover_controller.ino
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 rover_controller.ino
```
