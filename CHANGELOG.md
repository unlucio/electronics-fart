# Changelog

Every change that reaches the device, newest first. Versions follow
[Semantic Versioning](https://semver.org/): while the version starts with 0, a change that breaks
the API or the saved settings bumps the middle number. The version lives in `platformio.ini`
(`FIRMWARE_VERSION`).

## 0.3.1 - 2026-11-30

### Added

- Dark mode, with a "Dark mode" switch at the top of the page. It starts as the system's choice
  and this browser keeps yours.

## 0.3.0 - 2026-11-30

### Added

- A new firmware runs on trial: it is kept once it has run 60 s and read the printer. A crash, a
  hang or 5 minutes without the printer boots the previous firmware.
- The device restarts when its loop (page, upload) stops for 60 s.
- Firmware, "Go back to previous firmware", and `POST /api/firmware/previous`.
- During the trial, a firmware upload and a settings change that restarts the device are refused.

## 0.2.0 - 2026-11-29

### Added

- MQTT for Home Assistant: discovery, mode, fan speed, stalled fans and each watched sensor.
- Hot Chamber: a chamber heater or thermometer raises the lowest fan speed.
- Device name setting, for `http://<name>.local/`.
- Board LED setting (RGB on GPIO10, blue on GPIO8, or none) showing the connections.
- Recovery WiFi "Keep it on all the time".
- Status shows how the last home WiFi try ended and its signal.
- Printer templates fill in a known printer's sensors and curves.
- The sensor list is read again after Klipper leaves its ready state (emergency stop, restart,
  error); meanwhile `printer.error` says `klipper not ready: <state>`.

### Changed

- The home WiFi is tried again 2.5 s after each try ends, also while a phone is on the recovery
  network.
- The recovery network is at `http://192.168.69.2/`.
- The Fans tab saves by itself; each panel saves only its own fields.
- No limit on the number of sensors or their temperatures.
- Each sensor can be watched once: sensors in use are hidden from the other rows.

### Removed

- The `heater` mode. Modes are `off`, `manual` and `auto`.

## 0.1.0 - 2026-11-23

First version.
