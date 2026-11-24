#pragma once

#include "link_signal.h"

// The board's RGB LED (a WS2812B on GPIO10 of the Waveshare ESP32-C3-Zero).
void showLinkSignal(LinkSignal signal);
