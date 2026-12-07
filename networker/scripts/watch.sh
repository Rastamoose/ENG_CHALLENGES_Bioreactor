#!/usr/bin/env bash
set -eu

source "$(dirname -- "$0")/client-settings.sh"
exec mosquitto_sub "${mqtt_args[@]}" -v -t 'bioreactor/#'
