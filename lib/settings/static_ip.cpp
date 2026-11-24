#include "static_ip.h"

#include <bitset>
#include <cstddef>

#include "device_config.h"

namespace {

constexpr size_t kMaxOctetDigits = 3;
constexpr int kMaxOctet = 255;
constexpr uint32_t kLoopbackOctet = 127;
constexpr uint32_t kFirstMulticastOctet = 224;
uint32_t asNumber(const Ipv4Address& address) {
  return (uint32_t{address[0]} << 24) | (uint32_t{address[1]} << 16) | (uint32_t{address[2]} << 8) | address[3];
}

Ipv4Address asAddress(uint32_t number) {
  return {static_cast<uint8_t>(number >> 24), static_cast<uint8_t>(number >> 16), static_cast<uint8_t>(number >> 8),
          static_cast<uint8_t>(number)};
}

// "192.0.2.0/24".
std::string networkText(uint32_t ip, uint32_t mask) {
  return ipv4Text(asAddress(ip & mask)) + "/" + std::to_string(std::bitset<32>(mask).count());
}

bool isDigit(char character) { return character >= '0' && character <= '9'; }

std::optional<uint8_t> parseOctet(const std::string& text) {
  if (text.empty() || text.size() > kMaxOctetDigits) return std::nullopt;
  int value = 0;
  for (const char character : text) {
    if (!isDigit(character)) return std::nullopt;
    value = value * 10 + (character - '0');
  }
  if (value > kMaxOctet) return std::nullopt;
  return static_cast<uint8_t>(value);
}

// The ones of a mask come first, then only zeros: 255.255.255.0, not 255.0.255.0.
bool isContiguousMask(uint32_t mask) {
  const uint32_t hostBits = ~mask;
  return mask != 0 && (hostBits & (hostBits + 1)) == 0;
}

bool isUnicast(uint32_t address) {
  const uint32_t firstOctet = address >> 24;
  return firstOctet != 0 && firstOctet != kLoopbackOctet && firstOctet < kFirstMulticastOctet;
}

// Not the all-zeros or all-ones host part of the subnet. A /31 or /32 mask leaves no such host.
bool isHostOf(uint32_t address, uint32_t mask) {
  const uint32_t hostPart = address & ~mask;
  return hostPart != 0 && hostPart != ~mask;
}

// The recovery network keeps its own subnet while the device also tries the home WiFi: a home
// subnet that covers it would send replies for one network out of the other.
bool overlapsRecoveryNetwork(uint32_t ip, uint32_t mask) {
  const uint32_t widerMask = mask & asNumber(kRecoverySubnet);
  return (ip & widerMask) == (asNumber(kRecoveryIp) & widerMask);
}

std::string recoveryOverlapError() {
  return "wifi static_ip subnet must not include " + networkText(asNumber(kRecoveryIp), asNumber(kRecoverySubnet)) +
         ", the recovery network";
}

}  // namespace

bool operator==(const StaticIp& left, const StaticIp& right) {
  return left.ip == right.ip && left.gateway == right.gateway && left.subnet == right.subnet && left.dns == right.dns;
}

bool operator!=(const StaticIp& left, const StaticIp& right) { return !(left == right); }

std::optional<Ipv4Address> parseIpv4(const std::string& text) {
  Ipv4Address address{};
  size_t start = 0;
  for (size_t index = 0; index < address.size(); ++index) {
    const size_t dot = text.find('.', start);
    const bool isLast = index + 1 == address.size();
    if (isLast != (dot == std::string::npos)) return std::nullopt;
    const std::optional<uint8_t> octet = parseOctet(text.substr(start, dot - start));
    if (!octet) return std::nullopt;
    address[index] = *octet;
    start = dot + 1;
  }
  return address;
}

std::string ipv4Text(const Ipv4Address& address) {
  return std::to_string(address[0]) + "." + std::to_string(address[1]) + "." + std::to_string(address[2]) + "." +
         std::to_string(address[3]);
}

std::string checkStaticIp(const StaticIp& staticIp) {
  const uint32_t mask = asNumber(staticIp.subnet);
  if (!isContiguousMask(mask)) return "wifi static_ip subnet must be a mask like 255.255.255.0";
  const uint32_t ip = asNumber(staticIp.ip);
  if (!isUnicast(ip)) return "wifi static_ip ip must be a normal address, not 0.x, 127.x or 224 and up";
  if (!isHostOf(ip, mask)) return "wifi static_ip ip is the network or broadcast address of its subnet";
  if (overlapsRecoveryNetwork(ip, mask)) return recoveryOverlapError();
  const uint32_t gateway = asNumber(staticIp.gateway);
  if ((gateway & mask) != (ip & mask)) return "wifi static_ip gateway must be in the same subnet as the ip";
  if (!isHostOf(gateway, mask)) return "wifi static_ip gateway is the network or broadcast address of its subnet";
  if (gateway == ip) return "wifi static_ip gateway must not be the ip itself";
  if (!isUnicast(asNumber(staticIp.dns))) return "wifi static_ip dns must be a normal address, not 0.x, 127.x or 224 and up";
  return "";
}
