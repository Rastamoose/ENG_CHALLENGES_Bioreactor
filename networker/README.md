# Networker — Arduino Nano ESP32

`networker.ino` is the entry point. It only initializes modules and calls their updates. All firmware sources stay directly in this folder, and Arduino compiles the `.cpp` files normally.

| Files | Responsibility |
| --- | --- |
| `networker.ino` | Setup and loop calls |
| `gateway.h/.cpp` | Wi-Fi/MQTT, controller UART, message routing and reconnects |
| `protocol.h/.cpp` | Command validation and JSON telemetry formatting; no IO |
| `config.h` | Topics, UART pins and connection timing |
| `creds.h` / `creds.example.h` | Team connection settings and template |

The gateway uses direct calls internally; there are no transport wrappers or custom callback interfaces. Protocol parsing stays separate so it can be checked without hardware. Controller CSV UART framing and MQTT JSON payloads are unchanged, with each value under its own key.

From the repository root:

```sh
make network
make upload PORT=/dev/ttyACM0
python3 networker/test_networker.py
```

The tests compile the modules separately and exercise the full bridge with fake IO. See [MQTT_REFERENCE.txt](MQTT_REFERENCE.txt) for wiring, commands, payloads and hardware verification limits. Wi-Fi/MQTT credentials live in `creds.h`; the local MQTT scripts read credentials from that same file.

Native Windows scripts live in `scripts/windows/`, including `set-broker-ip.ps1`. They read the same `creds.h` and `mosquitto.conf` as the shell scripts. Retained online status is retried once per second while UART processing continues. The upstream team connection values and broker password file have been preserved; see [CONNECTING.md](CONNECTING.md).
