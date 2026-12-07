#pragma once

namespace ControllerLink {
using LineHandler = void (*)(const char *line);
void begin(LineHandler handler);
void update();
bool sendCommand(const char *command); // Expects a validated, newline-free command.
}
