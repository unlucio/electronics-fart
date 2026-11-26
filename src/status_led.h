#pragma once

#include "device_settings.h"
#include "link_signal.h"

// Once in setup(), before the first showLinkSignal.
void beginStatusLed(BoardLed led);

// Called often: a blinking LED is timed by the calls.
void showLinkSignal(LinkSignal signal);
