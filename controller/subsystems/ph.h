#pragma once

namespace PH {
void begin();              // Configure pumps off; reset latched faults and dose counts.
bool setTarget(float ph);  // Starts control; keeps the original 6..8 safety band.
void update();             // Call frequently; never delays the other subsystems.
void stop();               // Both pumps off immediately; dose counts are retained.
float getPH();             // Smoothed pH, NAN until sampled or on sensor fault.
bool isBasePumpOn();
bool isAcidPumpOn();
const char *getStatus();   // Last stop reason, nullptr while controlling.
}
