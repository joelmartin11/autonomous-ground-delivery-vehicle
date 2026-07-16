# Raspberry Pi 5 — Edge Routing Unit

The Raspberry Pi 5 runs two services that together let the rover plan
routes fully offline:

1. **OSRM routing engine** (`osrm_engine/`) — a locally-built instance of the
   [Open Source Routing Machine](http://project-osrm.org/), pre-processed
   with the Multi-Level Dijkstra (MLD) algorithm against an offline map
   extract of the operating area. Listens on port `5000`.
2. **Navigation Bridge** (`navigation_bridge/`) — a small Flask service that
   the ESP32 polls every 5 seconds. It takes the rover's current position and
   the mission destination, asks OSRM for the route, and returns the bearing
   to the next waypoint. Listens on port `5001`.

The Raspberry Pi and the ESP32 talk to each other over the same Wi-Fi network
(`HOMEAUTO`, see `../config/system_config.yaml`), using mDNS hostnames
(`pi.local` / `rover.local`) so no static IP configuration is required.

## Directory Layout

```
raspberry_pi/
├── osrm_engine/
│   ├── start_osrm.sh          # launches osrm-routed against a prepared map
│   ├── test_route_request.sh  # curl-based sanity check for the OSRM server
│   └── maps/                  # generated .osrm graph files (git-ignored, see prepare_map.sh)
├── navigation_bridge/
│   ├── app.py                 # Flask bridge: OSRM -> bearing -> ESP32
│   └── requirements.txt
└── scripts/
    ├── install_osrm.sh        # one-time: build osrm-backend from source
    ├── prepare_map.sh         # one-time per region: extract/partition/customize a map
    ├── setup_pi.sh            # one-time: venv, hostname, systemd services
    └── systemd/
        ├── osrm-routed.service
        └── navigation-bridge.service
```

## First-Time Setup

```bash
cd raspberry_pi/scripts

# 1. Build the OSRM engine from source (long-running, once per Pi)
./install_osrm.sh

# 2. Download a map extract for your operating area, e.g. from Geofabrik
#    https://download.geofabrik.de/asia/india.html
#    then pre-process it into routing graph files:
./prepare_map.sh /path/to/tamil-nadu-latest.osm.pbf

# 3. Set up the Python environment, hostname, and systemd services
./setup_pi.sh

# 4. Start both services (or reboot, since they're enabled at boot)
sudo systemctl start osrm-routed.service
sudo systemctl start navigation-bridge.service
```

## Manual / Foreground Run (development)

```bash
# Terminal 1 - OSRM engine
cd raspberry_pi/osrm_engine
./start_osrm.sh

# Terminal 2 - Navigation bridge
cd raspberry_pi/navigation_bridge
python3 -m venv venv && source venv/bin/activate
pip install -r requirements.txt
python3 app.py
```

## Verifying the Route Engine

```bash
cd raspberry_pi/osrm_engine
./test_route_request.sh
```

## Verifying the Navigation Bridge

```bash
curl -X POST http://pi.local:5001/update \
  -H "Content-Type: application/json" \
  -d '{"curr_lat":12.8406,"curr_lon":80.1535,"dest_lat":12.8341,"dest_lon":80.1304,"heading":90.0}'
```

Expected response: `{"targetH": <bearing_in_degrees>}`.

## Notes

- `maps/*.osrm*` files are excluded from version control (see the repo-level
  `.gitignore`) because they are large, region-specific, and regenerable via
  `prepare_map.sh`.
- The camera-based obstacle evaluation described in the project report is a
  vision step performed on the Pi Camera v2 feed; this repository ships the
  navigation/routing bridge that was implemented and tested. The Pi Camera
  computer-vision module is noted as a future-work item in the report's
  Limitations section (project scope explicitly excludes SLAM/semantic
  mapping) and is not included here to avoid shipping placeholder logic.
