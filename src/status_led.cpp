#include "status_led.h"

#include <Arduino.h>

#include <optional>

namespace {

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

BoardLed boardLed = BoardLed::None;
// Each RGB write blocks for the LED's data frame, so only a change is sent.
std::optional<LinkSignal> shownSignal;
std::optional<bool> shownBlueLit;

void showColor(LinkSignal signal) {
  if (shownSignal == signal) return;
  shownSignal = signal;
  const LedColor color = colorOf(signal);
  // neopixelWrite sends green first, but this LED takes red first (Waveshare ESP32-C3-Zero FAQ):
  // swapping the two arguments puts each value in the right place.
  neopixelWrite(kRgbLedPin, color.green, color.red, color.blue);
}

// The SuperMini's blue LED lights when its pin is LOW.
void showBlue(LinkSignal signal) {
  const bool lit = blueLedLit(signal, millis());
  if (shownBlueLit == lit) return;
  shownBlueLit = lit;
  digitalWrite(kBlueLedPin, lit ? LOW : HIGH);
}

}  // namespace

// A restart leaves an RGB LED on its last colour: with another board LED picked, it is turned off.
void beginStatusLed(BoardLed led) {
  boardLed = led;
  if (led != BoardLed::Rgb) neopixelWrite(kRgbLedPin, 0, 0, 0);
  if (led == BoardLed::Blue) pinMode(kBlueLedPin, OUTPUT);
}

void showLinkSignal(LinkSignal signal) {
  switch (boardLed) {
    case BoardLed::Rgb: return showColor(signal);
    case BoardLed::Blue: return showBlue(signal);
    case BoardLed::None: return;
  }
}
