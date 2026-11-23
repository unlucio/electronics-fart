async function uploadFirmware() {
  const file = byId("firmwareFile").files[0];
  if (!file) return showMessage("firmwareMessage", "Pick a firmware .bin file first.", true);
  const form = new FormData();
  form.append("firmware", file);
  byId("firmwareButton").disabled = true;
  showMessage("firmwareMessage", "Uploading, do not power off...", false);
  try {
    await readAnswer(await fetch("/api/firmware", { method: "POST", body: form }));
    showMessage("firmwareMessage", "Installed. The device restarts now.", false);
  } catch (error) {
    showMessage("firmwareMessage", "Update failed: " + error.message, true);
  } finally {
    byId("firmwareButton").disabled = false;
  }
}

function saveFile(name, text) {
  const url = URL.createObjectURL(new Blob([text], { type: "application/json" }));
  const link = document.createElement("a");
  link.href = url;
  link.download = name;
  document.body.append(link);
  link.click();
  link.remove();
  // Revoked later: some browsers start the download only after click() returns.
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

// The backup holds the WiFi password; /api/config leaves it out.
async function downloadSettings() {
  try {
    const settings = await getJson("/api/backup");
    saveFile(settings.hostname + "-settings.json", JSON.stringify(settings, null, 2));
    showMessage("backupMessage", "Downloaded.", false);
  } catch (error) {
    showMessage("backupMessage", "Download failed: " + error.message, true);
  }
}

async function readSettingsFile(file) {
  let settings = null;
  try { settings = JSON.parse(await file.text()); } catch (error) { settings = null; }
  if (settings === null || typeof settings !== "object" || Array.isArray(settings)) throw new Error("this is not a settings file");
  return settings;
}

// A file from /api/backup sets its WiFi password. An older file has only "password_set", which
// the device ignores, so the saved password stays.
async function restoreSettings() {
  const file = byId("restoreFile").files[0];
  if (!file) return showMessage("backupMessage", "Pick a settings .json file first.", true);
  try {
    const answer = await sendJson("/api/config", await readSettingsFile(file));
    showMessage("backupMessage", answer.restarting ? "Restored. The device restarts now." : "Restored.", false);
    if (answer.restarting) return;
    loadSettings();
    loadControl();
  } catch (error) {
    showMessage("backupMessage", "Restore failed: " + error.message, true);
  }
}
