#!/usr/bin/env bash
#
# prepare_map.sh
# -----------------------------------------------------------------------
# Pre-processes a raw OpenStreetMap extract (.osm.pbf) into the .osrm
# graph files used by osrm-routed, using the MLD (Multi-Level Dijkstra)
# pipeline. Download a regional extract first, e.g. from Geofabrik:
#   https://download.geofabrik.de/asia/india.html
#
# Usage:
#   ./prepare_map.sh /path/to/region.osm.pbf
#
# Output:
#   The resulting map.osrm* files are copied into
#   raspberry_pi/osrm_engine/maps/ so start_osrm.sh can find them.
# -----------------------------------------------------------------------

set -euo pipefail

if [ $# -lt 1 ]; then
  echo "Usage: $0 /path/to/region.osm.pbf"
  exit 1
fi

OSRM_BACKEND_DIR="${OSRM_BACKEND_DIR:-$HOME/osrm-backend}"
PBF_FILE="$1"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MAPS_DIR="$SCRIPT_DIR/../osrm_engine/maps"

if [ ! -f "$PBF_FILE" ]; then
  echo "ERROR: $PBF_FILE not found."
  exit 1
fi

cd "$OSRM_BACKEND_DIR/build"

echo "== Extracting (car profile) =="
./osrm-extract "$PBF_FILE" -p ../profiles/car.lua

BASENAME="$(basename "$PBF_FILE" .osm.pbf)"

echo "== Partitioning =="
./osrm-partition "$OSRM_BACKEND_DIR/$BASENAME.osrm"

echo "== Customizing =="
./osrm-customize "$OSRM_BACKEND_DIR/$BASENAME.osrm"

mkdir -p "$MAPS_DIR"
cp "$OSRM_BACKEND_DIR/$BASENAME".osrm* "$MAPS_DIR/"
# Standardize on map.osrm as the filename start_osrm.sh expects
for f in "$MAPS_DIR/$BASENAME".osrm*; do
  ext="${f#*$BASENAME.osrm}"
  cp "$f" "$MAPS_DIR/map.osrm${ext}"
done

echo "== Done. Map files ready in $MAPS_DIR =="
