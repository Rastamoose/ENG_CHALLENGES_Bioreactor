#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "protocol.h"

namespace Protocol {
namespace {
bool validCommand(const char *command) {
  if (strcmp(command, "stop") == 0) return true;
  char name[8], extra;
  float value;
  if (sscanf(command, "%7s %f %c", name, &value, &extra) != 2 || !isfinite(value)) return false;
  if (strcmp(name, "rpm") == 0) return value == 0 || (value >= 250 && value <= 1000 && value == floorf(value));
  if (strcmp(name, "temp") == 0) return value >= 25 && value <= 35;
  if (strcmp(name, "ph") == 0) return value >= 6 && value <= 8;
  return false;
}

}  // namespace

bool formatCommand(const char *topic, const uint8_t *payload, size_t length, char command[COMMAND_SIZE]) {
  char message[COMMAND_SIZE];
  if (!length || length >= sizeof(message)) {
    return false;
  }
  for (unsigned int i = 0; i < length; ++i) {
    if (payload[i] < ' ' || payload[i] > '~') {
      return false;
    }
    message[i] = (char)payload[i];
  }
  message[length] = '\0';
  const char *name = nullptr;
  if (strcmp(topic, "bioreactor/commands/setpoint/temp") == 0) name = "temp";
  else if (strcmp(topic, "bioreactor/commands/setpoint/ph") == 0) name = "ph";
  else if (strcmp(topic, "bioreactor/commands/setpoint/rpm") == 0) name = "rpm";
  int size;
  if (name && !(strncmp(message, name, strlen(name)) == 0 && message[strlen(name)] == ' ')) {
    size = snprintf(command, COMMAND_SIZE, "%s %s", name, message);
  } else size = snprintf(command, COMMAND_SIZE, "%s", message);
  if (size < 0 || size >= (int)COMMAND_SIZE || !validCommand(command)) {
    return false;
  }
  return true;
}

bool formatTelemetry(const char *line, uint32_t elapsedMs, char sensors[SENSOR_SIZE], char actuators[ACTUATOR_SIZE]) {
  float fields[7];
  const char *next = line;
  for (uint8_t i = 0; i < 7; ++i) {
    char *end;
    fields[i] = strtof(next, &end);
    if (end == next || (i < 6 ? *end != ',' : *end != '\0')) return false;
    next = end + (i < 6);
    if (i < 2) {
      // Controller reports nan for unavailable/faulty sensors; preserve that signal.
      if (!isfinite(fields[i]) && !isnan(fields[i])) return false;
    } else if (!isfinite(fields[i]) || fields[i] != floorf(fields[i]) || fields[i] < 0) return false;
  }
  if (fields[2] > 65535 || fields[3] > 1 || fields[4] > 1023 || fields[5] > 1 || fields[6] > 1 ||
      (fields[5] && fields[6])) return false;
  const unsigned long elapsed = elapsedMs;
  char temperature[48], ph[48];
  if (isnan(fields[0])) strcpy(temperature, "null");
  else snprintf(temperature, sizeof(temperature), "%.2f", fields[0]);
  if (isnan(fields[1])) strcpy(ph, "null");
  else snprintf(ph, sizeof(ph), "%.2f", fields[1]);
  const int sensorSize = snprintf(sensors, SENSOR_SIZE,
      "{\"temp\":%s,\"ph\":%s,\"rpm\":%u,\"elapsed_ms\":%lu}", temperature, ph, (unsigned)fields[2], elapsed);
  if (sensorSize < 0 || sensorSize >= (int)SENSOR_SIZE) return false;
  snprintf(actuators, ACTUATOR_SIZE,
      "{\"heater_on\":%u,\"motor_pwm\":%u,\"base_on\":%u,\"acid_on\":%u,\"elapsed_ms\":%lu}", (unsigned)fields[3], (unsigned)fields[4],
      (unsigned)fields[5], (unsigned)fields[6], elapsed);
  return true;
}
}  // namespace Protocol
