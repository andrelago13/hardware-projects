#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SENSORS_DIR="$(cd "$SCRIPT_DIR/../sensors" && pwd)"

PORT="${PORT:-}"
PORT_ONLY=false
PROBE=false

usage() {
  cat <<EOF
Usage: $(basename "$0") [options]

Check whether an ESP8266/ESP32 USB-serial device is connected.

Options:
  --port <device>   Use an explicit serial device (e.g. /dev/cu.usbserial-210)
  --port-only       Print only the detected port path to stdout
  --probe           Also query the chip ID via esptool.py
  -h, --help        Show this help message
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --port)
      [[ $# -ge 2 ]] || { echo "Error: --port requires a value" >&2; exit 2; }
      PORT="$2"
      shift 2
      ;;
    --port-only)
      PORT_ONLY=true
      shift
      ;;
    --probe)
      PROBE=true
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "Error: unknown option: $1" >&2
      usage >&2
      exit 2
      ;;
  esac
done

if ! command -v pio >/dev/null 2>&1; then
  echo "Error: PlatformIO ('pio') is not installed or not in PATH." >&2
  exit 1
fi

if ! command -v python3 >/dev/null 2>&1; then
  echo "Error: 'python3' is required to parse serial device output." >&2
  exit 1
fi

detect_devices() {
  local json
  json="$(pio device list --serial --json-output)"

  python3 - "$json" "$PORT" <<'PY'
import json
import os
import re
import sys

devices = json.loads(sys.argv[1])
explicit_port = sys.argv[2].strip()

USB_VID_RE = re.compile(r"VID:PID=(1A86|10C4|0403|303A)", re.IGNORECASE)
PORT_NAME_RE = re.compile(r"(usbserial|wchusbserial|SLAB_USBtoUART|usbmodem|ttyUSB|ttyACM)", re.IGNORECASE)

if explicit_port:
    if not os.path.exists(explicit_port):
        sys.stderr.write(f"Error: specified port '{explicit_port}' does not exist.\n")
        sys.exit(1)
    match = next((d for d in devices if d.get("port") == explicit_port), None)
    desc = match.get("description", "n/a") if match else "n/a"
    hwid = match.get("hwid", "n/a") if match else "n/a"
    print(f"{explicit_port}\t{desc}\t{hwid}")
    sys.exit(0)

matches = []
for dev in devices:
    port = dev.get("port", "")
    desc = dev.get("description", "")
    hwid = dev.get("hwid", "")
    if USB_VID_RE.search(hwid) or PORT_NAME_RE.search(port):
        matches.append((port, desc, hwid))

if not matches:
    sys.stderr.write("No ESP USB-serial device detected.\n")
    sys.stderr.write("Check that:\n")
    sys.stderr.write("  1. The board is plugged in with a data-capable USB cable.\n")
    sys.stderr.write("  2. The USB-serial driver (e.g. CH340) is installed.\n")
    sys.exit(1)

if len(matches) > 1:
    sys.stderr.write("Multiple USB-serial devices detected:\n")
    for port, desc, hwid in matches:
        sys.stderr.write(f"  - {port} ({desc}, {hwid})\n")
    sys.stderr.write("Re-run with PORT=/dev/... (or --port /dev/...) to choose one.\n")
    sys.exit(1)

port, desc, hwid = matches[0]
print(f"{port}\t{desc}\t{hwid}")
PY
}

RESULT="$(detect_devices)"
IFS=$'\t' read -r DETECTED_PORT DETECTED_DESC DETECTED_HWID <<< "$RESULT"

if [[ "$PORT_ONLY" == true ]]; then
  echo "$DETECTED_PORT"
else
  echo "ESP device connected:"
  echo "  Port:        $DETECTED_PORT"
  echo "  Description: $DETECTED_DESC"
  echo "  Hardware ID: $DETECTED_HWID"
fi

if [[ "$PROBE" == true ]]; then
  echo "Probing chip via esptool.py on $DETECTED_PORT..."
  (cd "$SENSORS_DIR" && pio pkg exec -p tool-esptoolpy -- esptool.py --port "$DETECTED_PORT" chip_id)
fi
