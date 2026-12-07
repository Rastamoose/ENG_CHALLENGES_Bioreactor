#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Protocol {
constexpr size_t COMMAND_SIZE = 40, LINE_SIZE = 96, SENSOR_SIZE = 160, ACTUATOR_SIZE = 96;
// Callers supply buffers of the declared sizes; these functions perform no IO.
bool formatCommand(const char *topic, const uint8_t *payload, size_t length, char command[COMMAND_SIZE]);
bool formatTelemetry(const char *line, uint32_t elapsedMs, char sensors[SENSOR_SIZE], char actuators[ACTUATOR_SIZE]);
}
