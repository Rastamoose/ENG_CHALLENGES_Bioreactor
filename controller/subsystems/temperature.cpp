// Teammate hysteresis control: 3V3 -> 10k resistor -> A3 -> NTC -> GND.
// D4 drives the heater MOSFET; 12 V heater, common ground with MCU.
#include <Arduino.h>
#include <esp_arduino_version.h>
#include "temperature.h"

namespace Temperature {
namespace {
constexpr uint8_t THERMISTOR_PIN = A3, HEATER_PIN = D4;
// Channels 0/1 share a timer on ESP32; motor uses 0 at a different frequency.
constexpr uint8_t PWM_CHANNEL = 2;
constexpr float HYSTERESIS = 0.5f;
float target = 35;
constexpr float FIXED_R = 10000, NOMINAL_R = 10000, NOMINAL_K = 298.15f, BETA = 4225;
constexpr uint16_t MAX_DUTY = 639; // Original 30 W limit on a 48 W heater at 12 V.
bool initialized = false, pwmReady = false, enabled = false, heating = false;
uint32_t lastSampleMs = 0;
float temperature = NAN;

void setHeater(bool on) {
  heating = on && enabled && pwmReady;
  const uint16_t duty = heating ? MAX_DUTY : 0;
  if (pwmReady) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(HEATER_PIN, duty);
#else
    ledcWrite(PWM_CHANNEL, duty);
#endif
  } else digitalWrite(HEATER_PIN, LOW);
}
}  // namespace

bool begin() {
  pinMode(THERMISTOR_PIN, INPUT);
  pinMode(HEATER_PIN, OUTPUT);
  digitalWrite(HEATER_PIN, LOW);
  analogReadResolution(12);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  pwmReady = ledcAttachChannel(HEATER_PIN, 20000, 10, PWM_CHANNEL);
#else
  pwmReady = ledcSetup(PWM_CHANNEL, 20000, 10) > 0;
  if (pwmReady) ledcAttachPin(HEATER_PIN, PWM_CHANNEL);
#endif
  initialized = true;
  enabled = false;
  temperature = NAN;
  setHeater(false);
  lastSampleMs = millis();
  return pwmReady;
}

bool setTarget(float celsius) {
  if (!initialized || !pwmReady || !isfinite(celsius) || celsius < 25 || celsius > 35) return false;
  target = celsius;
  enabled = true;
  return true;
}

bool isHeating() { return heating; }

void stop() {
  enabled = false;
  if (initialized) setHeater(false);
}

float getTemperature() { return temperature; }

void update() {
  if (!initialized || !pwmReady) return;
  const uint32_t now = millis();
  if (now - lastSampleMs < 100) return;
  lastSampleMs = now;
  const int raw = analogRead(THERMISTOR_PIN);
  // Rail readings indicate an open/short or invalid divider; never retain heat.
  if (raw <= 0 || raw >= 4095) {
    temperature = NAN;
    setHeater(false);
    return;
  }
  const float resistance = FIXED_R * raw / (4095.0f - raw);
  temperature = 1.0f / (1.0f / NOMINAL_K + logf(resistance / NOMINAL_R) / BETA) - 273.15f;
  if (!isfinite(temperature)) {
    temperature = NAN;
    setHeater(false);
    return;
  }
  if (temperature < target - HYSTERESIS) setHeater(true);
  else if (temperature > target + HYSTERESIS) setHeater(false);
}
}  // namespace Temperature
