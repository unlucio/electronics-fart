#include "printer_poller.h"

#include <Arduino.h>

#include <algorithm>
#include <mutex>
#include <optional>

#include "moonraker_parse.h"
#include "moonraker_query.h"
#include "moonraker_reader.h"

namespace {

constexpr uint32_t kPollIntervalMs = 2000;
constexpr uint32_t kTaskStackBytes = 8192;
// The name changes only when someone renames the printer in Fluidd or Mainsail.
constexpr uint32_t kNameRefreshMs = 60000;

std::mutex printerLock;
PrinterTarget sharedTarget;
const PrinterSnapshot kNotReadYet{{false, 0}, "not read yet", {}, {}, {}, ""};
PrinterSnapshot sharedSnapshot = kNotReadYet;

PrinterTarget currentTarget() {
  std::lock_guard<std::mutex> guard(printerLock);
  return sharedTarget;
}

bool samePrinter(const PrinterTarget& left, const PrinterTarget& right) {
  return left.host == right.host && left.port == right.port;
}

// A poll still running when the address changes must not report the old printer as the new one.
void recordFailure(const PrinterTarget& target, const std::string& error) {
  std::lock_guard<std::mutex> guard(printerLock);
  if (!samePrinter(target, sharedTarget)) return;
  sharedSnapshot.error = error;
}

void recordSuccess(const PrinterTarget& target, const PrinterStatus& status, const PrinterCatalog& catalog) {
  std::lock_guard<std::mutex> guard(printerLock);
  if (!samePrinter(target, sharedTarget)) return;
  sharedSnapshot = {{true, millis()}, "", status.activeHeaterNames, status.sensors, catalog.sensorNames,
                    sharedSnapshot.name};
}

void recordName(const PrinterTarget& target, const std::string& name) {
  std::lock_guard<std::mutex> guard(printerLock);
  if (!samePrinter(target, sharedTarget)) return;
  sharedSnapshot.name = name;
}

std::optional<PrinterCatalog> readCatalog(const PrinterTarget& target) {
  const CatalogAnswer answer = readPrinterCatalog(target.host, target.port);
  if (!answer.catalog) recordFailure(target, answer.error);
  return answer.catalog;
}

// Klipper may not know a configured sensor (typo, removed mod), so only known ones are asked for.
std::vector<std::string> knownSensorNames(const PrinterTarget& target, const PrinterCatalog& catalog) {
  std::vector<std::string> known;
  for (const std::string& name : target.watchedSensorNames) {
    const bool inCatalog =
        std::find(catalog.sensorNames.begin(), catalog.sensorNames.end(), name) != catalog.sensorNames.end();
    if (inCatalog) known.push_back(name);
  }
  return known;
}

// Empty when the printer does not have the sensor.
SensorReading readingNamed(const std::vector<SensorReading>& sensors, const std::string& name) {
  for (const SensorReading& reading : sensors) {
    if (reading.objectName == name) return reading;
  }
  return {name, std::nullopt};
}

// Every configured sensor gets a reading.
std::vector<SensorReading> watchedReadings(const PrinterTarget& target, const PrinterStatus& status) {
  std::vector<SensorReading> readings;
  for (const std::string& name : target.watchedSensorNames) readings.push_back(readingNamed(status.sensors, name));
  return readings;
}

bool readStatus(const PrinterTarget& target, const PrinterCatalog& catalog) {
  const std::vector<std::string> sensorNames = knownSensorNames(target, catalog);
  const MoonrakerAnswer answer =
      readMoonraker(target.host, target.port, printerStatusPath(catalog.heaterNames, sensorNames));
  if (!answer.body) {
    recordFailure(target, answer.error);
    return false;
  }
  const auto status = parsePrinterStatus(*answer.body, catalog.heaterNames, sensorNames);
  if (!status) {
    recordFailure(target, "unexpected moonraker answer");
    return false;
  }
  // A false return makes the next poll read the catalog again, once Klipper is back.
  if (status->klipperState != kKlipperReady) {
    recordFailure(target, klipperNotReadyError(status->klipperState));
    return false;
  }
  recordSuccess(target, {status->activeHeaterNames, watchedReadings(target, *status)}, catalog);
  return true;
}

// What the poller remembers between polls, for the target it was read for. The catalog is read
// again after any failure, including Klipper leaving its ready state (emergency stop, restart,
// error), since it can then change, and when the target changes: a
// sensor picked on the page from a fresh read may be newer than the cached catalog. The name is
// read again only when the printer changes, or once its refresh time has passed.
struct PollState {
  PrinterTarget target;
  std::optional<PrinterCatalog> catalog;
  std::optional<uint32_t> nameReadAtMs;
};

bool nameIsDue(const PollState& state) {
  return !state.nameReadAtMs || millis() - *state.nameReadAtMs >= kNameRefreshMs;
}

// A failed read keeps the name shown, and waits for the next refresh like a good one.
void refreshName(PollState& state) {
  if (!nameIsDue(state)) return;
  const PrinterNameAnswer answer = readPrinterName(state.target.host, state.target.port);
  if (answer.answered) recordName(state.target, answer.name);
  state.nameReadAtMs = millis();
}

bool sameTarget(const PrinterTarget& left, const PrinterTarget& right) {
  return samePrinter(left, right) && left.watchedSensorNames == right.watchedSensorNames;
}

PollState stateFor(const PrinterTarget& target, const PollState& previous) {
  const std::optional<uint32_t> nameReadAtMs =
      samePrinter(target, previous.target) ? previous.nameReadAtMs : std::nullopt;
  return {target, std::nullopt, nameReadAtMs};
}

void pollOnce(PollState& state) {
  const PrinterTarget target = currentTarget();
  if (!sameTarget(target, state.target)) state = stateFor(target, state);
  std::optional<PrinterCatalog>& catalog = state.catalog;
  if (target.host.empty()) {
    recordFailure(target, "moonraker host not set");
    return;
  }
  if (!catalog) catalog = readCatalog(target);
  if (!catalog) return;
  if (!readStatus(target, *catalog)) {
    catalog.reset();
    return;
  }
  // A name read only follows a good status read, so a dead printer is not asked twice as often.
  refreshName(state);
}

void pollPrinterForever(void*) {
  PollState state{{"", 0, {}}, std::nullopt, std::nullopt};
  for (;;) {
    pollOnce(state);
    vTaskDelay(pdMS_TO_TICKS(kPollIntervalMs));
  }
}

}  // namespace

void beginPrinterPoller(const PrinterTarget& target) {
  setPrinterTarget(target);
  if (xTaskCreate(pollPrinterForever, "printer", kTaskStackBytes, nullptr, 1, nullptr) != pdPASS) {
    Serial.println("printer: reader task did not start");
  }
}

void setPrinterTarget(const PrinterTarget& target) {
  std::lock_guard<std::mutex> guard(printerLock);
  if (!samePrinter(target, sharedTarget)) sharedSnapshot = kNotReadYet;
  sharedTarget = target;
}

PrinterSnapshot printerSnapshot() {
  std::lock_guard<std::mutex> guard(printerLock);
  return sharedSnapshot;
}
