// Teammate stirring PI control: D2 Hall input, D10 PWM, 70 pulses/revolution.
// Gains and feedforward retain the original dry-impeller calibration.
#include <Arduino.h>
#include <esp_arduino_version.h>
#include "stirring.h"

namespace Stirring {
namespace {

const uint8_t HALL_PIN = D2, MOTOR_PIN = D10;
const uint16_t PULSES_PER_REV = 70;
const uint32_t MIN_PULSE_US = 60000000UL / 1500UL / PULSES_PER_REV;
const uint32_t NO_PULSE_US = 100000, STARTUP_GRACE_MS = 3000;
const uint16_t PI_MIN_RPM = 250, PI_MAX_RPM = 1000, LOW_RANGE_RPM = 310;
const uint16_t STARTUP_MAX_PWM = 310, PI_MAX_PWM = 1023, PWM_RISE_PER_UPDATE = 2;
const float STARTUP_RAMP_RPM_PER_S = 40.0f;
const float TRIP_DECAY_RPM_PER_S = 40.0f, PI_KP = 0.18f, PI_KI = 0.45f;
const float TRIP_FLOOR_RPM = 900.0f, TRIP_MARGIN_RPM = 50.0f;
const float TRACKING_BAND_RPM = 20.0f, PROGRESS_RPM = 8.0f;
const uint32_t PROGRESS_MS = 3000;

portMUX_TYPE hallMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t lastEdgeUs = 0, lastPulseUs = 0, pulsePeriodUs = 0;
volatile bool havePulse = false, hallFault = false;
volatile uint8_t shortIntervals = 0;
bool pwmReady = false, initialized = false;
uint16_t piTargetRpm = 0, appliedPwm = 0;  // Target zero means stopped.
float filteredHz = 0, piReferenceRpm = 0, piIntegral = 0, piTripRpm = TRIP_FLOOR_RPM;
bool runningTargetChanged = false;
enum TrackingPhase { IN_BAND, FINDING_LOW_POINT, RECOVERING };
TrackingPhase trackingPhase = IN_BAND;
float progressRpm = 0;
uint32_t lastProgressMs = 0, runStartedMs = 0, lastUpdateUs = 0;
float measuredRpm = 0;
const char *notice = "Not initialized.";

void setMotorPwm(uint16_t duty) {
  if (!pwmReady) { digitalWrite(MOTOR_PIN, LOW); return; }
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(MOTOR_PIN, duty);
#else
  ledcWrite(0, duty);  // Channel 0 is attached to D10 in begin().
#endif
}

void stopMotor(const char *reason) {
  piTargetRpm = 0;
  appliedPwm = 0;
  setMotorPwm(0);
  piReferenceRpm = piIntegral = 0;
  piTripRpm = TRIP_FLOOR_RPM;
  trackingPhase = IN_BAND;
  notice = reason;
}

void ARDUINO_ISR_ATTR onHallPulse() {
  portENTER_CRITICAL_ISR(&hallMux);
  const uint32_t now = micros();
  const uint32_t interval = now - lastPulseUs;
  if (!havePulse) {
    havePulse = true;
    lastPulseUs = now;
    shortIntervals = 0;
  } else {
    if (now - lastEdgeUs <= MIN_PULSE_US) {
      if (shortIntervals < 3) ++shortIntervals;
      if (shortIntervals == 3) hallFault = true;  // Persistent over-range pulses.
    } else shortIntervals = 0;
    if (interval > NO_PULSE_US) {
      if (pulsePeriodUs != 0) hallFault = true;  // Preserve a gap even if another edge arrives.
      pulsePeriodUs = 0;
      lastPulseUs = now;
    } else if (interval > MIN_PULSE_US) {
      pulsePeriodUs = interval;
      lastPulseUs = now;
    }
  }
  lastEdgeUs = now;
  portEXIT_CRITICAL_ISR(&hallMux);
}

void applyTarget(uint16_t target) {
  if (!pwmReady) { stopMotor("STOP: PWM unavailable.\r\n"); return; }
  if (target == piTargetRpm) return;
  // Two commands before the first motor update still belong to a cold start.
  runningTargetChanged = piTargetRpm != 0 && (appliedPwm != 0 || filteredHz > 0);
  if (piTargetRpm == 0) {
    portENTER_CRITICAL(&hallMux);
    havePulse = hallFault = false;
    pulsePeriodUs = 0;
    portEXIT_CRITICAL(&hallMux);
    filteredHz = 0;
    runStartedMs = millis();
    piReferenceRpm = LOW_RANGE_RPM;
    notice = nullptr;
  }
  if (target < piReferenceRpm) piReferenceRpm = target;
  if (target <= LOW_RANGE_RPM) {
    if (piTargetRpm > LOW_RANGE_RPM) piIntegral = 0;
    trackingPhase = IN_BAND;
  }
  piTargetRpm = target;
}

bool piSpeedStalled(float rpm, uint32_t nowMs) {
  if (piTargetRpm <= LOW_RANGE_RPM || piReferenceRpm - rpm <= TRACKING_BAND_RPM) {
    trackingPhase = IN_BAND;
    return false;
  }
  if (trackingPhase == IN_BAND) {
    trackingPhase = FINDING_LOW_POINT;
    progressRpm = rpm;
    lastProgressMs = nowMs;
  } else if (trackingPhase == FINDING_LOW_POINT && rpm < progressRpm) {
    progressRpm = rpm;  // Track the dip without extending the deadline.
  } else if (rpm >= progressRpm + PROGRESS_RPM) {
    trackingPhase = RECOVERING;
    progressRpm = rpm;
    lastProgressMs = nowMs;
  }
  return nowMs - lastProgressMs >= PROGRESS_MS;
}

uint16_t piOutput(float rpm, bool validHall, float dtSeconds) {
  if (validHall && piReferenceRpm < piTargetRpm) {
    piReferenceRpm += STARTUP_RAMP_RPM_PER_S * dtSeconds;
    if (piReferenceRpm > piTargetRpm) piReferenceRpm = piTargetRpm;
  }
  // Dry-impeller feedforward points (RPM, PWM): (249.8,275), (296.7,300), (311.4,310).
  const float calibratedRpm = piReferenceRpm < 311.4f ? piReferenceRpm : 311.4f;
  float duty = calibratedRpm <= 296.7f
      ? 275.0f + (calibratedRpm - 249.8f) * 25.0f / (296.7f - 249.8f)
      : 300.0f + (calibratedRpm - 296.7f) * 10.0f / (311.4f - 296.7f);
  const uint16_t limit = validHall && piTargetRpm > LOW_RANGE_RPM && rpm >= PI_MIN_RPM ? PI_MAX_PWM : STARTUP_MAX_PWM;
  const uint16_t riseLimit = appliedPwm + PWM_RISE_PER_UPDATE;
  const uint16_t upper = riseLimit < limit ? riseLimit : limit;
  if (validHall) {
    const float error = piReferenceRpm - rpm;
    const float output = duty + PI_KP * error + piIntegral;
    float integralStep = PI_KI * error * dtSeconds;
    // Integrate only within the range the driver can reach on this update.
    if (integralStep > 0 && output + integralStep > upper) {
      integralStep = output < upper ? upper - output : 0;
    } else if (integralStep < 0 && output + integralStep < 0) {
      integralStep = output > 0 ? -output : 0;
    }
    piIntegral += integralStep;
    duty = output + integralStep;
  }
  if (duty <= 0) return 0;
  if (duty >= upper) return upper;
  return (uint16_t)(duty + 0.5f);
}

void updateMotor(float rpm, bool validHall, bool badHall, uint32_t nowMs, float dtSeconds) {
  if (!piTargetRpm) return;
  if (badHall || (!validHall && nowMs - runStartedMs >= STARTUP_GRACE_MS)) {
    stopMotor("STOP: Hall signal lost or out of range.\r\n");
    return;
  }
  // A new command while running takes effect on this update, using fresh speed feedback.
  if (runningTargetChanged && validHall && rpm >= PI_MIN_RPM) piReferenceRpm = piTargetRpm;
  runningTargetChanged = false;
  float trip = piReferenceRpm + TRIP_MARGIN_RPM;
  if (trip < TRIP_FLOOR_RPM) trip = TRIP_FLOOR_RPM;
  const float decayingTrip = piTripRpm - TRIP_DECAY_RPM_PER_S * dtSeconds;
  piTripRpm = trip > decayingTrip ? trip : decayingTrip;
  if (rpm >= piTripRpm) { stopMotor("STOP: PI overspeed.\r\n"); return; }
  if (validHall && piSpeedStalled(rpm, nowMs)) { stopMotor("STOP: speed failed to rise.\r\n"); return; }
  appliedPwm = piOutput(rpm, validHall, dtSeconds);
  setMotorPwm(appliedPwm);
}

}  // namespace

bool setTarget(uint16_t rpm) {
  if (!initialized || !pwmReady) return false;
  if (rpm == 0) { stop(); return true; }
  if (rpm < PI_MIN_RPM || rpm > PI_MAX_RPM) {
    stopMotor("STOP: target must be 250..1000 RPM.");
    return false;
  }
  applyTarget(rpm);
  return true;
}

void stop() {
  if (initialized) stopMotor("Stopped.");
}

uint16_t getPwm() { return appliedPwm; }
float getRpm() { return measuredRpm; }
const char *getStatus() { return notice; }

bool begin() {
  pinMode(MOTOR_PIN, OUTPUT);
  digitalWrite(MOTOR_PIN, LOW);
  pinMode(HALL_PIN, INPUT_PULLUP);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  pwmReady = ledcAttachChannel(MOTOR_PIN, 7800, 10, 0);
#else
  pwmReady = ledcSetup(0, 7800, 10) > 0;
  if (pwmReady) ledcAttachPin(MOTOR_PIN, 0);
#endif
  setMotorPwm(0);
  portENTER_CRITICAL(&hallMux);
  lastEdgeUs = lastPulseUs = pulsePeriodUs = 0;
  havePulse = hallFault = false;
  shortIntervals = 0;
  portEXIT_CRITICAL(&hallMux);
  attachInterrupt(digitalPinToInterrupt(HALL_PIN), onHallPulse, RISING);
  initialized = true;
  stopMotor(pwmReady ? "Stopped." : "STOP: PWM unavailable.");
  measuredRpm = filteredHz = 0;
  lastUpdateUs = micros();
  return pwmReady;
}

void update() {
  if (!initialized || !pwmReady) return;
  const uint32_t nowUs = micros();
  const uint32_t elapsedUs = nowUs - lastUpdateUs;
  if (elapsedUs < 10000) return;
  lastUpdateUs = nowUs;
  portENTER_CRITICAL(&hallMux);
  if (havePulse && micros() - lastPulseUs > NO_PULSE_US) {
    if (pulsePeriodUs != 0) hallFault = true;
    havePulse = false;
    pulsePeriodUs = 0;
  }
  const uint32_t period = pulsePeriodUs;
  const bool badHall = hallFault;
  portEXIT_CRITICAL(&hallMux);
  if (period == 0) filteredHz = 0;
  else filteredHz = 0.75f * filteredHz + 0.25f * (1000000.0f / period);
  measuredRpm = filteredHz * 60.0f / PULSES_PER_REV;
  const uint32_t nowMs = millis();
  updateMotor(measuredRpm, period != 0, badHall, nowMs, elapsedUs * 1.0e-6f);
}

}  // namespace Stirring
