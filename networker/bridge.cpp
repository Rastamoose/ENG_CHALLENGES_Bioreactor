#include <Arduino.h>
#include <string.h>
#include "config.h"
#include "protocol.h"
#include "mqtt_connection.h"
#include "controller_link.h"
#include "bridge.h"

namespace Bridge {
namespace {
uint32_t startTime = 0;
}  // namespace

void begin() { startTime = millis(); }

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
    NetworkMQTT::publish(Config::TOPIC_RESULT, "gateway: rejected");
  } else if (!ControllerLink::sendCommand(command)) {
    NetworkMQTT::publish(Config::TOPIC_RESULT, "gateway: UART busy");
  }
}

void onControllerLine(const char *line) {
  if (strcmp(line, "# ok") == 0) {
    NetworkMQTT::publish(Config::TOPIC_RESULT, "controller: ok");
  } else if (strcmp(line, "# rejected") == 0) {
    NetworkMQTT::publish(Config::TOPIC_RESULT, "controller: rejected");
  } else {
    // shortcut: offline samples are dropped, add storage only if history is needed.
    if (!NetworkMQTT::connected()) return;
    char sensors[Protocol::SENSOR_SIZE], actuators[Protocol::ACTUATOR_SIZE];
    if (!Protocol::formatTelemetry(line, millis() - startTime, sensors, actuators)) return;
    if (!NetworkMQTT::publish(Config::TOPIC_DATA, sensors) ||
        !NetworkMQTT::publish(Config::TOPIC_ACTUATORS, actuators)) {
      Serial.println("MQTT telemetry publish failed.");
    }
  }
}
}  // namespace Bridge
