#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SENSORS_DIR="$(cd "$SCRIPT_DIR/../sensors" && pwd)"

PORT="${PORT:-}"
MONITOR=false
CLEAN=false

usage() {
  cat <<EOF
Usage: $(basename "$0") [options]

Check that the ESP is connected, build the firmware, and flash it via PlatformIO.

Options:
  --port <device>   Use an explicit serial device (e.g. /dev/cu.usbserial-210)
  --monitor         Open the serial monitor after flashing
  --clean           Clean the build directory before flashing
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
    --monitor)
      MONITOR=true
      shift
      ;;
    --clean)
      CLEAN=true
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

CHECK_ARGS=(--port-only)
if [[ -n "$PORT" ]]; then
  CHECK_ARGS+=(--port "$PORT")
fi

TARGET_PORT="$("$SCRIPT_DIR/check-esp.sh" "${CHECK_ARGS[@]}")"

if [[ "$CLEAN" == true ]]; then
  echo "Cleaning build artifacts..."
  pio run -d "$SENSORS_DIR" --target clean
fi

echo "Flashing firmware to $TARGET_PORT..."
if ! pio run -d "$SENSORS_DIR" --target upload --upload-port "$TARGET_PORT"; then
  echo "" >&2
  echo "Upload failed. If D0 is connected directly to RST for deep sleep, unplug the jumper while flashing." >&2
  exit 1
fi

if [[ "$MONITOR" == true ]]; then
  echo "Opening serial monitor on $TARGET_PORT (Ctrl-C to exit)..."
  exec pio device monitor -d "$SENSORS_DIR" -p "$TARGET_PORT"
fi
