#include "status_led.h"

#include <Arduino.h>

#include <optional>

namespace {

constexpr uint8_t kLedPin = 10;
// Full power is too bright to look at.
constexpr uint8_t kBrightness = 64;

struct LedColor {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
};

LedColor colorOf(LinkSignal signal) {
  switch (signal) {
    case LinkSignal::PoweredOn: return {kBrightness, 0, 0};
    case LinkSignal::RecoveryWaiting: return {kBrightness, kBrightness, 0};
    case LinkSignal::RecoveryJoined: return {0, 0, kBrightness};
    case LinkSignal::HomeWifi: return {0, kBrightness, 0};
  }
  return {kBrightness, 0, 0};
}

// Each write blocks for the LED's data frame, so only a change is sent.
std::optional<LinkSignal> shownSignal;

}  // namespace

void showLinkSignal(LinkSignal signal) {
  if (shownSignal == signal) return;
  shownSignal = signal;
  const LedColor color = colorOf(signal);
  // neopixelWrite sends green first, but this LED takes red first (Waveshare ESP32-C3-Zero FAQ):
  // swapping the two arguments puts each value in the right place.
  neopixelWrite(kLedPin, color.green, color.red, color.blue);
}
