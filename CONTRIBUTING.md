# Contributing to the Autonomous Ground Delivery Vehicle Project

Thanks for your interest in contributing! This project is the result of a
Bachelor of Technology final-year project, and contributions that improve
reliability, documentation, or extend functionality (e.g. the camera-based
obstacle avoidance noted as future work) are welcome.

## Getting Started

1. Fork the repository and clone your fork.
2. Read `README.md` for the full system architecture and setup instructions.
3. For firmware changes, see `esp32_firmware/README.md`.
4. For Raspberry Pi / routing changes, see `raspberry_pi/README.md`.

## Development Workflow

1. Create a branch: `git checkout -b feature/short-description`
2. Make your changes.
3. Test on real hardware where possible (ESP32 + Raspberry Pi), or at minimum
   run the navigation bridge unit-level with `curl` against a local OSRM
   instance.
4. Commit with a clear message describing what and why.
5. Open a pull request using the provided template.

## Code Style

- **C++ / Arduino (`esp32_firmware/`)**: match the existing style — functions
  grouped by concern (motor control, sensors, SMS, web server), constants in
  `#define` or top-of-file globals.
- **Python (`raspberry_pi/`)**: follow [PEP 8]; keep Flask routes small and
  push logic into helper functions where it aids readability.
- **Shell scripts (`raspberry_pi/scripts/`, `raspberry_pi/osrm_engine/`)**:
  start with `set -euo pipefail` and keep scripts idempotent where possible.

## Reporting Issues

Please use the issue templates under `.github/ISSUE_TEMPLATE/` — they help us
triage hardware-specific vs. software-specific problems quickly.

## Code of Conduct

Be respectful and constructive. This is an academic/open-source project and
we want it to be a welcoming space for learning and collaboration.

[PEP 8]: https://peps.python.org/pep-0008/
