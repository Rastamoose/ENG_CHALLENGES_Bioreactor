#ifndef CREDS_H
#define CREDS_H

// Template for local secrets. Copy this file to creds.h and fill in your
// own values. creds.h is gitignored and must never be committed.

// Wi-Fi the ESP32 joins (must be the same network as the laptop/broker).
const char* WIFI_SSID     = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

// Laptop Mosquitto broker: its current Wi-Fi IPv4 address and credentials.
const char* MQTT_HOST     = "192.168.0.10";   // laptop's Wi-Fi IPv4 address
const char* MQTT_USER     = "bioreactor";
const char* MQTT_PASSWORD = "YOUR_MQTT_PASSWORD";

#endif
