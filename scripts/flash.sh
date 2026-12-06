#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
cli="${ARDUINO_CLI:-arduino-cli}"
if [ -x .tools/bin/arduino-cli ]; then cli=.tools/bin/arduino-cli; fi
exec "$cli" upload \
  --config-file arduino-cli.yaml \
  --fqbn 'esp32:esp32:XIAO_ESP32C6:ZigbeeMode=zczr,PartitionScheme=zigbee_zczr,CDCOnBoot=cdc' \
  --input-dir "$PWD/build" --port "${1:-/dev/cu.usbmodem101}" firmware/xiao_ledbar
