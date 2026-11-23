# Electronics fart

An ESP32-C3 that drives 12 V PWM fans cooling a 3D printer's electronics (main board, motor
drivers, PSU). It works with any Klipper printer that has Moonraker. Example: a Snapmaker U1
with a chamber heater at 66 C, where the electronics need extra air.

The device reads the printer through Moonraker and sets the fan speed:

- **heater** mode: fans run at a fixed speed while any heater has a target.
- **auto** mode: fans follow the temperatures of the printer sensors you pick, each on its own
  curve.
- **manual** and **off** modes for tests.

It never sends anything to the printer except read-only queries
(`GET /printer/objects/query`, and `GET /server/database/item` for the printer name set in Fluidd
or Mainsail). It cannot move, heat or configure the printer.

It publishes its state as a JSON API, for a Klipper plugin or anything else.

## Wiring

Each fan output needs its own PWM pin; the tach pin is optional. One output can drive two fans
through a Y splitter, with only one tach wire connected.

| ESP32-C3 pin | Goes to                                    |
| ------------ | ------------------------------------------ |
| any fan pin  | fan PWM (blue wire on Noctua)              |
| any fan pin  | fan tach, optional (green wire on Noctua)  |
| GND          | 12 V supply ground                         |

- Fan pins: GPIO 0, 1, 3, 4, 5, 6, 7, 10. The others are boot, flash, USB or serial pins. So 1 to
  8 fans, fewer when some have a tach pin. The default is one fan: PWM on GPIO5, tach on GPIO4.
- The fans and pins are set on the page (Fans) or in `fans` of `/api/config`.

- Power: from the printer PSU (24 V on most), one buck converter to 12 V for the fans, one to
  5 V for the ESP32.
- **The grounds of the 12 V and 5 V sides must be joined**, or PWM and tach do not work.
- The tach wire is open collector. Add a **10 k resistor from each tach pin to 3.3 V**. The
  internal pull-up alone is weak and picks up noise from the fan wires.
- **Never connect the tach wire to anything above 3.3 V.**
- PWM is 25 kHz, driven straight from the pin at 3.3 V.
- A fan with no PWM signal runs at full speed, so a dead ESP32 means full cooling, not none.
- A stuck ESP32 would keep the last speed. A watchdog restarts it within 5 seconds, and it
  starts again at full speed.

## First setup and recovery

When the device has no home WiFi set, or cannot reach it for 20 seconds, it opens its own
network:

| Setting  | Default                                                |
| -------- | ------------------------------------------------------ |
| Name     | `electronics-fart-XXXX` (last 4 hex digits of the MAC) |
| Password | `electronicsfart`                                      |
| Address  | http://192.168.4.1/                                    |

Connections, Recovery WiFi, Change sets a new name and password; the device restarts to use them.
An empty name goes back to `electronics-fart-XXXX`. Keep the new password: with the home WiFi
lost and the password forgotten, only a USB flash with a full erase brings the device back.

Joining it opens the page on its own on most phones. On Connections, pick or type the home WiFi and
its password, then press "Connect"; the device restarts and joins the home WiFi. For a WiFi with
no password, tick "Open network, no password". For a WiFi with no DHCP server, tick "Static IP"
and fill in the IP address, gateway, subnet mask and DNS server.

Once the device is on the home WiFi, Connections shows only the WiFi name and the device's IP, with
"Change" to open the form again and "Close" to fold it back. The printer part does the same once
the printer answers, and shows the printer name set in Fluidd (or Mainsail) with its address.

With a static IP, the device counts as connected only once the gateway answers it. A wrong
static IP opens the recovery network after about 20 seconds, the same as a wrong password.

The printer part of Connections shows once the device is on the home WiFi: open the page there,
find or type the Moonraker address and press "Save printer".

While the recovery network is open and nobody is joined, the device tries the home WiFi again
every 2 minutes. Once the home WiFi is back and the recovery network is empty, it closes.

On the home WiFi the page is at `http://electronics-fart.local/` (the name is a setting).

The page has a web app manifest, so a phone or computer can keep it on the home screen. Browsers
offer a full app install only on `https`, so over the device's plain `http` it may be a
shortcut that opens in the browser.

"Find networks" lists the WiFi networks in range. From the recovery network the search can
drop the phone for a moment; the page then shows "Search failed", and a second try works.

## Backup

Firmware, Backup: "Download settings" saves every setting as a `.json` file, both WiFi
passwords too, in plain text: keep the file private. "Upload settings" saves a file back on the
device, passwords included. It is the same JSON as `GET /api/backup`.

## Fan speed rules

| Situation                                     | Speed                       | `reason`            |
| --------------------------------------------- | --------------------------- | ------------------- |
| mode off                                      | 0                           | `mode_off`          |
| mode manual                                   | manual speed                | `manual_speed`      |
| no good printer reading yet, or none for 30 s | 100%                        | `printer_lost`      |
| mode heater, a heater has a target            | heater speed                | `heater_on`         |
| mode heater, no heater on                     | 0                           | `heaters_off`       |
| mode auto, no watched sensor has a reading    | 100%                        | `no_sensor_reading` |
| mode auto, a sensor above its start           | highest curve speed         | `temperature_curve` |
| mode auto, all sensors 3 C below their start  | 0                           | `all_cool`          |

- In auto mode each sensor climbs from the lowest running speed at its start temperature to
  100% at its full temperature. The fastest sensor wins. The fans stop only once every sensor
  is 3 C below its start, so they do not flap on and off.
- After power-on the fans run at 100% until the first good printer reading.
- All fans always get the same speed.

## Picking the sensors

No sensors are set at first: in auto mode the fans run at 100% (`no_sensor_reading`) until you
pick some on the Fans tab. Once the printer answers, "Use suggested sensors" fills the list with
the sensors most likely to show how hot the electronics run, each with a starting curve:

| Sensor                                                | Start C | Full C |
| ----------------------------------------------------- | ------- | ------ |
| host CPU (`sensor_type: temperature_host`)            | 55      | 75     |
| main board MCU (`temperature_mcu` on the `mcu` board) | 55      | 75     |
| stepper drivers (`tmc...` objects)                    | 60      | 90     |

At most 4, in that order. The device reads the printer config to tell them apart. Check the
list and curves, then press "Save fans".

Snapmaker U1: to watch its CPU, install the cpu-temp plugin from the
[Bespok3d plugin store](https://bespok3d.app/)
([source](https://github.com/Bespok3d/u1-klipper-config-enhancers/tree/29a6147d0eae3b4f7e6deceb3c60223ce5dccf27/cpu-temp)).
It adds `temperature_sensor Rockchip`, the U1 host CPU.

## API

No login: anyone on the network can read and change it.

### GET /api/status

```json
{
  "firmware": "x.y.z",
  "uptime_s": 3600,
  "mode": "auto",
  "manual_percent": 50,
  "duty_percent": 35,
  "reason": "temperature_curve",
  "fans": [
    { "id": 1, "rpm": 900, "stalled": false }
  ],
  "printer": {
    "name": "Workshop U1",
    "connected": true,
    "last_read_age_s": 1,
    "error": "",
    "heater_active": true,
    "active_heaters": ["heater_generic panda_breath"],
    "sensors": [
      { "name": "temperature_sensor Rockchip", "celsius": 58.2 },
      { "name": "tmc2240 stepper_x", "celsius": null }
    ],
    "available_sensors": ["temperature_sensor Rockchip", "tmc2240 stepper_x"]
  },
  "wifi": {
    "station": { "connected": true, "ssid": "home", "ip": "192.0.2.10", "rssi": -60 },
    "access_point": { "on": false, "ssid": "electronics-fart-cc88", "default_ssid": "electronics-fart-cc88", "ip": "", "clients": 0 }
  }
}
```

| Field                     | Meaning                                                               |
| ------------------------- | --------------------------------------------------------------------- |
| `duty_percent`            | speed sent to the fans now                                            |
| `reason`                  | why, see the speed rules table                                        |
| `fans[]`                  | one entry per fan started at power-on                                 |
| `fans[].rpm`              | measured speed, `null` for a fan with no tach pin                     |
| `fans[].stalled`          | driven at 20% or more but under 100 rpm for 10 s; never for no tach pin |
| `printer.name`            | name set in Fluidd, else Mainsail, read every minute; `null` when none; the last one read stays while `connected` is false |
| `printer.connected`       | a good reading arrived in the last 30 s                               |
| `printer.last_read_age_s` | seconds since the last good reading, `null` before the first one      |
| `printer.error`           | last problem reading Moonraker, empty when fine                       |
| `printer.sensors`         | the watched sensors; `celsius` is `null` when there is no reading     |
| `printer.available_sensors` | every sensor and driver monitor the printer has                     |
| `wifi.access_point.ssid`  | name of the recovery WiFi now, until the next restart                 |
| `wifi.access_point.default_ssid` | name used when `access_point.ssid` is saved empty              |

TMC driver temperatures are `null` while the motors are off: Klipper only reads them with the
drivers enabled.

### POST /api/control

Changes the running mode and manual speed until the next power-on. Both fields are optional.
Send JSON with `Content-Type: application/json`. Any bad field rejects the whole request.

```json
{ "mode": "manual", "manual_percent": 70 }
```

Answer `200` `{"mode":"manual","manual_percent":70}`, or `400` `{"error":"..."}`.
Modes: `off`, `manual`, `heater`, `auto`.

### GET /api/printers

Searches the network over mDNS for printers: Snapmaker U1 (`_snapmaker._tcp`) and other
Moonraker printers (`_moonraker._tcp`). U1 entries come first, each printer once.

```json
{ "printers": [{ "name": "U1 lab", "model": "Snapmaker U1", "host": "192.0.2.20", "port": 7125 }] }
```

- It takes about 6 seconds. Meanwhile the device answers no other request and the recovery
  network's DNS waits. The fans keep running as usual.
- Answers `503` `{"error":"mdns is not running, printer search unavailable"}` when mDNS did not
  start.
- `port` is the Moonraker port. For a U1 it is 7125, unless the U1 also advertises its Moonraker
  port (its Snapmaker mDNS entry gives its MQTT port).
- `model` is empty for printers that do not tell it.

### GET /api/printers/sensors?host=...&port=...

Reads the temperature sensors of the printer at that Moonraker address, saved or not, and the
ones it suggests (see Picking the sensors). The page uses it to fill the sensor lists. It only
reads the printer: `GET /printer/objects/query` for the sensors and for the config.

```json
{
  "sensors": ["temperature_sensor Rockchip", "tmc2240 stepper_x"],
  "suggested": [
    { "name": "temperature_sensor Rockchip", "start_celsius": 55, "full_celsius": 75 },
    { "name": "tmc2240 stepper_x", "start_celsius": 60, "full_celsius": 90 }
  ]
}
```

- It takes up to about 10 seconds, and up to about 35 when the printer name does not resolve.
  Meanwhile the device answers no other request.
- When the config cannot be read, only the stepper drivers are suggested.
- Answers `400` `{"error":"..."}` for a bad address, and `502` `{"error":"..."}` when the
  printer does not answer or the home WiFi is not connected.

### GET /api/wifi/networks

Lists the WiFi networks in range, strongest first, each name once. Hidden networks are left out.

```json
{ "networks": [{ "ssid": "home", "rssi": -52, "open": false }] }
```

- It takes about 4 seconds. Meanwhile the device answers no other request.
- Answers `503` `{"error":"wifi scan failed, try again in a few seconds"}` when the device is
  busy joining a network.

Any other path under `/api/` answers `404` `{"error":"no such api path"}`.

### GET /api/config

The saved settings. The home WiFi password is not sent here, only whether one is set, and the
recovery WiFi password is left out. `static_ip` is `null` when the address comes from DHCP.
`access_point.ssid` empty means `electronics-fart-XXXX`.

```json
{
  "wifi": {
    "ssid": "home",
    "static_ip": { "ip": "192.0.2.10", "gateway": "192.0.2.1", "subnet": "255.255.255.0", "dns": "192.0.2.1" },
    "password_set": true
  },
  "hostname": "electronics-fart",
  "access_point": { "ssid": "" },
  "moonraker": { "host": "printer.local", "port": 7125 },
  "cooling": {
    "mode": "auto",
    "manual_percent": 50,
    "heater_percent": 60,
    "minimum_running_percent": 20,
    "sensors": [
      { "name": "temperature_sensor host_cpu", "start_celsius": 55, "full_celsius": 75 },
      { "name": "tmc2209 stepper_x", "start_celsius": 60, "full_celsius": 90 }
    ]
  },
  "fans": [{ "pwm_pin": 5, "tach_pin": 4 }]
}
```

### GET /api/backup

The same as `GET /api/config`, with `"password"` (in plain text) instead of `"password_set"`,
and `access_point.password` (in plain text) too.
Anyone on the WiFi can read it, like the rest of the API.

### POST /api/config

Send JSON with `Content-Type: application/json` (a form body is not read). Send only the
fields to change, same shape as above, with `"password"` instead of
`"password_set"`. Send `access_point.password` only to change it: left out, the saved one stays.
`cooling.sensors` (at most 4) and `fans` (at most 8), when sent, replace the whole list, and each entry needs all its fields (`tach_pin` may be `null`, no tach wire). Any bad field rejects the whole change.

| Field                     | Rule                                           |
| ------------------------- | ---------------------------------------------- |
| `wifi.ssid`               | up to 32 bytes, empty means no home WiFi       |
| `wifi.password`           | empty, 8 to 63 characters, or 64 hex digits    |
| `wifi.static_ip`          | `null` (DHCP) or all of `ip`, `gateway`, `subnet`, `dns` as dotted IPv4; ip and gateway are hosts of one subnet; the subnet does not include 192.168.4.x, the recovery network |
| `hostname`                | lowercase letters, digits, inner hyphens, 32 max |
| `access_point.ssid`       | up to 32 bytes, no ASCII control characters, no space at the start or end, not the same as `wifi.ssid`; empty means `electronics-fart-XXXX` (not compared with `wifi.ssid`) |
| `access_point.password`   | 8 to 63 printable ASCII characters, never empty |
| `moonraker.host`          | letters, digits, hyphens and dots, 64 max      |
| `moonraker.port`          | 1 to 65535                                     |
| percent fields            | whole numbers 0 to 100                         |
| `minimum_running_percent` | whole number 1 to 100                          |
| `sensors[].name`          | Klipper object name, 1 to 64 characters        |
| `sensors[].*_celsius`     | -20 to 150, start below full                   |
| `fans`                    | 1 to 8 fans, each pin used once                |
| `fans[].pwm_pin`, `tach_pin` | GPIO 0, 1, 3, 4, 5, 6, 7 or 10              |

Answer `200` `{"saved":true,"restarting":false}`, `400` `{"error":"..."}`, or `500`
`{"error":"could not save the settings"}`.
A change to the WiFi (name, password, static IP), hostname, recovery WiFi or fans restarts the device (`"restarting":true`).
A change to the saved mode or manual speed also applies right away.

### POST /api/firmware

Firmware update: a multipart form upload of `firmware.bin` (any field name).

```sh
curl -F "firmware=@.pio/build/esp32c3/firmware.bin" http://electronics-fart.local/api/firmware
```

Answer `200` `{"updated":true,"restarting":true}`, or `400` `{"error":"..."}`.

## Development

| Command                         | Does                                              |
| ------------------------------- | ------------------------------------------------- |
| `scripts/check.sh`              | the gate: dash and LAN address checks, tests, build |
| `pio test -e native`            | unit tests of the logic in `lib/` on the computer |
| `pio run -e esp32c3 -t upload`  | build and flash over USB                          |
| `pio device monitor`            | serial log                                        |

VSCode with the PlatformIO extension: Run and Debug lists "Flash and monitor", "Flash", "Serial
monitor", "Unit tests" and "Gate", and PlatformIO adds its "PIO Debug" entries (USB JTAG).

- `src/web/` holds the page: `index.html`, `style.css`, `manifest.webmanifest`, the icons and
  one script per page part (`wifi.js`, `sensors.js`, ...). They share one scope and load in the
  order of the `<script>` tags in `index.html`; `app.js` comes last and starts the page. A new
  file needs a line in `board_build.embed_files` (platformio.ini), a `<script>` tag and a row in
  `kEmbeddedFiles` (src/web_portal.cpp). The build embeds them in the firmware as they are.
- `lib/` holds the pure logic (no Arduino calls), tested on the computer.
- `src/` holds the hardware, WiFi, HTTP and task code that calls into `lib/`.
- The firmware version is set in one place: `FIRMWARE_VERSION` in platformio.ini.
