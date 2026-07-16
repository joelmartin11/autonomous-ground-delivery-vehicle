#!/usr/bin/env bash
#
# install_osrm.sh
# -----------------------------------------------------------------------
# Installs build dependencies and compiles osrm-backend from source on a
# Raspberry Pi 5 (Raspberry Pi OS / Debian based). Run this once during
# initial setup.
# -----------------------------------------------------------------------

set -euo pipefail

echo "== Updating system packages =="
sudo apt update && sudo apt upgrade -y

echo "== Installing build dependencies =="
sudo apt install -y \
  git cmake build-essential \
  libboost-all-dev libtbb-dev \
  lua5.2 liblua5.2-dev \
  libbz2-dev libxml2-dev libzip-dev \
  pkg-config

echo "== Cloning osrm-backend =="
cd "$HOME"
if [ ! -d "osrm-backend" ]; then
  git clone https://github.com/Project-OSRM/osrm-backend.git
fi
cd osrm-backend
mkdir -p build && cd build

echo "== Building OSRM (this can take a while on a Pi) =="
cmake ..
cmake --build . -- -j"$(nproc)"

echo "== OSRM build complete =="
echo "Binaries are available at $HOME/osrm-backend/build/"
echo "Next: run prepare_map.sh <region>.osm.pbf to process a map extract."
