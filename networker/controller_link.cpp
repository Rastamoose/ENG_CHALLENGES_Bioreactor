#include <Arduino.h>
#include <string.h>
#include "config.h"
#include "protocol.h"
#include "controller_link.h"

namespace ControllerLink {
namespace {
char serialBuffer[Protocol::LINE_SIZE];
uint8_t serialLength = 0;
bool discardLine = false;
LineHandler receiveLine = nullptr;
}  // namespace

void begin(LineHandler handler) {
  Serial2.begin(Config::BAUD, SERIAL_8N1, Config::UART_RX, Config::UART_TX);
  receiveLine = handler;
  serialLength = 0;
  discardLine = false;
}

bool sendCommand(const char *command) {
  const size_t size = strlen(command);
  if (Serial2.availableForWrite() < (int)size + 1) return false;
  Serial2.write((const uint8_t *)command, size);
  Serial2.write('\n');
  return true;
}

void update() {
  if (!receiveLine) return;
  for (uint16_t n = 0; n < 256 && Serial2.available(); ++n) {
    const char c = (char)Serial2.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (!discardLine && serialLength) {
        serialBuffer[serialLength] = '\0';
        receiveLine(serialBuffer);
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

}  // namespace ControllerLink
