#pragma once

#include <functional>
#include <string>

// The web page and the JSON API. It only moves bytes; main.cpp decides what they mean.

struct ApiAnswer {
  int statusCode;
  std::string body;
};

struct PortalHooks {
  std::function<std::string()> statusBody;
  std::function<std::string()> settingsBody;
  // The settings with the WiFi password, for the backup file.
  std::function<std::string()> backupBody;
  std::function<ApiAnswer(const std::string& requestBody)> changeSettings;
  std::function<ApiAnswer(const std::string& requestBody)> control;
  // Slow: holds the loop task for a few seconds.
  std::function<ApiAnswer()> printers;
  // Slow: two reads of the printer, so it holds the loop task for up to about 10 seconds, longer
  // for a name that does not resolve (see readMoonraker()).
  std::function<ApiAnswer(const std::string& host, const std::string& portText)> printerSensors;
  // Slow: holds the loop task for about 4 seconds.
  std::function<ApiAnswer()> wifiNetworks;
  // Slow: holds the loop task up to about 8 seconds, longer for a name that does not resolve
  // (see testMqttBroker()).
  std::function<ApiAnswer(const std::string& requestBody)> testMqtt;
  // Called once another firmware is set to boot: an upload, or the previous one. The answer goes
  // out after it.
  std::function<void()> firmwareInstalled;
  // Called for each firmware upload chunk: the upload holds the loop task for its whole length.
  std::function<void()> loopStillRunning;
};

void beginPortal(const PortalHooks& hooks);
// Call on every loop pass.
void servicePortal();
