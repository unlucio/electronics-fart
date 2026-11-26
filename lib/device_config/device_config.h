#pragma once

// Edit this file for your board and printers, then build.

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>

// The GPIOs offered for fans. Leave out the pins your board uses for flash, USB, serial and its LED:
// ESP32-C3 boards come in many shapes and they differ. This list is for the ESP32-C3-Zero. Keep
// GPIO8 for the ESP32-C3 SuperMini too: with Board LED set to blue, a fan on it is refused.
constexpr uint8_t kFanCapablePins[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};

// Fan 1 when nothing is saved yet. Both must be in kFanCapablePins.
constexpr uint8_t kDefaultFanPwmPin = 3;
constexpr uint8_t kDefaultFanTachPin = 4;

// The board LEDs the portal offers: the ESP32-C3-Zero's RGB LED and the ESP32-C3 SuperMini's blue LED.
constexpr uint8_t kRgbLedPin = 10;
constexpr uint8_t kBlueLedPin = 8;

// The recovery WiFi: the device's own address, and the network it opens.
constexpr std::array<uint8_t, 4> kRecoveryIp = {192, 168, 69, 2};
constexpr std::array<uint8_t, 4> kRecoverySubnet = {255, 255, 255, 0};

struct TemplateSensor {
  const char* name;
  float startCelsius;
  float fullCelsius;
};

// The sensors one printer model has, with their curves. The page fills them in when the printer
// it is connected to has all of them and no sensor is set yet.
struct PrinterTemplate {
  const char* name;
  const TemplateSensor* sensors;
  size_t sensorCount;
};

constexpr TemplateSensor kSnapmakerU1Sensors[] = {
    {"temperature_sensor Rockchip", 55.0f, 75.0f},
    {"tmc2240 stepper_x", 60.0f, 90.0f},
    {"tmc2240 stepper_y", 60.0f, 90.0f},
};

constexpr PrinterTemplate kPrinterTemplates[] = {
    {"Snapmaker U1", kSnapmakerU1Sensors, std::size(kSnapmakerU1Sensors)},
};
