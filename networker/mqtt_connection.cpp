#include <WiFi.h>
#include <PubSubClient.h>
#include "config.h"
#include "wifi_connection.h"
#include "mqtt_connection.h"

namespace NetworkMQTT {
namespace {
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
uint32_t lastConnectMs = 0;

void reconnect() {
  if (!NetworkWiFi::connected() || mqtt.connected()) return;
  const uint32_t now = millis();
  if (now - lastConnectMs < Config::MQTT_RETRY_MS) return;
  lastConnectMs = now;
  if (!mqtt.connect(WiFi.macAddress().c_str(), Config::MQTT_USER, Config::MQTT_PASSWORD, Config::TOPIC_STATUS, 1, true, "offline")) {
    Serial.println("MQTT connection failed; retrying.");
    return;
  }
  if (!mqtt.subscribe(Config::TOPIC_COMMANDS) || !mqtt.subscribe(Config::TOPIC_MOCK_COMMANDS)) {
    mqtt.publish(Config::TOPIC_STATUS, "offline", true);
    mqtt.disconnect();
    return;
  }
  mqtt.publish(Config::TOPIC_STATUS, "online", true);
}

}  // namespace

void begin(MessageHandler handler) {
  lastConnectMs = millis() - Config::MQTT_RETRY_MS;
  wifiClient.setTimeout(Config::SOCKET_TIMEOUT_SECONDS);
  mqtt.setServer(Config::MQTT_HOST, Config::MQTT_PORT);
  mqtt.setCallback(handler);
  mqtt.setKeepAlive(60);
  mqtt.setSocketTimeout(Config::SOCKET_TIMEOUT_SECONDS);
}

void update() {
  reconnect();
  mqtt.loop();
}

bool connected() { return mqtt.connected(); }
bool publish(const char *topic, const char *payload, bool retained) {
  return mqtt.publish(topic, payload, retained);
}
}  // namespace NetworkMQTT
