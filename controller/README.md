# Local controller — Arduino Nano ESP32

`controller.ino` is the central program: setup calls each module's `begin()`, and the loop reads commands, updates stirring/temperature/pH, then reports readings. Each subsystem owns its pins, timing and feedback loop. UART code lives in `interface.cpp`. All subsystem files stay directly in `subsystems/`.

## Build

From the repository root:

```sh
make controller
make upload-controller PORT=/dev/ttyACM0
python3 controller/subsystems/test_subsystems.py
```

The board is the existing Arduino Nano ESP32 (`esp32:esp32:nano_nora`), not an Uno. The sketch explicitly includes the three subsystem `.cpp` files because Arduino does not automatically compile an arbitrary `subsystems/` subfolder. There are no standalone subsystem sketches to run separately.

## Wiring

| Signal | Pin | Notes |
| --- | --- | --- |
| Hall feedback | D2 | 3.3 V input, 70 rising edges/output revolution |
| Motor driver | D10 | 7800 Hz, 10-bit PWM, channel 0 |
| Thermistor divider | A3 | 3V3 → fixed 10k resistor → A3 → NTC → GND |
| Heater MOSFET | D4 | 20 kHz, channel 2, maximum duty 639/1023 |
| pH divider | A0 | Original 10k top / 20k bottom voltage divider |
| Base pump | D7 | Active high |
| Acid pump | D8 | Active high |
| UART receive | D0 | Connect to gateway TX |
| UART transmit | D1 | Connect to gateway RX |

Use 3.3 V UART and a common ground. Both boards use D0 RX and D1 TX: cross TX to RX between them. UART runs at 115200 baud, 8N1. USB serial is not the command interface.

## Setpoints and readings

Outputs start off. Send one newline-terminated command over UART:

```text
rpm 500
ph 7.0
temp 30
stop
```

Valid setpoints enable that subsystem. `rpm 0` stops only stirring; `stop` immediately stops all actuators. Accepted/rejected commands reply `# ok` / `# rejected`. Invalid UART commands leave existing setpoints unchanged; oversized lines are discarded through the next newline.

The gateway accepts numeric MQTT payloads on `bioreactor/commands/setpoint/temp`, `/ph` and `/rpm`, adding the command name before sending to the controller. Full commands such as `temp 30` remain supported. Publish `stop` on `bioreactor/commands/control/stop` to switch all actuators off. Results appear on `bioreactor/controller/result`; mock topics remain log-only.

| Setpoint | Accepted range | Reason |
| --- | --- | --- |
| RPM | 250–1000, or 0 to stop | Existing motor controller limits |
| pH | 6–8 | Existing pH safety band |
| Temperature | 25–35 °C | Diagram's requested range |

The diagram's 1500 RPM ceiling and pH 3–7 operating range are not enabled: they conflict with the supplied motor limits and pH safety band. Recalibration and agreed safety limits are needed to expand them.

Once per second, the controller sends a CSV line:

```text
temp_c,ph,rpm,heater_on,motor_pwm,base_on,acid_on
```

For example, `30.10,7.02,500,0,310,0,0`. Boolean states use 0/1; motor PWM is 0–1023. Unavailable/invalid sensor readings are `nan`. These are commanded actuator states, not proof of current flow. The gateway publishes sensor readings on `bioreactor/sensors/data`, actuator states on `bioreactor/actuators/state`, and replies on `bioreactor/controller/result`. See `networker/MQTT_REFERENCE.txt` for field order.

## Subsystem methods

- `Stirring`: `begin()`, `setTarget(rpm)`, `update()`, `stop()`, `getRpm()`, `getPwm()`, `getStatus()`.
- `Temperature`: `begin()`, `setTarget(celsius)`, `update()`, `stop()`, `getTemperature()`, `isHeating()`.
- `PH`: `begin()`, `setTarget(ph)`, `update()`, `stop()`, `getPH()`, `isBasePumpOn()`, `isAcidPumpOn()`, `getStatus()`.

Each setpoint method returns success/failure. Stirring/temperature initialization returns false if PWM setup fails; that actuator stays off. `getStatus()` returns the stop/fault reason, or `nullptr` while controlling. Direct invalid motor targets fail-stop the motor; UART validates them first. A normal stop can be resumed with a valid setpoint. A latched pH fault requires `PH::begin()` or reboot to reset; ordinary setpoint changes and stops preserve dose counts.

## Review and fixes

The modules come from teammates' `Stirring_PI_Control.ino`, `Motorsubsystem_copy_20261207143650.ino` and `ph_bangbang_control.ino`. Their tuning constants are retained, with these integration fixes:

- Temperature uses rollover-safe 100 ms scheduling, explicit 12-bit ADC resolution, D4 rather than a numbering-mode-dependent literal, and heater-off handling for ADC rail/nonfinite readings. The beta conversion uses 273.15 K. Hysteresis remains ±0.5 °C and the original duty cap remains nominally 30 W for a 48 W heater at 12 V.
- Heater PWM uses channel 2 because channels 0/1 share a timer and the motor uses a different frequency. Both modules support the [ESP32 core 2.x and 3.x APIs](https://docs.espressif.com/projects/arduino-esp32/en/latest/migration_guides/2.x_to_3.0.html).
- pH sampling takes 40 readings at 20 ms intervals, discards the highest/lowest, then applies the original calibration and smoothing. It never calls `delay()`. Pump pulses end after 1000 ms; each dose is followed by 180 seconds of mixing, including interrupted doses. Safety now measures five elapsed seconds outside pH 6–8, rather than counting loop iterations. Sensor faults and the original 20-dose budget per pump latch both pumps off. Setpoint changes cannot reset dose budgets. Hysteresis remains ±0.1 pH.
- Stirring keeps the original PI gains, startup ramp, dry-impeller feedforward, Hall checks, overspeed and progress stops. Its initialization clears stale Hall state and its callable target setter validates inputs.

## Verification limits

The host checks simulate Arduino IO for both PWM API versions. They exercise timing/rollover, hysteresis, sensor faults, Hall faults, dose timing/budgets, UART parsing and stop behavior. A successful board compile checks the real installed core; it does not establish physical calibration.

Verify wiring, thermistor/pH calibration, pump polarity/flow and motor tuning under the actual load before running actuators. Exact ADC rail checks do not detect every possible sensor fault. Keep calling the loop frequently: this code has no independent actuator shutdown if execution hangs. No firmware upload or hardware actuation is part of these checks.
