#pragma once
#include <stdint.h>

namespace NetworkMQTT {
using MessageHandler = void (*)(char *topic, uint8_t *payload, unsigned int length);
void begin(MessageHandler handler);
void update();
bool connected();
bool publish(const char *topic, const char *payload, bool retained = false);
}
