#pragma once

#include <cstdint>
#include <string>

// Why the last home WiFi try failed, in words, with the ESP-IDF reason code for a closer look.
// The codes are wifi_err_reason_t in esp_wifi_types.h.
std::string disconnectReasonText(uint8_t reason);
