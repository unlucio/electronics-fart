# Electronics fart

An ESP32-C3 that drives 12 V PWM fans cooling a 3D printer's electronics (main board, motor
drivers, PSU). It works with any Klipper printer that has Moonraker. Example: a Snapmaker U1
with a chamber heater at 66 C, where the electronics need extra air.

The device reads the printer through Moonraker and sets the fan speed:

- **off**: fans stopped.
- **manual**: fans fixed at the manual speed.
- **auto**: fans follow the temperatures of the printer sensors you pick, each on its own curve.
- **Hot Chamber** (on or off, on top of the mode): while the chamber heater is on, or the chamber
  is hot, manual runs at the Hot Chamber speed and in auto it replaces the Auto Starts speed as the
  lowest speed. Off stays off.

It never sends anything to the printer except read-only queries
(`GET /printer/objects/query`, and `GET /server/database/item` for the printer name set in Fluidd
or Mainsail). It cannot move, heat or configure the printer.

It publishes its state as a JSON API, for a Klipper plugin or anything else, and over MQTT for
Home Assistant.

![Two Noctua fans cooling the electronics of a Snapmaker U1](assets/u1-install-full-view.jpeg)

The page, served by the device:

![The device's web page](assets/web-ui.png)

## Example build: Snapmaker U1

Two Noctua fans on
[3D printed mounts](https://makerworld.com/en/models/2793795-snapmaker-u1-improved-psu-and-motherboard-cooling),
over the main board and the PSU, both on one fan output.

### Parts

| Part                                                                                   | Qty | Used for                                                           |
| -------------------------------------------------------------------------------------- | --- | ------------------------------------------------------------------ |
| [ESP32-C3 SuperMini (HW-466AB)](https://www.aliexpress.com/item/1005010679041264.html) | 1   | runs the firmware. Set Board LED to "Blue on GPIO8"                |
| [LM2596S-ADJ buck module](https://www.aliexpress.com/item/1005001678517347.html)       | 1   | 24 V from the printer to 12 V for the fans. Set it to 12 V first   |
| [Mini-360 buck module (MP2307)](https://www.aliexpress.com/item/1005006366265832.html) | 1   | 12 V to 5 V for the ESP32 5V pin. Set it to 5 V first. 23 V max in |
| Noctua 12 V 4-pin PWM fan                                                              | 2   | cooling                                                            |
| 4-pin PWM Y splitter                                                                   | 1   | both fans on one output, one tach wire                             |
| Perfboard and female header                                                            | 1   | socket for the ESP32                                               |

<p>
  <img src="assets/bom-esp32-c3-supermini-front.png" width="24%" alt="ESP32-C3 SuperMini, front">
  <img src="assets/bom-esp32-c3-supermini-back.png" width="24%" alt="ESP32-C3 SuperMini, back">
  <img src="assets/bom-lm2596-buck-12v.png" width="24%" alt="LM2596S-ADJ buck module">
  <img src="assets/bom-mini360-buck-5v.png" width="24%" alt="Mini-360 buck module">
</p>

### Putting it together

- Printer 24 V to the LM2596S input.
- LM2596S output (12 V) to the fans and to the Mini-360 input.
- Mini-360 output (5 V) to the ESP32 5V pin.
- Fan PWM to GPIO3, fan tach to GPIO4 (the default).
- The controller sits on the right cover, next to the PSU:

![The controller: LM2596, Mini-360 and the ESP32-C3 on its socket](assets/u1-install-controller.jpeg)

- The fan cable and the Y splitter run under the Z screw, from one cover to the other:

![Fan cable under the Z screw](assets/u1-install-fan-cable-routing.jpeg)

## Wiring

Each fan output needs its own PWM pin; the tach pin is optional. One output can drive two fans
through a Y splitter, with only one tach wire connected.

| ESP32-C3 pin | Goes to                                    |
| ------------ | ------------------------------------------ |
| any fan pin  | fan PWM (blue wire on Noctua)              |
| any fan pin  | fan tach, optional (green wire on Noctua)  |
| GND          | 12 V supply ground                         |

- Fan pins: the ones listed in `lib/device_config/device_config.h` (see Board config). For the
  ESP32-C3-Zero they are GPIO 0 to 9; the others are flash, USB or serial pins, and GPIO10 drives
  the board's RGB LED. With Board LED set to blue, GPIO8 drives the LED and no fan can use it. So
  1 to 10 fans, fewer when some have a tach pin. The default is one fan:
  PWM on GPIO3, tach on GPIO4.
- GPIO9 is the BOOT button pin: held low at power-on, for example by a tach wire, the board starts
  in download mode, not the firmware. GPIO 2 and 8 are also read at power-on.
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
network (or keeps it on all the time, see below):

| Setting  | Default                                                |
| -------- | ------------------------------------------------------ |
| Name     | `electronics-fart-XXXX` (last 4 hex digits of the MAC) |
| Password | `electronicsfart`                                      |
| Address  | http://192.168.69.2/                                   |

Connections, Recovery WiFi, Change shows the saved password behind the eye button, and sets a
new name, password or "Keep it on all the time"; the device restarts to use them.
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

Connections, Device name, Change sets the address of the page on the home WiFi:
`http://<name>.local/`, `electronics-fart` at first. Give each device its own name: lowercase
letters, digits and inner hyphens, 32 at most. It is not the recovery WiFi name. The device
restarts to use it.

While the recovery network is open, the device tries the home WiFi again 2.5 seconds after each
try ends, also while a phone is joined. The recovery network uses the home WiFi's channel, so the
phone stays joined: with a phone joined, the device only listens on that channel, and when the home
WiFi is not heard there, the Status tab says so. With nobody joined, it also searches every
channel, at most every 10 seconds. Status shows how the last try ended and its signal.
Once the home WiFi is back and the recovery network is empty, it closes.

Tick "Keep it on all the time" in Recovery WiFi to keep the recovery network open from power-on,
also while the device is on the home WiFi. The recovery network then uses the home WiFi's channel:
phones on it drop for a few seconds when the device joins or rejoins the home WiFi on another
channel. If the home WiFi is lost, the device tries it again as above.

The board LED shows the connections. Pick the board's LED in Fans > Board LED: RGB on GPIO10
(ESP32-C3-Zero, the default), blue on GPIO8 (ESP32-C3 SuperMini), or none. A change restarts the
device. The SuperMini's red LED is the power light: it is always on.

| RGB LED | Blue LED   | Means                                        |
| ------- | ---------- | -------------------------------------------- |
| Red     | slow blink | on, not on any network                       |
| Yellow  | slow blink | recovery network open, nobody joined         |
| Blue    | fast blink | a phone or laptop is on the recovery network |
| Green   | solid      | on the home WiFi                             |

"Dark mode" at the top of the page switches the colors. It starts as the system's choice, and
each browser keeps its own.

The page has a web app manifest, so a phone or computer can keep it on the home screen. Browsers
offer a full app install only on `https`, so over the device's plain `http` it may be a
shortcut that opens in the browser.

"Find networks" lists the WiFi networks in range. From the recovery network the search can
drop the phone for a moment; the page then shows "Search failed", and a second try works.

## Firmware update and going back

The device keeps two firmwares: the running one and the previous one. A new firmware runs on
trial. It is kept once it has run for 60 s and read the printer with Klipper ready (with no
printer set, 60 s is enough). Until then, any restart boots the previous firmware: a crash, a
hang, a power cut. After 5 minutes without a printer read, the device goes back by itself.
During the trial, a firmware upload and a settings change that restarts the device are refused.

A loop that stops for 60 s (the page and the upload run there) restarts the device, so a hang
during the trial also goes back.

Firmware, "Go back to previous firmware" boots the previous one on demand. It is refused when
there is none, or when the previous one failed its own trial. During a trial it drops the new
firmware and boots the previous one as it was. Otherwise the previous one runs its own trial,
with the firmware you left as the one to go back to.

## Backup

Firmware, Backup: "Download settings" saves every setting as a `.json` file, both WiFi
passwords too, in plain text: keep the file private. "Upload settings" saves a file back on the
device, passwords included. The MQTT password is in the file too. It is the same JSON as
`GET /api/backup`.

## Fan speed rules

| Situation                                     | Speed                       | `reason`            |
| --------------------------------------------- | --------------------------- | ------------------- |
| mode off                                      | 0                           | `mode_off`          |
| mode manual, hot chamber on                   | Hot Chamber speed           | `hot_chamber`       |
| mode manual                                   | manual speed                | `manual_speed`      |
| mode auto, no good printer reading yet, or none for 30 s | 100%             | `printer_lost`      |
| mode auto, no watched sensor has a reading    | 100%                        | `no_sensor_reading` |
| mode auto, a sensor above its start           | highest curve speed         | `temperature_curve` |
| mode auto, all sensors cool, hot chamber on   | Hot Chamber speed           | `hot_chamber`       |
| mode auto, all sensors 3 C below their start  | 0                           | `all_cool`          |

- In auto mode each sensor climbs from the Auto Starts speed at its "Start at (°C)" to 100% at
  its "Full fart at (°C)", and back down as it cools. The fastest sensor wins. The fans stop
  only once every sensor is 3 C below its start, so they do not flap on and off.
- Hot Chamber watches a chamber thermometer (`temperature_sensor chamber`), a chamber heater
  (`heater_generic panda_breath`), or both. It is on while that heater has a target, or while
  the thermometer is at or above "Chamber start at (°C)" (off again 3 C below it). Then manual
  runs at the Hot Chamber speed, and in auto the Hot Chamber speed replaces the Auto Starts speed
  as the lowest speed. With the printer lost, or the thermometer giving no reading, it stays as
  it was last seen.
- In auto, after power-on the fans run at 100% until the first good printer reading.
- All fans always get the same speed.

## Picking the sensors

No sensors are set at first: in auto mode the fans run at 100% (`no_sensor_reading`) until you
pick some on the Fans tab. Every change on the Fans tab saves at once: a list when you pick, a
number when you leave the field. Each panel saves only its own fields. A fan or Board LED
change restarts the device. Add as many sensors as you like, at any temperature.

When you save a printer that has every sensor of a printer template (see Board config) and
the list is empty, the page fills in and saves that template's sensors and curves.
The Snapmaker U1 template comes built in.

For other printers, once the printer answers, "Use suggested sensors" fills the list with the
sensors most likely to show how hot the electronics run, each with a starting curve, and saves
them:

| Sensor                                                | Start at (°C) | Full fart at (°C) |
| ----------------------------------------------------- | ------- | ------ |
| host CPU (`sensor_type: temperature_host`)            | 55            | 75                |
| main board MCU (`temperature_mcu` on the `mcu` board) | 55            | 75                |
| stepper drivers (`tmc...` objects)                    | 60            | 90                |

At most 4 suggested, in that order. The device reads the printer config to tell them apart.

Snapmaker U1: to watch its CPU, install the cpu-temp plugin from the
[Bespok3d plugin store](https://bespok3d.app/)
([source](https://github.com/Bespok3d/u1-klipper-config-enhancers/tree/29a6147d0eae3b4f7e6deceb3c60223ce5dccf27/cpu-temp)).
It adds `temperature_sensor Rockchip`, the U1 host CPU.

## MQTT for Home Assistant

Connections, MQTT: the broker address, port, and the user and password if the broker needs
them. An empty address turns MQTT off. A change applies at once, with no restart. The Status
tab shows if the broker is reached, or why not.

- Test: the device tries the broker typed in the form and shows if it connected, or why not.
  Nothing is saved.
- Disconnect: removes the saved broker, so MQTT goes off.

Send only: Home Assistant reads the device, it cannot change anything on it. The device shows
up in Home Assistant on its own (MQTT discovery), named after the device name, with:

| Entity          | Value                                              |
| --------------- | -------------------------------------------------- |
| Fan speed       | `duty_percent`, in %                               |
| Mode            | `off`, `manual` or `auto`                          |
| Reason          | `reason`, see the speed rules table                |
| Printer         | connected or not                                   |
| Fan N rpm       | each fan with a tach pin                           |
| Fan N stalled   | each fan with a tach pin                           |
| one per sensor  | each watched sensor, in °C                         |

| Topic                                              | Content                                     |
| -------------------------------------------------- | ------------------------------------------- |
| `homeassistant/<component>/<id>/<key>/config`      | discovery, retained                         |
| `<id>/state`                                       | every value as one JSON, every 10 s         |
| `<id>/availability`                                | `online`, or `offline` when the device goes |

`<id>` is `electronics_fart_` and the WiFi MAC in hex. A sensor taken off the Fans tab is
removed from Home Assistant too. A new device name or fan list shows after the restart it
causes. A new broker or MQTT turned off leaves the device in Home Assistant as unavailable:
delete it there if it is not wanted. No TLS: use it on the home network.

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
    "station": { "connected": true, "ssid": "home", "ip": "192.0.2.10", "rssi": -60, "last_try": "" },
    "access_point": { "on": false, "ssid": "electronics-fart-cc88", "default_ssid": "electronics-fart-cc88", "ip": "", "clients": 0 }
  },
  "mqtt": { "on": true, "connected": false, "error": "wrong user or password" }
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
| `printer.error`           | last problem reading Moonraker, empty when fine; `klipper not ready: shutdown` after an emergency stop |
| `printer.sensors`         | the watched sensors; `celsius` is `null` when there is no reading     |
| `printer.available_sensors` | every sensor and driver monitor the printer has                     |
| `wifi.station.rssi`       | signal in dBm: live while connected, else what the last try heard; `null` when it heard nothing |
| `wifi.station.last_try`   | how the last home WiFi try ended, for example `network not found (code 201)`, or `joined`; empty before the first one ends |
| `wifi.access_point.ssid`  | name of the recovery WiFi now, until the next restart                 |
| `wifi.access_point.default_ssid` | name used when `access_point.ssid` is saved empty              |
| `mqtt.on`                 | an MQTT broker address is saved                                       |
| `mqtt.connected`          | the broker is reached now                                             |
| `mqtt.error`              | why it is not, empty when connected or off                            |

TMC driver temperatures are `null` while the motors are off: Klipper only reads them with the
drivers enabled.

### POST /api/control

Changes the running mode and manual speed until the next power-on. Both fields are optional.
Send JSON with `Content-Type: application/json`. Any bad field rejects the whole request.

```json
{ "mode": "manual", "manual_percent": 70 }
```

Answer `200` `{"mode":"manual","manual_percent":70}`, or `400` `{"error":"..."}`.
Modes: `off`, `manual`, `auto`.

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
  "sensors": ["temperature_sensor Rockchip", "tmc2240 stepper_x", "tmc2240 stepper_y"],
  "heaters": ["heater_bed", "extruder"],
  "suggested": [
    { "name": "temperature_sensor Rockchip", "start_celsius": 55, "full_celsius": 75 },
    { "name": "tmc2240 stepper_x", "start_celsius": 60, "full_celsius": 90 },
    { "name": "tmc2240 stepper_y", "start_celsius": 60, "full_celsius": 90 }
  ],
  "template": "Snapmaker U1"
}
```

- `heaters` are the printer's heaters, for the Hot Chamber heater.
- `template` is the name of the printer template the printer fits, and `suggested` then holds
  its sensors. `null` when none fits: `suggested` is then the guessed sensors.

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

### POST /api/mqtt/test

Tries an MQTT broker before it is saved, with a connection of its own: the live link stays as it
is. The body is what goes inside `mqtt` in `POST /api/config`, not wrapped in `mqtt`, with the
same rules. A field left out keeps the saved value, the password too.

```json
{ "host": "homeassistant.local", "port": 1883, "user": "fart", "password": "secret" }
```

- Answers `{"connected":true}` when the broker takes the login.
- It takes up to about 8 seconds, longer for a name that does not resolve. Meanwhile the device
  answers no other request.
- Answers `400` `{"error":"..."}` for a bad body, field or empty address, and `502`
  `{"error":"..."}` when the test does not connect: the broker is not reached, it refuses the
  login, the home WiFi is not connected, or the device is out of memory.

### GET /api/board

The fan pins this firmware offers, from `lib/device_config/device_config.h`.

```json
{ "fan_pins": [0, 1, 2, 3, 4, 5, 6, 7, 8, 9] }
```

Any other path under `/api/` answers `404` `{"error":"no such api path"}`.

### GET /api/config

The saved settings. The home WiFi and MQTT passwords are not sent here, only whether one is set
(`password_set`), and the recovery WiFi password is left out. `static_ip` is `null` when the address comes from DHCP.
`access_point.ssid` empty means `electronics-fart-XXXX`.

```json
{
  "wifi": {
    "ssid": "home",
    "static_ip": { "ip": "192.0.2.10", "gateway": "192.0.2.1", "subnet": "255.255.255.0", "dns": "192.0.2.1" },
    "password_set": true
  },
  "hostname": "electronics-fart",
  "access_point": { "ssid": "", "always_on": false },
  "moonraker": { "host": "printer.local", "port": 7125 },
  "mqtt": { "host": "homeassistant.local", "port": 1883, "user": "fart", "password_set": true },
  "cooling": {
    "mode": "auto",
    "manual_percent": 50,
    "auto_start_percent": 20,
    "hot_chamber": { "enabled": true, "thermometer": "temperature_sensor chamber", "heater": "heater_generic panda_breath", "start_celsius": 45, "percent": 60 },
    "sensors": [
      { "name": "temperature_sensor host_cpu", "start_celsius": 55, "full_celsius": 75 },
      { "name": "tmc2209 stepper_x", "start_celsius": 60, "full_celsius": 90 }
    ]
  },
  "fans": [{ "pwm_pin": 3, "tach_pin": 4 }],
  "board_led": "rgb"
}
```

### GET /api/backup

The same as `GET /api/config`, with `"password"` (in plain text) instead of `"password_set"`,
and `access_point.password` and `mqtt.password` (in plain text) too.
Anyone on the WiFi can read it, like the rest of the API.

### POST /api/config

Send JSON with `Content-Type: application/json` (a form body is not read). Send only the
fields to change, same shape as above, with `"password"` instead of
`"password_set"`. Send `access_point.password` and `mqtt.password` only to change them: left
out, the saved one stays.
`cooling.sensors` and `fans` (at most 10), when sent, replace the whole list, and each entry needs all its fields (`tach_pin` may be `null`, no tach wire). Any bad field rejects the whole change.

| Field                     | Rule                                           |
| ------------------------- | ---------------------------------------------- |
| `wifi.ssid`               | up to 32 bytes, empty means no home WiFi       |
| `wifi.password`           | empty, 8 to 63 characters, or 64 hex digits    |
| `wifi.static_ip`          | `null` (DHCP) or all of `ip`, `gateway`, `subnet`, `dns` as dotted IPv4; ip and gateway are hosts of one subnet; the subnet does not include 192.168.69.0/24, the recovery network |
| `hostname`                | lowercase letters, digits, inner hyphens, 32 max |
| `access_point.ssid`       | up to 32 bytes, no ASCII control characters, no space at the start or end, not the same as `wifi.ssid`; empty means `electronics-fart-XXXX` (not compared with `wifi.ssid`) |
| `access_point.password`   | 8 to 63 printable ASCII characters, never empty |
| `access_point.always_on`  | `true` keeps the recovery WiFi open all the time, `false` (default) opens it only when there is no home WiFi or it is lost |
| `moonraker.host`          | letters, digits, hyphens and dots, 64 max      |
| `moonraker.port`          | 1 to 65535                                     |
| `mqtt.host`               | letters, digits, hyphens and dots, 64 max; empty means MQTT off |
| `mqtt.port`               | 1 to 65535, default 1883                       |
| `mqtt.user`               | up to 64 bytes, empty means no login           |
| `mqtt.password`           | up to 64 bytes, used only with a user          |
| percent fields            | whole numbers 0 to 100                         |
| `cooling.mode`            | `off`, `manual` or `auto`                      |
| `auto_start_percent`      | whole number 1 to 100                          |
| `hot_chamber`             | any of `enabled` (true or false), `thermometer` and `heater` (Klipper object names, 64 max, `""` for none, at least one once `enabled` is `true`), `start_celsius`, `percent` |
| `hot_chamber.start_celsius` | a number                                     |
| `hot_chamber.percent`     | whole number 1 to 100                          |
| `sensors[].name`          | Klipper object name, 1 to 64 characters; a repeated name keeps only its first entry |
| `sensors[].*_celsius`     | numbers; start at or above full makes the fans jump to 100% at start |
| `fans`                    | 1 to 10 fans, each pin used once               |
| `fans[].pwm_pin`, `tach_pin` | one of the fan pins of `GET /api/board`, not 8 with `board_led` `blue` |
| `board_led`               | `rgb` (GPIO10, default), `blue` (GPIO8, then no fan pin on GPIO8) or `none` |

Answer `200` `{"saved":true,"restarting":false}`, `400` `{"error":"..."}`, `409`
`{"error":"..."}` for a restarting change while a new firmware is on trial, or `500`
`{"error":"could not save the settings"}`.
A change to the WiFi (name, password, static IP), hostname, recovery WiFi, fans or board LED restarts the device (`"restarting":true`).
A change to the saved mode or manual speed also applies right away.

### POST /api/firmware

Firmware update: a multipart form upload of `firmware.bin` (any field name).

```sh
curl -F "firmware=@.pio/build/esp32c3/firmware.bin" http://electronics-fart.local/api/firmware
```

Answer `200` `{"updated":true,"restarting":true}`, or `400` `{"error":"..."}`.

### POST /api/firmware/previous

Boots the previous firmware (see Firmware update and going back). No body.

```sh
curl -X POST http://electronics-fart.local/api/firmware/previous
```

Answer `200` `{"restarting":true}`, or `409` `{"error":"..."}`.

## Board config

`lib/device_config/device_config.h` holds what differs from board to board and printer to
printer. Edit it, then build:

| Setting                 | Means                                                              |
| ----------------------- | ------------------------------------------------------------------ |
| `kFanCapablePins`       | the GPIOs offered for fans; leave out flash, USB, serial, LED pins |
| `kDefaultFanPwmPin`     | fan 1 PWM pin when nothing is saved (GPIO3)                        |
| `kDefaultFanTachPin`    | fan 1 tach pin when nothing is saved (GPIO4)                       |
| `kRgbLedPin`            | the RGB LED of Board LED `rgb` (GPIO10); not a fan pin             |
| `kBlueLedPin`           | the blue LED of Board LED `blue` (GPIO8)                           |
| `kRecoveryIp`           | the device's address on the recovery WiFi (192.168.69.2)           |
| `kRecoverySubnet`       | the recovery WiFi's mask (255.255.255.0, so 192.168.69.0/24), /24 to /28 |
| `kPrinterTemplates`     | printer models with their sensors and curves (`name`, start, full) |

A printer template has at least 1 sensor, each with its start below its full temperature; the
build fails otherwise.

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
