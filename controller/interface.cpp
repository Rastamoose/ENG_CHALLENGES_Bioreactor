#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include "interface.h"
#include "subsystems/stirring.h"
#include "subsystems/temperature.h"
#include "subsystems/ph.h"

namespace Interface {
namespace {
char command[40];
uint8_t length = 0;
bool discardLine = false;
uint32_t lastReportMs = 0;

void reply(const char *text) {
  const size_t size = strlen(text);
  if (Serial1.availableForWrite() >= (int)size) Serial1.write((const uint8_t *)text, size);
}

bool applyCommand() {
  command[length] = '\0';
  if (strcmp(command, "stop") == 0) {
    Stirring::stop();
    Temperature::stop();
    PH::stop();
    return true;
  }
  char name[8], extra;
  float value;
  if (sscanf(command, "%7s %f %c", name, &value, &extra) != 2 || !isfinite(value)) return false;
  if (strcmp(name, "rpm") == 0) {
    // Check before narrowing or calling the motor's fail-stop API.
    if (value != 0 && (value < 250 || value > 1000 || value != floorf(value))) return false;
    return Stirring::setTarget((uint16_t)value);
  }
  if (strcmp(name, "temp") == 0) return Temperature::setTarget(value);
  if (strcmp(name, "ph") == 0) return PH::setTarget(value);
  return false;
}
}  // namespace

void begin() {
  Serial1.begin(115200, SERIAL_8N1, D0, D1); // RX D0, TX D1, 3.3 V UART.
  length = 0;
  discardLine = false;
  lastReportMs = millis();
}

void readCommands() {
  // Bound UART work so incoming traffic cannot starve actuator updates.
  for (uint8_t n = 0; n < 64 && Serial1.available(); ++n) {
    const char c = (char)Serial1.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (!discardLine && length) reply(applyCommand() ? "# ok\n" : "# rejected\n");
      length = 0;
      discardLine = false;
    } else if (!discardLine) {
      if (c < ' ' || c > '~' || length == sizeof(command) - 1) {
        length = 0;
        discardLine = true;
        reply("# rejected\n");
      } else command[length++] = c;
    }
  }
}

void report() {
  const uint32_t now = millis();
  if (now - lastReportMs < 1000) return;
  lastReportMs = now;
  char line[96];
  // First three fields match the current gateway; remaining fields are actuator states.
  const int size = snprintf(line, sizeof(line), "%.2f,%.2f,%u,%u,%u,%u,%u\n",
      Temperature::getTemperature(), PH::getPH(), (unsigned)Stirring::getRpm(),
      (unsigned)Temperature::isHeating(), (unsigned)Stirring::getPwm(),
      (unsigned)PH::isBasePumpOn(), (unsigned)PH::isAcidPumpOn());
  if (size > 0 && size < (int)sizeof(line) && Serial1.availableForWrite() >= size) {
    Serial1.write((const uint8_t *)line, size);
  }
}
}  // namespace Interface
