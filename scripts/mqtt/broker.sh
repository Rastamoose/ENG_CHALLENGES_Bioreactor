#!/usr/bin/env bash
set -eu

cd -- "$(dirname -- "$0")/../.."
exec mosquitto -c mosquitto.conf -v
