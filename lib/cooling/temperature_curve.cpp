#include "temperature_curve.h"

#include <algorithm>
#include <cmath>

int curveDutyPercent(const TemperatureCurve& curve, float celsius, int minimumRunningPercent) {
  if (celsius < curve.startCelsius) return 0;
  if (celsius >= curve.fullCelsius) return 100;

  const float progress = (celsius - curve.startCelsius) / (curve.fullCelsius - curve.startCelsius);
  const float dutyPercent = minimumRunningPercent + progress * (100 - minimumRunningPercent);
  return std::clamp(static_cast<int>(std::lround(dutyPercent)), minimumRunningPercent, 100);
}
