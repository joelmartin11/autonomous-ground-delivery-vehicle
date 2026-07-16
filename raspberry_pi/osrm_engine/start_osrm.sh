#!/usr/bin/env bash
#
# start_osrm.sh
# -----------------------------------------------------------------------
# Starts the locally-built OSRM routing engine (Multi-Level Dijkstra
# algorithm) against a pre-processed map extract for offline route
# calculation on the Raspberry Pi 5.
#
# Usage:
#   ./start_osrm.sh [path/to/map.osrm]
#
# If no path is given it defaults to ./maps/map.osrm relative to this
# script, and to the osrm-backend build directory installed under
# ~/osrm-backend (see raspberry_pi/scripts/install_osrm.sh).
# -----------------------------------------------------------------------

set -euo pipefail

OSRM_BACKEND_DIR="${OSRM_BACKEND_DIR:-$HOME/osrm-backend}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MAP_FILE="${1:-$SCRIPT_DIR/maps/map.osrm}"
OSRM_PORT="${OSRM_PORT:-5000}"

if [ ! -x "$OSRM_BACKEND_DIR/build/osrm-routed" ]; then
  echo "ERROR: osrm-routed binary not found at $OSRM_BACKEND_DIR/build/osrm-routed"
  echo "Run raspberry_pi/scripts/install_osrm.sh first to build OSRM."
  exit 1
fi

if [ ! -f "$MAP_FILE" ]; then
  echo "ERROR: Map file not found at $MAP_FILE"
  echo "Prepare it first with raspberry_pi/scripts/prepare_map.sh <region>.osm.pbf"
  exit 1
fi

echo "Starting OSRM (algorithm=MLD) on port $OSRM_PORT using $MAP_FILE"
cd "$OSRM_BACKEND_DIR"
exec ./build/osrm-routed --algorithm mld --port "$OSRM_PORT" "$MAP_FILE"
