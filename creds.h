#ifndef CREDS_H
#define CREDS_H

// Local, environment-specific secrets and broker address.
// This file is gitignored. Copy creds.example.h to creds.h and fill in
// your own values. See README.md for details.

// Wi-Fi the ESP32 joins (must be the same network as the laptop/broker).
const char* WIFI_SSID     = "A phone";
const char* WIFI_PASSWORD = "12345678";

// Laptop Mosquitto broker: its current Wi-Fi IPv4 address and credentials.
const char* MQTT_HOST     = "10.224.22.151";
const char* MQTT_USER     = "bioreactor";
const char* MQTT_PASSWORD = "7sjLChjmL4RZBmvVAYee";

#endif
