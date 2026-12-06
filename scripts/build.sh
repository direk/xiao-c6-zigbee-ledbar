#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 scripts/sync_version.py
cli="${ARDUINO_CLI:-arduino-cli}"
if [ -x .tools/bin/arduino-cli ]; then cli=.tools/bin/arduino-cli; fi
"$cli" compile \
  --config-file arduino-cli.yaml \
  --fqbn 'esp32:esp32:XIAO_ESP32C6:ZigbeeMode=zczr,PartitionScheme=zigbee_zczr,CDCOnBoot=cdc' \
  --build-path "$PWD/build" firmware/xiao_ledbar "$@"
python3 scripts/package_ota.py
