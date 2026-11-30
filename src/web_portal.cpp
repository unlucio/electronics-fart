#include "web_portal.h"

#include <Arduino.h>
#include <Update.h>
#include <WebServer.h>

#include "api_answers.h"
#include "firmware_slots.h"

namespace {

constexpr uint16_t kHttpPort = 80;
constexpr const char* kJsonType = "application/json";

// From board_build.embed_files in platformio.ini: the symbol is the file path with "/", "." and "-"
// turned into "_".
extern const uint8_t kPageStart[] asm("_binary_src_web_index_html_start");
extern const uint8_t kPageEnd[] asm("_binary_src_web_index_html_end");
extern const uint8_t kStyleStart[] asm("_binary_src_web_style_css_start");
extern const uint8_t kStyleEnd[] asm("_binary_src_web_style_css_end");
extern const uint8_t kThemeScriptStart[] asm("_binary_src_web_theme_js_start");
extern const uint8_t kThemeScriptEnd[] asm("_binary_src_web_theme_js_end");
extern const uint8_t kPageScriptStart[] asm("_binary_src_web_page_js_start");
extern const uint8_t kPageScriptEnd[] asm("_binary_src_web_page_js_end");
extern const uint8_t kApiScriptStart[] asm("_binary_src_web_api_js_start");
extern const uint8_t kApiScriptEnd[] asm("_binary_src_web_api_js_end");
extern const uint8_t kStatusScriptStart[] asm("_binary_src_web_status_js_start");
extern const uint8_t kStatusScriptEnd[] asm("_binary_src_web_status_js_end");
extern const uint8_t kWifiScriptStart[] asm("_binary_src_web_wifi_js_start");
extern const uint8_t kWifiScriptEnd[] asm("_binary_src_web_wifi_js_end");
extern const uint8_t kDeviceNameScriptStart[] asm("_binary_src_web_device_name_js_start");
extern const uint8_t kDeviceNameScriptEnd[] asm("_binary_src_web_device_name_js_end");
extern const uint8_t kPrinterScriptStart[] asm("_binary_src_web_printer_js_start");
extern const uint8_t kPrinterScriptEnd[] asm("_binary_src_web_printer_js_end");
extern const uint8_t kRecoveryWifiScriptStart[] asm("_binary_src_web_recovery_wifi_js_start");
extern const uint8_t kRecoveryWifiScriptEnd[] asm("_binary_src_web_recovery_wifi_js_end");
extern const uint8_t kMqttScriptStart[] asm("_binary_src_web_mqtt_js_start");
extern const uint8_t kMqttScriptEnd[] asm("_binary_src_web_mqtt_js_end");
extern const uint8_t kSensorsScriptStart[] asm("_binary_src_web_sensors_js_start");
extern const uint8_t kSensorsScriptEnd[] asm("_binary_src_web_sensors_js_end");
extern const uint8_t kHotChamberScriptStart[] asm("_binary_src_web_hot_chamber_js_start");
extern const uint8_t kHotChamberScriptEnd[] asm("_binary_src_web_hot_chamber_js_end");
extern const uint8_t kFansScriptStart[] asm("_binary_src_web_fans_js_start");
extern const uint8_t kFansScriptEnd[] asm("_binary_src_web_fans_js_end");
extern const uint8_t kFirmwareScriptStart[] asm("_binary_src_web_firmware_js_start");
extern const uint8_t kFirmwareScriptEnd[] asm("_binary_src_web_firmware_js_end");
extern const uint8_t kAppScriptStart[] asm("_binary_src_web_app_js_start");
extern const uint8_t kAppScriptEnd[] asm("_binary_src_web_app_js_end");
extern const uint8_t kManifestStart[] asm("_binary_src_web_manifest_webmanifest_start");
extern const uint8_t kManifestEnd[] asm("_binary_src_web_manifest_webmanifest_end");
extern const uint8_t kIcon192Start[] asm("_binary_src_web_icon_192_png_start");
extern const uint8_t kIcon192End[] asm("_binary_src_web_icon_192_png_end");
extern const uint8_t kIcon512Start[] asm("_binary_src_web_icon_512_png_start");
extern const uint8_t kIcon512End[] asm("_binary_src_web_icon_512_png_end");

WebServer server(kHttpPort);
constexpr const char* kAnotherFirmwareSetToBoot = "another firmware is set to boot, the device is restarting";

PortalHooks portalHooks;
std::string firmwareError;
// This request wrote a good image.
bool firmwareWritten = false;
// A good image is set to boot and the restart is on its way.
bool firmwareInstalled = false;

void sendJson(int statusCode, const std::string& body) { server.send(statusCode, kJsonType, body.c_str()); }

void sendAnswer(const ApiAnswer& answer) { sendJson(answer.statusCode, answer.body); }

std::string requestBody() { return server.arg("plain").c_str(); }

struct EmbeddedFile {
  const char* path;
  const char* contentType;
  const uint8_t* start;
  const uint8_t* end;
};

const EmbeddedFile kEmbeddedFiles[] = {
  {"/", "text/html", kPageStart, kPageEnd},
  {"/style.css", "text/css", kStyleStart, kStyleEnd},
  {"/theme.js", "text/javascript", kThemeScriptStart, kThemeScriptEnd},
  {"/page.js", "text/javascript", kPageScriptStart, kPageScriptEnd},
  {"/api.js", "text/javascript", kApiScriptStart, kApiScriptEnd},
  {"/status.js", "text/javascript", kStatusScriptStart, kStatusScriptEnd},
  {"/wifi.js", "text/javascript", kWifiScriptStart, kWifiScriptEnd},
  {"/device-name.js", "text/javascript", kDeviceNameScriptStart, kDeviceNameScriptEnd},
  {"/printer.js", "text/javascript", kPrinterScriptStart, kPrinterScriptEnd},
  {"/recovery-wifi.js", "text/javascript", kRecoveryWifiScriptStart, kRecoveryWifiScriptEnd},
  {"/mqtt.js", "text/javascript", kMqttScriptStart, kMqttScriptEnd},
  {"/sensors.js", "text/javascript", kSensorsScriptStart, kSensorsScriptEnd},
  {"/hot-chamber.js", "text/javascript", kHotChamberScriptStart, kHotChamberScriptEnd},
  {"/fans.js", "text/javascript", kFansScriptStart, kFansScriptEnd},
  {"/firmware.js", "text/javascript", kFirmwareScriptStart, kFirmwareScriptEnd},
  {"/app.js", "text/javascript", kAppScriptStart, kAppScriptEnd},
  {"/manifest.webmanifest", "application/manifest+json", kManifestStart, kManifestEnd},
  {"/icon-192.png", "image/png", kIcon192Start, kIcon192End},
  {"/icon-512.png", "image/png", kIcon512Start, kIcon512End},
};

// Each file's route leads here, so the requested path picks the file.
void serveEmbeddedFile() {
  for (const EmbeddedFile& file : kEmbeddedFiles) {
    if (server.uri() != file.path) continue;
    server.send_P(200, file.contentType, reinterpret_cast<const char*>(file.start), file.end - file.start);
    return;
  }
}

void serveStatus() { sendJson(200, portalHooks.statusBody()); }

void serveSettings() { sendJson(200, portalHooks.settingsBody()); }

// The answer holds the passwords: the browser must not keep a copy in its cache.
void serveBackup() {
  server.sendHeader("Cache-Control", "no-store");
  sendJson(200, portalHooks.backupBody());
}

void changeSettings() { sendAnswer(portalHooks.changeSettings(requestBody())); }

void control() { sendAnswer(portalHooks.control(requestBody())); }

void servePrinters() { sendAnswer(portalHooks.printers()); }

void servePrinterSensors() {
  sendAnswer(portalHooks.printerSensors(server.arg("host").c_str(), server.arg("port").c_str()));
}

void serveWifiNetworks() { sendAnswer(portalHooks.wifiNetworks()); }

void testMqtt() { sendAnswer(portalHooks.testMqtt(requestBody())); }

void serveBoard() { sendJson(200, boardBody()); }

// Collected in beginPortal(). Any other body would reach the upload callback as raw data.
bool isMultipartRequest() { return server.header("Content-Type").startsWith("multipart/"); }

void startFirmware() {
  // The next OTA slot is now the boot image: writing it again would erase what was just installed.
  if (firmwareInstalled) {
    firmwareError = kAnotherFirmwareSetToBoot;
    return;
  }
  // The other slot holds the last good firmware, the only one to go back to.
  if (isFirmwareOnTrial()) {
    firmwareError = "the running firmware is on trial for up to 5 minutes, upload once it is kept or go back first";
    return;
  }
  firmwareError.clear();
  firmwareWritten = false;
  // A dropped connection leaves the last upload running, and a running one blocks a new begin().
  if (Update.isRunning()) Update.abort();
  // Same size rule as the core's HTTPUpdateServer: all free app space, rounded down to a sector.
  const uint32_t maxFirmwareBytes = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;
  if (!Update.begin(maxFirmwareBytes, U_FLASH)) firmwareError = Update.errorString();
}

void writeFirmware(HTTPUpload& upload) {
  // The whole upload runs inside one loop pass.
  portalHooks.loopStillRunning();
  if (!firmwareError.empty()) return;
  if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) firmwareError = Update.errorString();
}

void endFirmware() {
  if (!firmwareError.empty()) return;
  firmwareWritten = Update.end(true);
  if (!firmwareWritten) {
    firmwareError = Update.errorString();
    return;
  }
  firmwareInstalled = true;
  // Restarts even when the client drops before the answer: the new image is already set to boot.
  portalHooks.firmwareInstalled();
}

void receiveFirmwareChunk() {
  // server.upload() has no upload behind it on a raw body.
  if (!isMultipartRequest()) {
    firmwareError = "send the firmware as a multipart form upload";
    return;
  }
  HTTPUpload& upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) startFirmware();
  if (upload.status == UPLOAD_FILE_WRITE) writeFirmware(upload);
  if (upload.status == UPLOAD_FILE_END) endFirmware();
  if (upload.status != UPLOAD_FILE_ABORTED) return;
  Update.abort();
  firmwareWritten = false;
  firmwareError = "upload aborted";
}

// One upload's result must not leak into the next request.
void forgetFirmwareUpload() {
  firmwareError.clear();
  firmwareWritten = false;
}

void finishFirmware() {
  const bool written = firmwareWritten;
  const std::string reason = firmwareError.empty() ? "no firmware file received" : firmwareError;
  forgetFirmwareUpload();
  if (!written) {
    sendJson(400, errorBody(reason));
    return;
  }
  sendJson(200, firmwareAcceptedBody());
}

void bootPreviousFirmwareNow() {
  if (firmwareInstalled) {
    sendJson(409, errorBody(kAnotherFirmwareSetToBoot));
    return;
  }
  // A cut-off upload still holds the previous firmware's slot open.
  if (Update.isRunning()) Update.abort();
  const std::string error = bootPreviousFirmware();
  if (!error.empty()) {
    sendJson(409, errorBody(error));
    return;
  }
  // Same as after an upload: the slot now set to boot must not be written again.
  firmwareInstalled = true;
  portalHooks.firmwareInstalled();
  sendJson(200, restartingBody());
}

// Phones and laptops probe a known URL when they join the recovery network. Sending every
// unknown page to the portal makes them open it on their own.
void serveUnknownPath() {
  if (server.uri().startsWith("/api/")) {
    sendJson(404, errorBody("no such api path"));
    return;
  }
  server.sendHeader("Location", String("http://") + server.client().localIP().toString() + "/");
  server.send(302, "text/plain", "");
}

}  // namespace

void beginPortal(const PortalHooks& hooks) {
  portalHooks = hooks;
  const char* collectedHeaders[] = {"Content-Type"};
  server.collectHeaders(collectedHeaders, 1);
  for (const EmbeddedFile& file : kEmbeddedFiles) server.on(file.path, HTTP_GET, serveEmbeddedFile);
  server.on("/api/status", HTTP_GET, serveStatus);
  server.on("/api/config", HTTP_GET, serveSettings);
  server.on("/api/config", HTTP_POST, changeSettings);
  server.on("/api/backup", HTTP_GET, serveBackup);
  server.on("/api/control", HTTP_POST, control);
  server.on("/api/printers", HTTP_GET, servePrinters);
  server.on("/api/printers/sensors", HTTP_GET, servePrinterSensors);
  server.on("/api/wifi/networks", HTTP_GET, serveWifiNetworks);
  server.on("/api/mqtt/test", HTTP_POST, testMqtt);
  server.on("/api/board", HTTP_GET, serveBoard);
  server.on("/api/firmware", HTTP_POST, finishFirmware, receiveFirmwareChunk);
  server.on("/api/firmware/previous", HTTP_POST, bootPreviousFirmwareNow);
  server.onNotFound(serveUnknownPath);
  server.begin();
}

void servicePortal() { server.handleClient(); }
