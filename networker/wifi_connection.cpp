#include <WiFi.h>
#include "config.h"
#include "wifi_connection.h"

namespace NetworkWiFi {
void begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);
}

bool connected() { return WiFi.status() == WL_CONNECTED; }
}  // namespace NetworkWiFi
