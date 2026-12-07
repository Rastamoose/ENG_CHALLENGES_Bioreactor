# ENG_CHALLENGES_Bioreactor

## Quick start on Windows (PowerShell)

Native PowerShell scripts in `scripts\windows\` need no Git Bash. They find
Mosquitto automatically and read the broker host from `mosquitto.conf` and the
credentials from `creds.h`.

One-time setup: install Mosquitto 2.1+, copy `creds.example.h` to `creds.h` and
fill in your values, then create the broker password file (use the same password
as `MQTT_PASSWORD` in `creds.h`):

```powershell
Copy-Item creds.example.h creds.h
& "$env:ProgramFiles\mosquitto\mosquitto_passwd.exe" -c -b mosquitto.passwd bioreactor YOUR_MQTT_PASSWORD
```

Then open three PowerShell windows in the project directory and run one script in each:

```powershell
.\scripts\windows\broker.ps1   # the MQTT broker (leave running)
.\scripts\windows\mock.ps1     # publishes mock data every 500 ms
.\scripts\windows\watch.ps1    # prints all bioreactor traffic
```

Press Ctrl+C in a window to stop that script. If PowerShell blocks the scripts,
start them with `powershell -ExecutionPolicy Bypass -File .\scripts\windows\broker.ps1`.

The sections below describe the equivalent bash scripts for Linux/macOS.

## Shared broker: one host, many clients

The broker runs on **one laptop** (the host). The ESP32 and every teammate
connect to that host laptop's Wi-Fi IP as clients. Everyone must be on the same
Wi-Fi/hotspot, and the network must allow device-to-device traffic (phone
hotspots do; eduroam and most guest/enterprise Wi-Fi do not).

### Host (the person running the broker)

1. Join the Wi-Fi/hotspot, then point the config at this laptop's current IP:

   ```powershell
   .\scripts\windows\set-broker-ip.ps1
   ```

   This writes the detected Wi-Fi IPv4 into `mosquitto.conf` and `creds.h`.
   The hotspot usually hands out a new IP on each reconnect, so re-run this
   whenever the IP changes.

2. Allow inbound connections through Windows Firewall (one time, as Administrator):

   ```powershell
   New-NetFirewallRule -DisplayName "Mosquitto MQTT 1883" -Direction Inbound -Protocol TCP -LocalPort 1883 -Action Allow -Profile Any
   ```

3. Start the broker and leave it running:

   ```powershell
   .\scripts\windows\broker.ps1
   ```

4. Re-upload the firmware so the ESP32 uses the current `MQTT_HOST`, since the
   IP is compiled into the sketch.

### Clients (teammates and tools)

Teammates do **not** run the broker. They connect to the host's IP with the
shared credentials. The host tells them the current IP (it changes per session)
and shares the MQTT password out of band (it is never committed to git).

Watch all traffic from a teammate's machine:

```powershell
mosquitto_sub -h <HOST_IP> -p 1883 -u bioreactor -P <MQTT_PASSWORD> -t 'bioreactor/#' -v
```

Or copy `creds.example.h` to `creds.h`, set `MQTT_HOST` to the host IP and the
shared credentials, and run `.\scripts\windows\watch.ps1`.

## Laptop MQTT broker

Install Mosquitto 2.1 or later. Connect the laptop and the ESP32 to the same Wi-Fi or phone hotspot.

Secrets and the broker address live in `creds.h`, which is gitignored. Copy the template once and fill in your own values:

```sh
cp creds.example.h creds.h
```

Set `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_HOST` (the laptop's Wi-Fi IPv4 address), `MQTT_USER`, and `MQTT_PASSWORD` in `creds.h`. If the laptop's Wi-Fi IPv4 address changes, update `MQTT_HOST` in `creds.h` and the `listener` line in `mosquitto.conf`, then restart the broker and re-upload `Bioreactor.ino` as a standalone Arduino Nano ESP32 sketch.

From the project directory, create the password file once. Enter the same password as `MQTT_PASSWORD` in `creds.h`.

```sh
mosquitto_passwd -c mosquitto.passwd bioreactor
chmod 600 mosquitto.passwd
```

The broker runs on the laptop and the ESP32 connects to it as a client. Run `systemctl --user is-active bioreactor-mqtt.service` to check the existing laptop service. If no instance is running, start it in the foreground from the project directory.

```sh
./scripts/mqtt/broker.sh
```

Use a trusted local network. MQTT on this listener sends credentials and messages without TLS.

| Direction relative to the broker | Topic | Payload |
| --- | --- | --- |
| Incoming from ESP32 | `bioreactor/sensors/data` | JSON object `{"temp":25.40,"ph":6.80,"rpm":1200,"elapsed_ms":1000}`. `temp`/`ph` are decimals, `rpm`/`elapsed_ms` integers. Elapsed time is measured from sketch startup. |
| Incoming from ESP32 | `bioreactor/status` | Retained `online`, with retained `offline` as the ESP32's last will. |
| Outgoing to ESP32 | `bioreactor/commands/setpoint/#`, `bioreactor/commands/control/#` | Publish to a concrete topic under either branch. The ESP32 subscribes to `bioreactor/commands/#` and passes the payload to `Serial2` as a line. |

The sketch combines the four readings on `bioreactor/sensors/data`. Separate sensor and actuator topics from the diagram have no publisher in this sketch.

## Watch and test MQTT from the laptop

From the project directory, open one terminal to watch each topic and its payload.

```sh
./scripts/mqtt/watch.sh
```

In a second terminal, stream a mock sensor reading and two mock commands about every 500 ms. Press Ctrl+C to stop.

```sh
./scripts/mqtt/mock.sh
```

The watcher shows these messages alongside live traffic.

```text
bioreactor/mock/esp32-to-broker/sensors/data {"temp":25.40,"ph":6.80,"rpm":1200,"elapsed_ms":1000}
bioreactor/mock/broker-to-esp32/commands/setpoint/temp 26.0
bioreactor/mock/broker-to-esp32/commands/control/ping ping
```

The laptop generates the mock messages. After uploading the sketch, `make monitor` shows the mock setpoint and ping as `MQTT received` lines from the ESP32. The firmware logs mock commands on USB and only forwards live commands to `Serial2`. Use `./scripts/mqtt/watch.sh` to see the mock sensor readings as well.
