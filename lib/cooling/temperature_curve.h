#pragma once

// Linear fan curve for one temperature sensor: fans start at startCelsius and reach full speed
// at fullCelsius.
struct TemperatureCurve {
  float startCelsius;
  float fullCelsius;
};

// Duty the curve asks for at this temperature, in percent. Below the start it asks for 0; from
// the start it climbs linearly from minimumRunningPercent to 100.
int curveDutyPercent(const TemperatureCurve& curve, float celsius, int minimumRunningPercent);
