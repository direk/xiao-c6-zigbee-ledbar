#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
cli="${ARDUINO_CLI:-arduino-cli}"
if [ -x .tools/bin/arduino-cli ]; then cli=.tools/bin/arduino-cli; fi
if ! command -v "$cli" >/dev/null 2>&1; then
  echo "Install Arduino CLI: https://arduino.github.io/arduino-cli/latest/installation/" >&2
  exit 1
fi
"$cli" core update-index --config-file arduino-cli.yaml
"$cli" core install esp32:esp32@3.3.7 --config-file arduino-cli.yaml
