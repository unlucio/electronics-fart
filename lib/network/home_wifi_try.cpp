#include "home_wifi_try.h"

namespace {

// Values of wifi_err_reason_t (esp_wifi_types.h), copied so the unit tests build without ESP-IDF.
constexpr uint8_t kAuthExpire = 2;
constexpr uint8_t kAssocExpire = 4;
constexpr uint8_t kFourWayHandshakeTimeout = 15;
constexpr uint8_t kTimeout = 39;
constexpr uint8_t kBeaconTimeout = 200;
constexpr uint8_t kNoApFound = 201;
constexpr uint8_t kAuthFail = 202;
constexpr uint8_t kAssocFail = 203;
constexpr uint8_t kHandshakeTimeout = 204;
constexpr uint8_t kConnectionFail = 205;

const char* reasonWords(uint8_t reason) {
  switch (reason) {
    case kAuthExpire:
    case kAssocExpire:
    case kTimeout:
      return "router did not answer";
    case kFourWayHandshakeTimeout:
    case kHandshakeTimeout:
      return "password handshake failed";
    case kBeaconTimeout:
      return "signal lost";
    case kNoApFound:
      return "network not found";
    case kAuthFail:
      return "login refused";
    case kAssocFail:
      return "join refused";
    case kConnectionFail:
      return "connection failed";
    default:
      return "failed";
  }
}

}  // namespace

std::string disconnectReasonText(uint8_t reason) {
  return std::string(reasonWords(reason)) + " (code " + std::to_string(reason) + ")";
}
