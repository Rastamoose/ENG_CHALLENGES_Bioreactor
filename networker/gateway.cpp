#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <string.h>
#include "config.h"
#include "protocol.h"
#include "gateway.h"

namespace Gateway {
namespace {
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
char serialBuffer[Protocol::LINE_SIZE];
uint8_t serialLength = 0;
bool discardLine = false, statusPending = false;
uint32_t startTime = 0, lastConnectMs = 0, lastStatusMs = 0;

bool sendCommand(const char *command) {
  const size_t size = strlen(command);
  if (Serial2.availableForWrite() < (int)size + 1) return false;
  Serial2.write((const uint8_t *)command, size);
  Serial2.write('\n');
  return true;
}

void onMqttMessage(char *topic, uint8_t *payload, unsigned int length) {
  constexpr size_t rootLength = sizeof(Config::LIVE_COMMAND_ROOT) - 1;
  if (strncmp(topic, Config::LIVE_COMMAND_ROOT, rootLength) != 0 ||
      (topic[rootLength] != '/' && topic[rootLength] != '\0')) {
    Serial.print("Mock command (not forwarded): ");
    Serial.println(topic);
    return;
  }
  char command[Protocol::COMMAND_SIZE];
  if (!Protocol::formatCommand(topic, payload, length, command)) {
    mqtt.publish(Config::TOPIC_RESULT, "gateway: rejected");
  } else if (!sendCommand(command)) {
    mqtt.publish(Config::TOPIC_RESULT, "gateway: UART busy");
  }
}

void onControllerLine(const char *line) {
  if (strcmp(line, "# ok") == 0) {
    mqtt.publish(Config::TOPIC_RESULT, "controller: ok");
  } else if (strcmp(line, "# rejected") == 0) {
    mqtt.publish(Config::TOPIC_RESULT, "controller: rejected");
  } else {
    // shortcut: offline samples are dropped, add storage only if history is needed.
    if (!mqtt.connected()) return;
    char sensors[Protocol::SENSOR_SIZE], actuators[Protocol::ACTUATOR_SIZE];
    if (!Protocol::formatTelemetry(line, millis() - startTime, sensors, actuators)) return;
    if (!mqtt.publish(Config::TOPIC_DATA, sensors) ||
        !mqtt.publish(Config::TOPIC_ACTUATORS, actuators)) {
      Serial.println("MQTT telemetry publish failed.");
    }
  }
}

void readController() {
  for (uint16_t n = 0; n < 256 && Serial2.available(); ++n) {
    const char c = (char)Serial2.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (!discardLine && serialLength) {
        serialBuffer[serialLength] = '\0';
        onControllerLine(serialBuffer);
      }
      serialLength = 0;
      discardLine = false;
    } else if (!discardLine) {
      if (c < ' ' || c > '~' || serialLength == sizeof(serialBuffer) - 1) {
        serialLength = 0;
        discardLine = true;
      } else serialBuffer[serialLength++] = c;
    }
  }
}


void reconnect() {
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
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
  statusPending = true;
  lastStatusMs = millis() - 1000;
}

}  // namespace

void begin() {
  Serial.begin(Config::BAUD);
  Serial2.begin(Config::BAUD, SERIAL_8N1, Config::UART_RX, Config::UART_TX);
  startTime = millis();
  lastConnectMs = startTime - Config::MQTT_RETRY_MS;
  serialLength = 0;
  discardLine = statusPending = false;
  wifiClient.setTimeout(Config::SOCKET_TIMEOUT_SECONDS);
  mqtt.setServer(Config::MQTT_HOST, Config::MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
  mqtt.setKeepAlive(60);
  mqtt.setSocketTimeout(Config::SOCKET_TIMEOUT_SECONDS);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);
}

void update() {
  readController();
  reconnect();
  mqtt.loop();
  if (statusPending && mqtt.connected() && millis() - lastStatusMs >= 1000) {
    lastStatusMs = millis();
    statusPending = !mqtt.publish(Config::TOPIC_STATUS, "online", true);
  }
}
}  // namespace Gateway
