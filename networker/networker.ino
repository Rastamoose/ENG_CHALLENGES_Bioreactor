#include <Arduino.h>
#include "config.h"
#include "bridge.h"
#include "controller_link.h"
#include "mqtt_connection.h"
#include "wifi_connection.h"

void setup() {
  Serial.begin(Config::BAUD);
  Bridge::begin();
  ControllerLink::begin(Bridge::onControllerLine);
  NetworkMQTT::begin(Bridge::onMqttMessage);
  NetworkWiFi::begin();
}

void loop() {
  ControllerLink::update();
  NetworkMQTT::update();
}
