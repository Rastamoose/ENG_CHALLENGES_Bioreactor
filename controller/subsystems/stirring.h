#pragma once
#include <stdint.h>

namespace Stirring {
bool begin();               // Configure hardware, motor off; false if PWM failed.
void update();              // Call frequently; regulates every 10 ms, no serial IO.
bool setTarget(uint16_t rpm); // 250..1000 RPM, or 0 to stop; invalid targets stop.
void stop();
float getRpm();
uint16_t getPwm();
const char *getStatus();    // Last stop reason; nullptr while running.
}
