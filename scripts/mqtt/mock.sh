#!/usr/bin/env bash
set -eu

source "$(dirname -- "$0")/client-settings.sh"
elapsed_ms=0

while true; do
    mosquitto_pub "${mqtt_args[@]}" -q 1 -t 'bioreactor/mock/esp32-to-broker/sensors/data' -m "{\"temp\":25.40,\"ph\":6.80,\"rpm\":1200,\"elapsed_ms\":$elapsed_ms}"
    mosquitto_pub "${mqtt_args[@]}" -q 1 -t 'bioreactor/mock/broker-to-esp32/commands/setpoint/temp' -m '26.0'
    mosquitto_pub "${mqtt_args[@]}" -q 1 -t 'bioreactor/mock/broker-to-esp32/commands/control/ping' -m 'ping'
    sleep 0.5
    elapsed_ms=$((elapsed_ms + 500))
done
