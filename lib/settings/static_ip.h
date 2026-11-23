#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

// A fixed IPv4 address for a home WiFi with no DHCP server.

using Ipv4Address = std::array<uint8_t, 4>;

struct StaticIp {
  Ipv4Address ip;
  Ipv4Address gateway;
  Ipv4Address subnet;
  Ipv4Address dns;
};

bool operator==(const StaticIp& left, const StaticIp& right);
bool operator!=(const StaticIp& left, const StaticIp& right);

// "192.0.2.10": four whole numbers 0 to 255, nothing else. Nothing when the text is not one.
std::optional<Ipv4Address> parseIpv4(const std::string& text);
std::string ipv4Text(const Ipv4Address& address);

// An error text when the addresses cannot work together, empty when they can.
std::string checkStaticIp(const StaticIp& staticIp);
