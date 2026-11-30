#include "firmware_slots.h"

#include <Arduino.h>
#include <esp_ota_ops.h>

namespace {

bool onTrial = false;

bool isRunningOnTrial() {
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK) return false;
  return state == ESP_OTA_IMG_PENDING_VERIFY;
}

// On a failed write the trial stays on, so the next check tries again.
void keepThisFirmware() {
  const esp_err_t error = esp_ota_mark_app_valid_cancel_rollback();
  if (error != ESP_OK) {
    Serial.printf("firmware: not kept (%s)\n", esp_err_to_name(error));
    return;
  }
  onTrial = false;
  Serial.println("firmware: passed its trial, kept");
}

bool isNoPreviousFirmware(esp_err_t error) { return error == ESP_ERR_OTA_ROLLBACK_FAILED || error == ESP_FAIL; }

// Only returns on an error. With no previous firmware this one is the only one, so it stays;
// any other error keeps the trial on, so the next check tries again.
void bootPreviousAfterFailedTrial() {
  Serial.println("firmware: failed its trial, booting the previous one");
  const esp_err_t error = esp_ota_mark_app_invalid_rollback_and_reboot();
  if (!isNoPreviousFirmware(error)) {
    Serial.printf("firmware: going back failed (%s)\n", esp_err_to_name(error));
    return;
  }
  Serial.printf("firmware: no previous one (%s), keeping this one\n", esp_err_to_name(error));
  keepThisFirmware();
}

bool failedItsTrial(const esp_partition_t* slot) {
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(slot, &state) != ESP_OK) return false;
  return state == ESP_OTA_IMG_ABORTED || state == ESP_OTA_IMG_INVALID;
}

}  // namespace

// The Arduino core marks a new firmware good at power-on unless this answers true.
extern "C" bool verifyRollbackLater() { return true; }

void beginFirmwareTrial() {
  onTrial = isRunningOnTrial();
  if (onTrial) Serial.println("firmware: on trial");
}

bool isFirmwareOnTrial() { return onTrial; }

void serviceFirmwareTrial(const TrialProgress& progress) {
  if (!onTrial) return;
  const TrialVerdict verdict = judgeTrial(progress);
  if (verdict == TrialVerdict::Passed) keepThisFirmware();
  if (verdict == TrialVerdict::Failed) bootPreviousAfterFailedTrial();
}

std::string bootPreviousFirmware() {
  const esp_partition_t* previous = esp_ota_get_next_update_partition(nullptr);
  if (previous == nullptr) return "there is no previous firmware";
  if (failedItsTrial(previous)) return "the previous firmware failed its trial";
  // During the trial the bootloader drops this firmware at the restart and boots the previous one
  // as it was, already kept. Stopping the trial here keeps it from being kept first.
  if (onTrial) {
    onTrial = false;
    return "";
  }
  // Checks the whole image: a cut-off upload left the slot unbootable.
  const esp_err_t error = esp_ota_set_boot_partition(previous);
  if (error == ESP_ERR_OTA_VALIDATE_FAILED) return "the previous firmware was overwritten by an unfinished upload";
  if (error != ESP_OK) return std::string("cannot set the previous firmware to boot (") + esp_err_to_name(error) + ")";
  return "";
}
