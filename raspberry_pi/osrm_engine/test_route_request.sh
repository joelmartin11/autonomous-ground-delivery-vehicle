#!/usr/bin/env bash
#
# test_route_request.sh
# -----------------------------------------------------------------------
# Quick sanity check that the local OSRM engine (started via start_osrm.sh)
# is up and returning routes. Pass two "lon,lat" pairs, or run with no
# arguments to use the campus test coordinates referenced in the project
# report (Chennai, Vandalur-Kelambakkam Road area).
#
# Usage:
#   ./test_route_request.sh
#   ./test_route_request.sh "80.1535,12.8406" "80.1304,12.8341"
# -----------------------------------------------------------------------

set -euo pipefail

OSRM_PORT="${OSRM_PORT:-5000}"
FROM="${1:-80.1535,12.8406}"
TO="${2:-80.1304,12.8341}"

curl -s "http://localhost:${OSRM_PORT}/route/v1/driving/${FROM};${TO}?overview=full&geometries=geojson" | python3 -m json.tool
