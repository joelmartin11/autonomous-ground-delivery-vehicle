#!/usr/bin/env bash
#
# setup_pi.sh
# -----------------------------------------------------------------------
# End-to-end setup for the Raspberry Pi 5 side of the AGDV project:
#   1. Installs Python + Avahi (mDNS) so the Pi is reachable at pi.local
#   2. Creates a virtual environment and installs the navigation bridge
#      dependencies
#   3. Installs the systemd services for osrm-routed and the navigation
#      bridge so both start automatically on boot
#
# Run raspberry_pi/scripts/install_osrm.sh and prepare_map.sh separately
# first (they are long-running and only need to be done once / when the
# map region changes).
# -----------------------------------------------------------------------

set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BRIDGE_DIR="$REPO_DIR/raspberry_pi/navigation_bridge"

echo "== Installing Python and mDNS support =="
sudo apt update
sudo apt install -y python3 python3-venv python3-pip avahi-daemon

echo "== Setting hostname to 'pi' (so the ESP32 can reach pi.local) =="
CURRENT_HOSTNAME="$(hostname)"
if [ "$CURRENT_HOSTNAME" != "pi" ]; then
  sudo hostnamectl set-hostname pi
  sudo sed -i "s/127.0.1.1.*$CURRENT_HOSTNAME/127.0.1.1\tpi/" /etc/hosts || true
  echo "Hostname changed to 'pi'. A reboot is required for this to fully take effect."
fi

echo "== Creating virtual environment for the navigation bridge =="
cd "$BRIDGE_DIR"
python3 -m venv venv
./venv/bin/pip install --upgrade pip
./venv/bin/pip install -r requirements.txt

echo "== Installing systemd services =="
sudo cp "$REPO_DIR/raspberry_pi/scripts/systemd/osrm-routed.service" /etc/systemd/system/
sudo cp "$REPO_DIR/raspberry_pi/scripts/systemd/navigation-bridge.service" /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable osrm-routed.service navigation-bridge.service

echo "== Setup complete =="
echo "Start services now with:"
echo "  sudo systemctl start osrm-routed.service"
echo "  sudo systemctl start navigation-bridge.service"
echo "Or reboot the Pi to let them start automatically."
