const RESTART_WAIT_MS = 60000;
const RESTART_POLL_MS = 2000;

function showFirmwareMessage(text, isError) {
  showMessage('firmwareMessage', text, isError);
}

function showUploadProgress(event) {
  if (!event.lengthComputable) return;
  showFirmwareMessage('Uploading ' + Math.round((event.loaded / event.total) * 100) + '%, do not power off...', false);
}

// fetch() cannot report upload progress. The answer becomes a Response so readAnswer() reads it.
function sendFirmware(file) {
  const form = new FormData();
  form.append('firmware', file);
  return new Promise((resolve, reject) => {
    const request = new XMLHttpRequest();
    request.upload.onprogress = showUploadProgress;
    request.onload = () => resolve(new Response(request.responseText, { status: request.status }));
    request.onerror = () => reject(new Error('the connection dropped'));
    request.open('POST', '/api/firmware');
    request.send(form);
  });
}

function pause(milliseconds) {
  return new Promise((resolve) => setTimeout(resolve, milliseconds));
}

// Up for less time than has passed since the install: it restarted. A failed read is expected
// while it is down, so it only means "not yet".
async function restartedStatus(installedAt) {
  try {
    const status = await readAnswer(await fetch('/api/status', { signal: AbortSignal.timeout(RESTART_POLL_MS) }));
    return status.uptime_s * 1000 < Date.now() - installedAt ? status : null;
  } catch (error) {
    return null;
  }
}

async function waitForRestart(installedAt) {
  while (Date.now() - installedAt < RESTART_WAIT_MS) {
    await pause(RESTART_POLL_MS);
    const status = await restartedStatus(installedAt);
    if (status) return status;
  }
  return null;
}

function showRestartResult(status) {
  if (!status) return showFirmwareMessage('The device is not back after a minute. Reload the page to check.', true);
  showFirmwareMessage('Restart done, running firmware ' + status.firmware + '.', false);
}

async function uploadFirmware() {
  const file = byId('firmwareFile').files[0];
  if (!file) return showFirmwareMessage('Pick a firmware .bin file first.', true);
  byId('firmwareButton').disabled = true;
  showFirmwareMessage('Uploading 0%, do not power off...', false);
  try {
    await readAnswer(await sendFirmware(file));
    showFirmwareMessage('Installed, restarting...', false);
    showRestartResult(await waitForRestart(Date.now()));
  } catch (error) {
    showFirmwareMessage('Update failed: ' + error.message, true);
  } finally {
    byId('firmwareButton').disabled = false;
  }
}

// Also for a new firmware that runs but misbehaves: one that crashes or hangs goes back by itself.
async function goBackToPreviousFirmware() {
  if (!confirm('Go back to the previous firmware? The device restarts.')) return;
  byId('previousFirmwareButton').disabled = true;
  try {
    await sendJson('/api/firmware/previous', {});
    showFirmwareMessage('Going back, restarting...', false);
    showRestartResult(await waitForRestart(Date.now()));
  } catch (error) {
    showFirmwareMessage('Could not go back: ' + error.message, true);
  } finally {
    byId('previousFirmwareButton').disabled = false;
  }
}

function saveFile(name, text) {
  const url = URL.createObjectURL(new Blob([text], { type: 'application/json' }));
  const link = document.createElement('a');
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
    const settings = await getJson('/api/backup');
    saveFile(settings.hostname + '-settings.json', JSON.stringify(settings, null, 2));
    showMessage('backupMessage', 'Downloaded.', false);
  } catch (error) {
    showMessage('backupMessage', 'Download failed: ' + error.message, true);
  }
}

async function readSettingsFile(file) {
  const settings = parseJsonOrNull(await file.text());
  if (settings === null || typeof settings !== 'object' || Array.isArray(settings)) throw new Error('this is not a settings file');
  return settings;
}

// A file from /api/backup sets its WiFi password. An older file has only "password_set", which
// the device ignores, so the saved password stays.
async function restoreSettings() {
  const file = byId('restoreFile').files[0];
  if (!file) return showMessage('backupMessage', 'Pick a settings .json file first.', true);
  try {
    const answer = await sendJson('/api/config', await readSettingsFile(file));
    showMessage('backupMessage', answer.restarting ? 'Restored. The device restarts now.' : 'Restored.', false);
    if (answer.restarting) return;
    loadSettings();
    loadControl();
  } catch (error) {
    showMessage('backupMessage', 'Restore failed: ' + error.message, true);
  }
}
