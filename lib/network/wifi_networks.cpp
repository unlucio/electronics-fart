#include "wifi_networks.h"

#include <algorithm>

namespace {

bool isStronger(const WifiNetwork& left, const WifiNetwork& right) { return left.rssi > right.rssi; }

bool isListed(const std::vector<WifiNetwork>& listed, const std::string& ssid) {
  for (const WifiNetwork& network : listed) {
    if (network.ssid == ssid) return true;
  }
  return false;
}

}  // namespace

std::vector<WifiNetwork> listedNetworks(const std::vector<WifiNetwork>& heard) {
  std::vector<WifiNetwork> strongestFirst = heard;
  std::stable_sort(strongestFirst.begin(), strongestFirst.end(), isStronger);
  std::vector<WifiNetwork> listed;
  for (const WifiNetwork& network : strongestFirst) {
    if (network.ssid.empty() || isListed(listed, network.ssid)) continue;
    listed.push_back(network);
  }
  return listed;
}
