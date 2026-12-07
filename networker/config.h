#pragma once
#include <Arduino.h>

namespace Config {
constexpr uint32_t BAUD = 115200;
constexpr uint8_t UART_RX = D0, UART_TX = D1;
constexpr uint32_t MQTT_RETRY_MS = 5000;
constexpr uint16_t SOCKET_TIMEOUT_SECONDS = 1;

constexpr char WIFI_SSID[] = "A phone";
constexpr char WIFI_PASSWORD[] = "12345678";

// Local Mosquitto broker
constexpr char MQTT_HOST[] = "10.95.86.109";  // Laptop Wi-Fi IP
constexpr int MQTT_PORT     = 1883;
constexpr char MQTT_USER[] = "bioreactor";
constexpr char MQTT_PASSWORD[] = "bioreactor123";

constexpr char TOPIC_DATA[] = "bioreactor/sensors/data";
constexpr char TOPIC_ACTUATORS[] = "bioreactor/actuators/state";
constexpr char TOPIC_RESULT[] = "bioreactor/controller/result";
constexpr char TOPIC_STATUS[] = "bioreactor/status";
constexpr char TOPIC_COMMANDS[] = "bioreactor/commands/#";
constexpr char TOPIC_MOCK_COMMANDS[] = "bioreactor/mock/broker-to-esp32/commands/#";
constexpr char LIVE_COMMAND_ROOT[] = "bioreactor/commands";

}  // namespace Config
