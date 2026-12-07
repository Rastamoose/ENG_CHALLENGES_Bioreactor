# Networker — Arduino Nano ESP32

`networker.ino` is the entry point. It only initializes modules and calls their updates. All firmware sources stay directly in this folder, and Arduino compiles the `.cpp` files normally.

| Files | Responsibility |
| --- | --- |
| `config.h` | Credentials, MQTT topics, UART pins and connection timing |
| `wifi_connection.h/.cpp` | Wi-Fi startup and connectivity |
| `mqtt_connection.h/.cpp` | MQTT connection, subscriptions, retries and publishing |
| `controller_link.h/.cpp` | UART framing, bounded reads and command transmission |
| `protocol.h/.cpp` | Pure command validation and telemetry conversion; no hardware/network IO |
| `bridge.h/.cpp` | Routes MQTT commands to UART and controller readings/replies to MQTT |
| `networker.ino` | Registers the bridge callbacks and runs the two transports |

Transport modules do not call each other. The bridge connects them through callbacks; changing MQTT internals does not require editing the UART module or the sketch. Keep new work in the file that owns it. This keeps teammate edits apart and gives future merges smaller boundaries. Existing controller methods and wire formats are unchanged.

From the repository root:

```sh
make network
make upload PORT=/dev/ttyACM0
python3 networker/test_networker.py
```

The tests compile the modules separately and exercise the full bridge with fake IO. See [MQTT_REFERENCE.txt](MQTT_REFERENCE.txt) for wiring, commands, payloads and hardware verification limits. Wi-Fi/MQTT credentials live in `config.h`; the local MQTT scripts read credentials from that same file.
