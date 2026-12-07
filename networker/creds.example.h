#ifndef CREDS_H
#define CREDS_H

namespace Config {

// Template for local secrets. Copy this file to creds.h and fill in your
// own values. Keep local changes private when sharing the project.

// Wi-Fi the ESP32 joins (must be the same network as the laptop/broker).
constexpr char WIFI_SSID[] = "YOUR_WIFI_SSID";
constexpr char WIFI_PASSWORD[] = "YOUR_WIFI_PASSWORD";

// Laptop Mosquitto broker: its current Wi-Fi IPv4 address and credentials.
constexpr char MQTT_HOST[] = "192.168.0.10";   // laptop's Wi-Fi IPv4 address
constexpr char MQTT_USER[] = "bioreactor";
constexpr char MQTT_PASSWORD[] = "YOUR_MQTT_PASSWORD";

}  // namespace Config

#endif
