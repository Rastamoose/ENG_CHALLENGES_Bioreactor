# Connecting to the bioreactor MQTT broker

How to connect to the broker to see the bioreactor data and send commands.

> This team connection file contains the broker password. The credentials and
> connection files were included upstream for this merge; share them carefully.

## Before you start

- **You must be on the host's phone hotspot** (the same one the ESP32 uses).
  The broker runs on the host laptop, so it only exists while the host is
  running it and you are on that hotspot. It will **not** work on eduroam or
  other university / guest Wi-Fi, which block device-to-device traffic.
- You only need the **Mosquitto client tools** (`mosquitto_sub` / `mosquitto_pub`),
  not the full broker. On Windows they install with Mosquitto under
  `C:\Program Files\mosquitto\`.

## Connection details

```
Host:     10.224.22.151      <-- the host laptop's current Wi-Fi IP
Port:     1883
Username: bioreactor
Password: 7sjLChjmL4RZBmvVAYee
```

> The host IP changes every time the host reconnects to the hotspot. If you
> cannot connect, ask the host for the current IP. The username is always
> `bioreactor`.

## See all bioreactor traffic

Open a terminal and run:

**Windows (PowerShell):**
```powershell
mosquitto_sub -h 10.224.22.151 -p 1883 -u bioreactor -P 7sjLChjmL4RZBmvVAYee -t "bioreactor/#" -v
```

**Mac / Linux:**
```sh
mosquitto_sub -h 10.224.22.151 -p 1883 -u bioreactor -P '7sjLChjmL4RZBmvVAYee' -t 'bioreactor/#' -v
```

You will see lines like:

```
bioreactor/status online
bioreactor/sensors/data {"temp":25.40,"ph":6.80,"rpm":1200,"elapsed_ms":10500}
```

## Send a command to the ESP32

In another terminal:

```
mosquitto_pub -h 10.224.22.151 -p 1883 -u bioreactor -P 7sjLChjmL4RZBmvVAYee -t "bioreactor/commands/setpoint/temp" -m "26.0"
```

Commands go under `bioreactor/commands/setpoint/#` or
`bioreactor/commands/control/#`. The ESP32 forwards them to the reactor board.

## Topics

| Topic | Direction | Meaning |
| --- | --- | --- |
| `bioreactor/sensors/data` | ESP32 -> you | JSON `{"temp":..,"ph":..,"rpm":..,"elapsed_ms":..}` |
| `bioreactor/status` | ESP32 -> you | `online` / `offline` (retained) |
| `bioreactor/commands/setpoint/#`, `bioreactor/commands/control/#` | you -> ESP32 | commands you publish |

## Using the project scripts instead

Clone the repo, then:

```powershell
Copy-Item networker/creds.example.h networker/creds.h
```

Edit `networker/creds.h`: set `MQTT_HOST` to the host IP, `MQTT_USER[] = "bioreactor"`, and
`MQTT_PASSWORD[]` to the password above. Leave the Wi-Fi lines alone (only the
ESP32 needs those). Then run `.\networker\scripts\windows\watch.ps1`.

## Troubleshooting

- **Connection refused / timeout** — make sure you are on the host's hotspot and
  the IP is current (it changes each session). Ask the host for the latest IP.
- **Not authorised** — wrong username/password. User is `bioreactor`; confirm the
  password with the host.
- **`mosquitto_sub` not found** — install the Mosquitto client tools. On Windows
  they live in `C:\Program Files\mosquitto\`; add that to PATH or use the full path.
