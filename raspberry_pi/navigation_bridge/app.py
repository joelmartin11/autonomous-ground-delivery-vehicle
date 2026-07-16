"""
app.py
-----------------------------------------------------------------------
Navigation Bridge — runs on the Raspberry Pi 5

Sits between the locally-running OSRM routing engine (port 5000) and the
ESP32 Navigation Execution Unit. The ESP32 POSTs its current GPS position
and the mission destination; this service asks OSRM for the offline route,
extracts the next waypoint on that route, and returns the great-circle
bearing the ESP32 should steer towards.

Runs on port 5001 so it does not conflict with osrm-routed on port 5000.
-----------------------------------------------------------------------
"""

import logging
import math

from flask import Flask, jsonify, request
import requests

app = Flask(__name__)

# This matches the port your ./osrm-routed command uses
OSRM_URL = "http://127.0.0.1:5000/route/v1/driving/"
OSRM_REQUEST_TIMEOUT_S = 4

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(message)s",
)
log = logging.getLogger("navigation_bridge")


def calculate_bearing(lat1, lon1, lat2, lon2):
    """Standard Great Circle (forward azimuth) bearing formula.

    Returns the bearing in degrees, measured clockwise from true north,
    from point (lat1, lon1) to point (lat2, lon2).
    """
    lat1, lon1, lat2, lon2 = map(math.radians, [lat1, lon1, lat2, lon2])
    d_lon = lon2 - lon1
    y = math.sin(d_lon) * math.cos(lat2)
    x = math.cos(lat1) * math.sin(lat2) - (
        math.sin(lat1) * math.cos(lat2) * math.cos(d_lon)
    )
    return (math.degrees(math.atan2(y, x)) + 360) % 360


@app.route("/update", methods=["POST"])
def update():
    """Compute the next steering heading for the rover.

    Expects a JSON body:
        {
          "curr_lat": <float>, "curr_lon": <float>,
          "dest_lat": <float>, "dest_lon": <float>,
          "heading":  <float>   (rover's current fused heading, for logging)
        }

    Returns:
        {"targetH": <float>}                  on a valid route
        {"targetH": -1, "status": "Arrived"}   when the rover has reached
                                                the final waypoint
        {"targetH": -1, "error": "<message>"}  on failure
    """
    try:
        data = request.get_json(force=True)
        c_lat, c_lon = data["curr_lat"], data["curr_lon"]
        d_lat, d_lon = data["dest_lat"], data["dest_lon"]

        # 1. Ask local OSRM for the path
        r = requests.get(
            f"{OSRM_URL}{c_lon},{c_lat};{d_lon},{d_lat}"
            f"?overview=full&geometries=geojson",
            timeout=OSRM_REQUEST_TIMEOUT_S,
        )
        r.raise_for_status()
        res = r.json()

        if res.get("code") != "Ok" or not res.get("routes"):
            log.warning("OSRM returned no route: %s", res.get("code"))
            return jsonify({"targetH": -1, "error": "no_route"})

        # 2. Get the next waypoint coordinate
        # line[0] is roughly where you are, line[1] is where you need to
        # head towards next.
        line = res["routes"][0]["geometry"]["coordinates"]

        if len(line) > 1:
            next_p = line[1]
            target_h = calculate_bearing(c_lat, c_lon, next_p[1], next_p[0])
            log.info(
                "Rover at %.6f,%.6f -> Next waypoint: %.6f,%.6f -> Heading: %.1f deg",
                c_lat, c_lon, next_p[1], next_p[0], target_h,
            )
            return jsonify({"targetH": round(target_h, 1)})

        return jsonify({"targetH": -1, "status": "Arrived"})

    except requests.RequestException as e:
        log.error("OSRM request failed: %s", e)
        return jsonify({"targetH": -1, "error": f"osrm_unreachable: {e}"})
    except (KeyError, TypeError) as e:
        log.error("Malformed request body: %s", e)
        return jsonify({"targetH": -1, "error": f"bad_request: {e}"})
    except Exception as e:  # noqa: BLE001 - last-resort guard for the loop above
        log.exception("Unexpected error in /update")
        return jsonify({"targetH": -1, "error": str(e)})


@app.route("/health", methods=["GET"])
def health():
    """Simple liveness probe used by systemd / monitoring."""
    return jsonify({"status": "ok"})


if __name__ == "__main__":
    # We run the Bridge on port 5001 so it doesn't conflict with OSRM on 5000
    app.run(host="0.0.0.0", port=5001)
