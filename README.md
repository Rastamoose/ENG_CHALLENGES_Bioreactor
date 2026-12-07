# Bioreactor

Two ESP32 boards share the work:

- **Controller (`controller/`)**: ESP32 #1, connected directly to the actuators. Current focus. The central sketch is `controller/controller.ino`; callable stirring, temperature and pH modules are in `controller/subsystems/`. See `controller/README.md` for wiring and UART commands.
- **Networker (`networker/`)**: ESP32 #2, the Wi-Fi/MQTT gateway. Its firmware is `networker/networker.ino`. Broker configuration, local password file, MQTT scripts and receiver reference live alongside it. The broker itself runs on the laptop.

The boards communicate over 115200-baud, 3.3 V UART: connect controller D1 TX to networker D0 RX, networker D1 TX to controller D0 RX, and join grounds. The controller sends temperature, pH, RPM and actuator states. The networker publishes those over MQTT and translates named setpoint topics into controller commands.

## Commands

Run everything below from the project root. Arduino CLI needs the ESP32 board core and PubSubClient library installed.

```sh
make controller                 # Compile ESP32 #1 (local controller)
make upload-controller          # Compile and upload ESP32 #1
make network                    # Compile ESP32 #2 (Nano ESP32)
make upload                     # Compile and upload ESP32 #2, default /dev/ttyACM0
make monitor                    # ESP32 #2 USB serial, 115200 baud
make clean                      # Remove generated firmware build files
```

Use `PORT=/dev/ttyACM1` with either upload target to select another port. `make` still builds the networker by default. `build/networker/` and `build/controller/` are generated during compilation and can be deleted; source files do not depend on them. Old build directories have been removed.

## Laptop MQTT

Connect the laptop and networker to the same network. Set the laptop IP in `networker/mosquitto.conf` and `MQTT_HOST` in `networker/creds.h`; set Wi-Fi credentials there too. Restart the broker and re-upload after changing these settings.

The upstream team connection files have been preserved under `networker/`. For a new setup, copy `networker/creds.example.h` to `networker/creds.h`, fill in your values, and create a password file matching `MQTT_PASSWORD` in `networker/creds.h`:

```sh
mosquitto_passwd -c networker/mosquitto.passwd bioreactor
chmod 600 networker/mosquitto.passwd
```

With Mosquitto and its client tools installed, run these in separate terminals:

```sh
./networker/scripts/broker.sh     # Start broker (skip if already running)
./networker/scripts/watch.sh      # Watch all bioreactor topics
./networker/scripts/mock.sh       # Publish mock readings/commands; Ctrl+C stops
```

Live readings use `bioreactor/sensors/data` with JSON fields `temp`, `ph`, `rpm`, `elapsed_ms`; actuator states use `bioreactor/actuators/state`. Publish numeric payloads on `bioreactor/commands/setpoint/temp`, `/ph`, or `/rpm`, or send `stop` on `bioreactor/commands/control/stop`. Replies use `bioreactor/controller/result`. Mock commands are only logged over USB. See `networker/MQTT_REFERENCE.txt` for payload details. MQTT uses no TLS; use a trusted local network.

## Windows PowerShell

Your teammate's native Windows scripts are in `networker/scripts/windows/`. Install Mosquitto, then run these from the repository root in separate PowerShell windows:

```powershell
.\networker\scripts\windows\broker.ps1
.\networker\scripts\windows\watch.ps1
.\networker\scripts\windows\mock.ps1
```

For a new setup, copy `networker/creds.example.h` to `networker/creds.h`, enter your values, and create `networker/mosquitto.passwd` using `mosquitto_passwd.exe`. The broker password must match `MQTT_PASSWORD`. If PowerShell blocks a script, invoke it with `powershell -ExecutionPolicy Bypass -File <script-path>`.

Only one laptop runs the broker. Everyone else connects as a client to that laptop's current Wi-Fi IP, on a network that permits device-to-device traffic. On the host, update both connection files whenever its IP changes:

```powershell
.\networker\scripts\windows\set-broker-ip.ps1
# Or specify it:
.\networker\scripts\windows\set-broker-ip.ps1 -IP 192.168.0.10
```

Restart the broker and re-upload the networker after changing the compiled broker IP. Allow incoming TCP port 1883 in the host's firewall if necessary. Clients run `watch.ps1` with the host's IP/credentials and do not start another broker. See [the team connection guide](networker/CONNECTING.md) and [MQTT formats](networker/MQTT_REFERENCE.txt).
