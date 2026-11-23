#include "fan_driver.h"

#include <Arduino.h>
#include <esp_timer.h>

#include "fan_tach.h"

namespace {

// Noctua PWM spec: 25 kHz (21 to 28 kHz allowed).
constexpr uint32_t kPwmFrequencyHz = 25000;
constexpr uint8_t kPwmResolutionBits = 10;
// The GPIO matrix routes one LEDC channel to many pins, and all fans get the same speed, so one
// channel drives every fan. The C3's 6 channels then do not limit the fan count.
constexpr uint8_t kPwmChannel = 0;
// At 3000 rpm tach edges come 10 ms apart, so edges closer than this are noise.
constexpr int64_t kTachDebounceUs = 2000;

struct TachCounter {
  uint32_t pulses;
  int64_t lastEdgeUs;
};

// The C3 has no pulse counter peripheral and no atomic instructions, so a spinlock guards the
// counters shared with the interrupt.
portMUX_TYPE tachLock = portMUX_INITIALIZER_UNLOCKED;
TachCounter tachCounters[kMaxFans] = {};
// Set once by beginFans(), before any other call.
std::vector<FanPins> startedFans;

void IRAM_ATTR countTachPulse(void* argument) {
  auto* counter = static_cast<TachCounter*>(argument);
  const int64_t nowUs = esp_timer_get_time();
  portENTER_CRITICAL_ISR(&tachLock);
  if (nowUs - counter->lastEdgeUs >= kTachDebounceUs) {
    counter->pulses++;
    counter->lastEdgeUs = nowUs;
  }
  portEXIT_CRITICAL_ISR(&tachLock);
}

void beginTach(uint8_t fanIndex, uint8_t tachPin) {
  pinMode(tachPin, INPUT_PULLUP);
  attachInterruptArg(tachPin, countTachPulse, &tachCounters[fanIndex], FALLING);
}

void beginFan(uint8_t fanIndex, const FanPins& pins) {
  ledcAttachPin(pins.pwmPin, kPwmChannel);
  if (pins.tachPin) beginTach(fanIndex, *pins.tachPin);
}

}  // namespace

void beginFans(const std::vector<FanPins>& fans) {
  startedFans = fans;
  // ledcSetup answers the frequency it got, 0 when it failed.
  if (ledcSetup(kPwmChannel, kPwmFrequencyHz, kPwmResolutionBits) == 0) Serial.println("fans: pwm did not start");
  for (uint8_t fanIndex = 0; fanIndex < startedFans.size(); ++fanIndex) beginFan(fanIndex, startedFans[fanIndex]);
}

void setFansDutyPercent(int dutyPercent) { ledcWrite(kPwmChannel, dutyCounts(dutyPercent, kPwmResolutionBits)); }

std::optional<uint32_t> takeTachPulses(uint8_t fanIndex) {
  if (!startedFans.at(fanIndex).tachPin) return std::nullopt;
  portENTER_CRITICAL(&tachLock);
  const uint32_t pulses = tachCounters[fanIndex].pulses;
  tachCounters[fanIndex].pulses = 0;
  portEXIT_CRITICAL(&tachLock);
  return pulses;
}
