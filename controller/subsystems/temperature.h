#pragma once

namespace Temperature {
bool begin();           // Configure hardware, heater off; false if PWM failed.
bool setTarget(float celsius); // 25..35 C; enables heating after a valid sample.
void update();          // Call frequently; samples every 100 ms.
bool isHeating();
void stop();            // Heater off immediately; call setTarget() to restart.
float getTemperature(); // Celsius, NAN before first reading or on sensor fault.
}
