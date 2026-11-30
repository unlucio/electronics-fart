#include "moonraker_query.h"

#include <algorithm>

namespace {

constexpr const char* kQueryPath = "/printer/objects/query?";
constexpr const char* kKlipperStateQuery = "webhooks=state";
constexpr const char* kHexDigits = "0123456789ABCDEF";
constexpr const char* kFluiddNamePath = "/server/database/item?namespace=fluidd&key=uiSettings.general.instanceName";
constexpr const char* kMainsailNamePath = "/server/database/item?namespace=mainsail&key=general.printername";

bool isUnreserved(char character) {
  const bool isLetter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
  const bool isDigit = character >= '0' && character <= '9';
  return isLetter || isDigit || character == '-' || character == '_' || character == '.' || character == '~';
}

// Moonraker keeps only the last value of a repeated query key, so each object gets one key with
// all its fields: "heater_bed=target,temperature".
struct ObjectFields {
  std::string objectName;
  std::vector<std::string> fields;
};

void addField(std::vector<ObjectFields>& objects, const std::string& objectName, const std::string& field) {
  for (ObjectFields& object : objects) {
    if (object.objectName != objectName) continue;
    if (std::find(object.fields.begin(), object.fields.end(), field) == object.fields.end())
      object.fields.push_back(field);
    return;
  }
  objects.push_back({objectName, {field}});
}

std::string joinFields(const std::vector<std::string>& fields) {
  std::string joined;
  for (const std::string& field : fields) {
    if (!joined.empty()) joined += ',';
    joined += field;
  }
  return joined;
}

void appendObject(std::string& path, const ObjectFields& object) {
  if (path.back() != '?') path += '&';
  path += encodeQueryComponent(object.objectName);
  path += '=';
  path += joinFields(object.fields);
}

}  // namespace

std::string encodeQueryComponent(const std::string& text) {
  std::string encoded;
  for (const char character : text) {
    if (isUnreserved(character)) {
      encoded += character;
      continue;
    }
    const auto byte = static_cast<unsigned char>(character);
    encoded += '%';
    encoded += kHexDigits[byte >> 4];
    encoded += kHexDigits[byte & 0x0F];
  }
  return encoded;
}

std::string printerCatalogPath() {
  return std::string(kQueryPath) + "heaters=available_heaters,available_sensors,available_monitors&" +
         kKlipperStateQuery;
}

std::string printerConfigPath() { return std::string(kQueryPath) + "configfile=settings"; }

std::string printerStatusPath(const std::vector<std::string>& heaterNames,
                              const std::vector<std::string>& sensorNames) {
  std::vector<ObjectFields> objects;
  for (const std::string& heaterName : heaterNames) addField(objects, heaterName, "target");
  for (const std::string& sensorName : sensorNames) addField(objects, sensorName, "temperature");

  std::string path = std::string(kQueryPath) + kKlipperStateQuery;
  for (const ObjectFields& object : objects) appendObject(path, object);
  return path;
}

std::vector<std::string> printerNamePaths() { return {kFluiddNamePath, kMainsailNamePath}; }
