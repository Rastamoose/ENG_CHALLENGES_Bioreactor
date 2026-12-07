cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.."

mqtt_args=(
    -h "$(awk '/^listener / {print $3}' networker/mosquitto.conf)"
    -p "$(awk '/^listener / {print $2}' networker/mosquitto.conf)"
    -u "$(awk -F '"' '/^constexpr char MQTT_USER\[\]/ {print $2}' networker/config.h)"
    -P "$(awk -F '"' '/^constexpr char MQTT_PASSWORD\[\]/ {print $2}' networker/config.h)"
)
