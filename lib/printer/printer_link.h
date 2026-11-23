#pragma once

#include <cstdint>

// How long a printer reading stays good. Past it, the fans go to full speed.
constexpr uint32_t kPrinterReadingMaxAgeMs = 30000;

struct PrinterLinkHistory {
  bool everRead;
  uint32_t lastReadMs;
};

bool isPrinterLinkFresh(const PrinterLinkHistory& history, uint32_t nowMs);
