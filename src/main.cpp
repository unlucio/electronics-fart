#include <Arduino.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>

#include <atomic>
#include <mutex>
#include <optional>
#include <vector>

#include "api_answers.h"
#include "control_request.h"
#include "cooling_names.h"
#include "cooling_policy.h"
#include "fan_driver.h"
#include "fan_tach.h"
#include "firmware_slots.h"
#include "moonraker_reader.h"
#include "mqtt_link.h"
#include "network_link.h"
#include "printer_address.h"
#include "printer_link.h"
#include "printer_finder.h"
#include "printer_poller.h"
#include "printer_templates.h"
#include "sensor_suggestions.h"
#include "settings_codec.h"
#include "settings_store.h"
#include "status_led.h"
#include "status_report.h"
#include "web_portal.h"

namespace {

constexpr uint32_t kCoolingTickMs = 1000;
constexpr uint32_t kCoolingStackBytes = 4096;
// Above the loop task, so an OTA upload that holds the loop never holds the fans.
constexpr UBaseType_t kCoolingPriority = 2;
// Lets the HTTP answer reach the browser before the device goes down.
constexpr uint32_t kRestartDelayMs = 1000;
constexpr uint32_t kTrialCheckMs = 1000;

// Guards the state below: the cooling task and the portal (loop task) both use it.
// Lock order: stateLock, then the printer poller's or the MQTT link's lock.
std::mutex stateLock;
DeviceSettings settings;
// The mode and manual speed in use now. /api/control changes them without saving.
FanMode runningMode;
int runningManualPercent;

CoolingDecision lastDecision{100, CoolingReason::PrinterLost, {false, false}};
// One entry per fan started at power-on. A saved fan change applies after the restart.
std::vector<std::optional<int>> fanRpm;
std::vector<StallWatch> stallWatches;
// Only the loop task touches these two.
std::optional<uint32_t> restartAtMs;
uint32_t lastTrialCheckMs = 0;
// When the loop task last ran. The cooling task watches it.
std::atomic<uint32_t> loopRanAtMs{0};

PrinterTarget printerTargetFrom(const DeviceSettings& source) {
  return {source.moonraker.host, source.moonraker.port, watchedObjectNames(source.cooling)};
}

CoolingSettings runningCoolingSettings() {
  CoolingSettings cooling = settings.cooling;
  cooling.mode = runningMode;
  cooling.manualPercent = runningManualPercent;
  return cooling;
}

void readFan(uint8_t fanIndex, uint32_t nowMs, uint32_t elapsedMs) {
  const std::optional<uint32_t> pulses = takeTachPulses(fanIndex);
  if (!pulses) return;
  const int rpm = rpmFromPulses(*pulses, elapsedMs);
  fanRpm[fanIndex] = rpm;
  stallWatches[fanIndex] = watchForStall(stallWatches[fanIndex], lastDecision.dutyPercent, rpm, nowMs);
}

void readFans(uint32_t nowMs, uint32_t elapsedMs) {
  for (uint8_t fanIndex = 0; fanIndex < fanRpm.size(); ++fanIndex) readFan(fanIndex, nowMs, elapsedMs);
}

// Call with stateLock held.
void decideAndDrive(const PrinterSnapshot& printer, uint32_t nowMs) {
  const PrinterReading reading{isPrinterLinkFresh(printer.history, nowMs), printer.activeHeaterNames,
                               printer.sensors};
  lastDecision = decideCooling(runningCoolingSettings(), reading, lastDecision.memory);
  setFansDutyPercent(lastDecision.dutyPercent);
}

// Answers the tick time, the start of the next tach window.
uint32_t runCoolingTick(uint32_t lastTickMs) {
  // The snapshot comes first: its read time is then never later than nowMs.
  const PrinterSnapshot printer = printerSnapshot();
  std::lock_guard<std::mutex> guard(stateLock);
  const uint32_t nowMs = millis();
  readFans(nowMs, nowMs - lastTickMs);
  decideAndDrive(printer, nowMs);
  return nowMs;
}

void discardTachPulses() {
  for (uint8_t fanIndex = 0; fanIndex < fanRpm.size(); ++fanIndex) takeTachPulses(fanIndex);
}

// The loop time is read first: the idle time is then never negative.
void restartIfLoopStuck() {
  const uint32_t ranAtMs = loopRanAtMs.load();
  if (!isLoopStuck(millis() - ranAtMs)) return;
  Serial.println("loop stuck, restarting");
  ESP.restart();
}

// A stuck cooling task trips the watchdog, and the restart puts the fans at full speed.
void coolForever(void*) {
  const bool watched = esp_task_wdt_add(nullptr) == ESP_OK;
  if (!watched) Serial.println("cooling: watchdog not armed");
  discardTachPulses();
  uint32_t lastTickMs = millis();
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(kCoolingTickMs));
    lastTickMs = runCoolingTick(lastTickMs);
    if (watched) esp_task_wdt_reset();
    restartIfLoopStuck();
  }
}

void beginCooling() {
  if (xTaskCreate(coolForever, "cooling", kCoolingStackBytes, nullptr, kCoolingPriority, nullptr) == pdPASS) return;
  Serial.println("cooling: task did not start, fans stay at full speed");
}

PrinterReport printerReport(const PrinterSnapshot& printer, uint32_t nowMs) {
  const uint32_t ageMs = nowMs - printer.history.lastReadMs;
  const bool connected = isPrinterLinkFresh(printer.history, nowMs);
  const std::optional<uint32_t> ageSeconds =
      printer.history.everRead ? std::optional<uint32_t>(ageMs / 1000) : std::nullopt;
  return {connected, ageSeconds, printer.error, printer.activeHeaterNames, printer.sensors,
          printer.availableSensorNames, printer.name};
}

std::string statusBody() {
  const PrinterSnapshot printer = printerSnapshot();
  std::lock_guard<std::mutex> guard(stateLock);
  std::vector<FanReport> fans;
  for (uint8_t fanIndex = 0; fanIndex < fanRpm.size(); ++fanIndex) fans.push_back({fanRpm[fanIndex], stallWatches[fanIndex].stalled});
  // esp_timer does not wrap after 49 days like millis().
  const uint32_t uptimeSeconds = esp_timer_get_time() / 1000000;
  const StatusReport report{FIRMWARE_VERSION, uptimeSeconds, runningMode, runningManualPercent, lastDecision,
                            fans, printerReport(printer, millis()), wifiReport(), mqttReport()};
  return encodeStatusReport(report);
}

MqttReading mqttReading() {
  const PrinterSnapshot printer = printerSnapshot();
  std::lock_guard<std::mutex> guard(stateLock);
  std::vector<MqttFanReading> fans;
  for (uint8_t fanIndex = 0; fanIndex < fanRpm.size(); ++fanIndex) fans.push_back({fanRpm[fanIndex], stallWatches[fanIndex].stalled});
  return {lastDecision.dutyPercent, runningMode, lastDecision.reason, isPrinterLinkFresh(printer.history, millis()),
          fans, printer.sensors};
}

std::vector<bool> fanHasTach(const std::vector<FanPins>& fans) {
  std::vector<bool> hasTach;
  for (const FanPins& fan : fans) hasTach.push_back(fan.tachPin.has_value());
  return hasTach;
}

std::string settingsBody() {
  std::lock_guard<std::mutex> guard(stateLock);
  return encodeSettings(settings, SecretHandling::Hide);
}

std::string backupBody() {
  std::lock_guard<std::mutex> guard(stateLock);
  return encodeSettings(settings, SecretHandling::Include);
}

void scheduleRestart() { restartAtMs = millis() + kRestartDelayMs; }

void markLoopRan() { loopRanAtMs = millis(); }

// A saved change to the power-on mode or speed also applies now; otherwise the running ones stay.
void followSavedCooling(const CoolingSettings& before, const CoolingSettings& after) {
  if (after.mode != before.mode) runningMode = after.mode;
  if (after.manualPercent != before.manualPercent) runningManualPercent = after.manualPercent;
}

// The new mode or speed reaches the fans now, not at the next tick.
ApiAnswer changeSettings(const std::string& requestBody) {
  std::lock_guard<std::mutex> guard(stateLock);
  const SettingsPatchResult patch = applySettingsPatch(settings, requestBody);
  if (!patch.accepted) return {400, errorBody(patch.error)};
  // A restart now would boot the previous firmware.
  if (patch.restartNeeded && isFirmwareOnTrial()) {
    return {409, errorBody("a new firmware is on trial for up to 5 minutes, save this once it is kept")};
  }
  if (!saveSettings(patch.settings)) return {500, errorBody("could not save the settings")};

  followSavedCooling(settings.cooling, patch.settings.cooling);
  settings = patch.settings;
  setPrinterTarget(printerTargetFrom(settings));
  setMqttTarget(settings.mqtt, watchedObjectNames(settings.cooling));
  // Read after the target change: a new address must not be driven by the old printer.
  const PrinterSnapshot printer = printerSnapshot();
  decideAndDrive(printer, millis());
  if (patch.restartNeeded) scheduleRestart();
  return {200, settingsSavedBody(patch.restartNeeded)};
}

ApiAnswer control(const std::string& requestBody) {
  const PrinterSnapshot printer = printerSnapshot();
  std::lock_guard<std::mutex> guard(stateLock);
  const ControlRequestResult request = applyControlRequest(runningMode, runningManualPercent, requestBody);
  if (!request.accepted) return {400, errorBody(request.error)};
  runningMode = request.mode;
  runningManualPercent = request.manualPercent;
  decideAndDrive(printer, millis());
  return {200, controlAcceptedBody(runningMode, runningManualPercent)};
}

// Runs on the loop task without stateLock: the cooling task keeps going during the search, but
// the portal, the recovery network DNS and the WiFi checks wait.
ApiAnswer printers() {
  const std::optional<std::vector<FoundPrinter>> found = findPrinters();
  if (!found) return {503, errorBody("mdns is not running, printer search unavailable")};
  return {200, printersFoundBody(*found)};
}

// Without the config, only the stepper drivers can be told apart by name: the list still helps.
std::vector<ConfigSensor> readSectionsOrNone(const std::string& host, uint16_t port) {
  const ConfigSensorsAnswer answer = readConfigSensors(host, port);
  if (answer.sensors) return *answer.sensors;
  Serial.printf("printer config not read: %s\n", answer.error.c_str());
  return {};
}

// Reads the sensor list of any printer address typed on the page, before it is saved. Runs on
// the loop task, like printers().
ApiAnswer printerSensors(const std::string& host, const std::string& portText) {
  const PrinterAddressResult address = parsePrinterAddress(host, portText);
  if (!address.address) return {400, errorBody(address.error)};
  const CatalogAnswer answer = readPrinterCatalog(address.address->host, address.address->port);
  if (!answer.catalog) return {502, errorBody(answer.error)};
  const std::vector<std::string>& sensorNames = answer.catalog->sensorNames;
  const std::vector<std::string>& heaterNames = answer.catalog->heaterNames;
  const std::optional<MatchedTemplate> matched = matchPrinterTemplate(sensorNames);
  if (matched) return {200, printerSensorsBody(sensorNames, heaterNames, matched->sensors, matched->name)};
  const std::vector<WatchedSensor> suggested = suggestSensors(
      sensorNames, readSectionsOrNone(address.address->host, address.address->port), kMaxSuggestedSensors);
  return {200, printerSensorsBody(sensorNames, heaterNames, suggested, std::nullopt)};
}

ApiAnswer wifiNetworks() {
  const std::optional<std::vector<WifiNetwork>> networks = scanWifiNetworks();
  if (!networks) return {503, errorBody("wifi scan failed, try again in a few seconds")};
  return {200, wifiNetworksBody(*networks)};
}

MqttSettings savedMqtt() {
  std::lock_guard<std::mutex> guard(stateLock);
  return settings.mqtt;
}

// Runs on the loop task without stateLock, like printers().
ApiAnswer testMqtt(const std::string& requestBody) {
  const MqttTestResult request = readMqttTest(savedMqtt(), requestBody);
  if (!request.accepted) return {400, errorBody(request.error)};
  const std::string error = testMqttBroker(request.broker);
  if (!error.empty()) return {502, errorBody(error)};
  return {200, mqttTestPassedBody()};
}

void restartWhenDue(uint32_t nowMs) {
  if (!restartAtMs) return;
  if (static_cast<int32_t>(nowMs - *restartAtMs) < 0) return;
  Serial.println("restarting");
  ESP.restart();
}

// A Klipper ready read counts; with no printer set there is nothing to reach.
bool printerReached() {
  const PrinterSnapshot printer = printerSnapshot();
  std::lock_guard<std::mutex> guard(stateLock);
  return printer.history.everRead || settings.moonraker.host.empty();
}

void checkFirmwareTrial(uint32_t nowMs) {
  if (!isFirmwareOnTrial()) return;
  if (nowMs - lastTrialCheckMs < kTrialCheckMs) return;
  lastTrialCheckMs = nowMs;
  serviceFirmwareTrial({nowMs, printerReached()});
}

}  // namespace

// The cooling task starts last, so setup() needs no lock.
void setup() {
  Serial.begin(115200);
  settings = loadSettings();
  // The fans run at full speed until the first decision, one tick after setup(). Until
  // beginFans() they have no PWM signal, which a PWM fan also reads as full speed.
  beginFans(settings.fans);
  setFansDutyPercent(100);
  fanRpm.assign(settings.fans.size(), std::nullopt);
  stallWatches.assign(settings.fans.size(), StallWatch{false, 0, false});

  runningMode = settings.cooling.mode;
  runningManualPercent = settings.cooling.manualPercent;
  Serial.printf("electronics fart %s, mode %s\n", FIRMWARE_VERSION, fanModeName(runningMode));
  beginFirmwareTrial();

  beginStatusLed(settings.boardLed);
  beginNetwork(settings);
  beginPrinterPoller(printerTargetFrom(settings));
  setMqttTarget(settings.mqtt, watchedObjectNames(settings.cooling));
  beginMqttLink(settings.hostname, fanHasTach(settings.fans), mqttReading);
  beginPortal({statusBody, settingsBody, backupBody, changeSettings, control, printers, printerSensors, wifiNetworks, testMqtt, scheduleRestart, markLoopRan});
  markLoopRan();
  beginCooling();
}

void loop() {
  serviceNetwork();
  servicePortal();
  markLoopRan();
  checkFirmwareTrial(millis());
  restartWhenDue(millis());
  delay(1);
}
