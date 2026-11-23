#include "printer_link.h"

bool isPrinterLinkFresh(const PrinterLinkHistory& history, uint32_t nowMs) {
  if (!history.everRead) return false;
  // Unsigned subtraction stays correct when millis() wraps around.
  return nowMs - history.lastReadMs <= kPrinterReadingMaxAgeMs;
}
