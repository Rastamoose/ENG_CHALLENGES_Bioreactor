cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.."

mqtt_args=(
    -h "$(awk '/^listener / {print $3}' mosquitto.conf)"
    -p "$(awk '/^listener / {print $2}' mosquitto.conf)"
    -u "$(awk -F '"' '/^const char\* MQTT_USER / {print $2}' Bioreactor.ino)"
    -P "$(awk -F '"' '/^const char\* MQTT_PASSWORD / {print $2}' Bioreactor.ino)"
)
