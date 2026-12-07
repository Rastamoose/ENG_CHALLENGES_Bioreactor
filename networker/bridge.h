#pragma once
#include <stdint.h>

namespace Bridge {
void begin();
void onMqttMessage(char *topic, uint8_t *payload, unsigned int length);
void onControllerLine(const char *line);
}
