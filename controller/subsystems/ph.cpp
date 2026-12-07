// Teammate pH bang-bang control, with incremental sampling and timed pump pulses.
#include <Arduino.h>
#include "ph.h"

namespace PH {
namespace {
constexpr uint8_t SENSOR_PIN = A0, BASE_PIN = D7, ACID_PIN = D8;
constexpr int NO_PUMP = -1;
constexpr float SLOPE = 3.79f, OFFSET = -0.14f, DIVIDER_GAIN = 1.5f;
constexpr float SAFE_MIN = 6, SAFE_MAX = 8, HYSTERESIS = 0.1f;
constexpr uint32_t DOSE_MS = 1000, MIX_MS = 180000, UNSAFE_MS = 5000;
constexpr uint8_t MAX_DOSES = 20, SAMPLES = 40;
bool initialized = false, running = false, fault = false, hasDosed = false, outside = false;
int activePump = NO_PUMP;
uint8_t baseDoses = 0, acidDoses = 0, samples = 0;
uint32_t sampleTime = 0, doseStarted = 0, doseEnded = 0, outsideSince = 0;
uint32_t total = 0;
int lowest = 4095, highest = 0;
float target = 7, currentPH = NAN;
const char *status = "Not initialized.";

void pumpsOff() {
  digitalWrite(BASE_PIN, LOW);
  digitalWrite(ACID_PIN, LOW);
  activePump = NO_PUMP;
}

void trip(const char *reason) {
  pumpsOff();
  running = false;
  fault = true;
  status = reason;
}

void sample(uint32_t now) {
  if (now - sampleTime < 20) return;
  sampleTime = now;
  const int raw = analogRead(SENSOR_PIN);
  if (raw <= 0 || raw >= 4095) {
    currentPH = NAN;
    trip("STOP: pH sensor fault.");
    return;
  }
  total += raw;
  if (raw < lowest) lowest = raw;
  if (raw > highest) highest = raw;
  if (++samples < SAMPLES) return;
  const float average = (total - lowest - highest) / 38.0f;
  const float reading = SLOPE * average * (3.3f / 4095) * DIVIDER_GAIN + OFFSET;
  samples = 0; total = 0; lowest = 4095; highest = 0;
  if (!isfinite(reading) || reading < 0 || reading > 14) {
    currentPH = NAN;
    trip("STOP: invalid pH reading.");
    return;
  }
  currentPH = isnan(currentPH) ? reading : 0.8f * currentPH + 0.2f * reading;
}
}  // namespace

void begin() {
  pinMode(BASE_PIN, OUTPUT);
  pinMode(ACID_PIN, OUTPUT);
  pinMode(SENSOR_PIN, INPUT);
  analogReadResolution(12);
  pumpsOff();
  initialized = true;
  running = fault = hasDosed = outside = false;
  baseDoses = acidDoses = samples = 0;
  total = 0; lowest = 4095; highest = 0;
  currentPH = NAN;
  sampleTime = millis();
  status = "Stopped.";
}

bool setTarget(float ph) {
  if (!initialized || fault || !isfinite(ph) || ph < SAFE_MIN || ph > SAFE_MAX) return false;
  target = ph;
  running = true;
  status = nullptr;
  return true;
}

void stop() {
  if (!initialized) return;
  if (activePump != NO_PUMP) {
    doseEnded = millis();
    hasDosed = true; // Even an interrupted dose needs mixing time.
  }
  pumpsOff();
  running = false;
  outside = false;
  if (!fault) status = "Stopped.";
}

float getPH() { return currentPH; }
bool isBasePumpOn() { return activePump == BASE_PIN; }
bool isAcidPumpOn() { return activePump == ACID_PIN; }
const char *getStatus() { return status; }

void update() {
  if (!initialized || fault) return;
  const uint32_t now = millis();
  if (activePump != NO_PUMP && now - doseStarted >= DOSE_MS) {
    pumpsOff();
    doseEnded = now;
    hasDosed = true;
  }
  sample(now);
  if (!running || fault || !isfinite(currentPH)) return;
  if (currentPH < SAFE_MIN || currentPH > SAFE_MAX) {
    if (!outside) { outside = true; outsideSince = now; }
    if (now - outsideSince >= UNSAFE_MS) { trip("STOP: pH outside safe band."); return; }
  } else outside = false;
  if (activePump != NO_PUMP || (hasDosed && now - doseEnded < MIX_MS)) return;
  int pump = NO_PUMP;
  if (currentPH < target - HYSTERESIS) pump = BASE_PIN;
  else if (currentPH > target + HYSTERESIS) pump = ACID_PIN;
  if (pump == NO_PUMP) return;
  uint8_t &count = pump == BASE_PIN ? baseDoses : acidDoses;
  if (count >= MAX_DOSES) { trip("STOP: pH dose limit reached."); return; }
  ++count;
  activePump = pump;
  doseStarted = now;
  digitalWrite(pump, HIGH);
}
}  // namespace PH
