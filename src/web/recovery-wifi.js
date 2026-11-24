// WPA2 takes 8 to 63 printable ASCII characters.
const RECOVERY_PASSWORD = /^[ -~]{8,63}$/;

// The saved recovery WiFi: Close puts it back in the form. Empty until the settings load.
function savedAccessPoint() {
  const fields = byId('accessPointFields');
  return { ssid: fields.dataset.savedSsid || '', always_on: fields.dataset.savedAlwaysOn === 'true' };
}

function keepSavedAccessPoint(accessPoint) {
  const fields = byId('accessPointFields');
  fields.dataset.savedSsid = accessPoint.ssid;
  fields.dataset.savedAlwaysOn = String(accessPoint.always_on);
}

// The recovery WiFi name made from the MAC, used when no name is saved. The name field shows it
// as its placeholder; until the first status, that is the one in index.html.
function defaultAccessPointName() {
  return byId('accessPointSsid').placeholder;
}

function showAccessPointForm(open) {
  byId('accessPointSummary').hidden = open;
  byId('accessPointFields').hidden = !open;
  byId('changeAccessPointButton').setAttribute('aria-expanded', String(open));
}

// The focused button is hidden by the switch, so focus moves to what replaced it.
function changeAccessPoint() {
  showMessage('accessPointMessage', '', false);
  showAccessPointForm(true);
  byId('accessPointSsid').focus();
  loadAccessPointPassword();
}

// /api/config leaves the recovery password out, the backup has it. A password typed before the
// answer arrives is kept. An answer arriving after the form was filled again is stale.
async function loadAccessPointPassword() {
  const field = byId('accessPointPassword');
  const load = countUp(field, 'passwordLoads');
  try {
    const settings = await getJson('/api/backup');
    if (isStalePasswordLoad(load)) return;
    field.dataset.savedPassword = settings.access_point.password;
    if (!field.value) field.value = settings.access_point.password;
  } catch (error) {
    if (isStalePasswordLoad(load)) return;
    showMessage('accessPointMessage', 'Could not load the saved password: ' + error.message, true);
  }
}

function isStalePasswordLoad(load) {
  return countOf(byId('accessPointPassword'), 'passwordLoads') !== load;
}

// Typed changes are dropped: a later Save must not send them.
function closeAccessPoint() {
  fillAccessPoint(savedAccessPoint());
  showAccessPointForm(false);
  showMessage('accessPointMessage', '', false);
  byId('changeAccessPointButton').focus();
}

function fillAccessPoint(accessPoint) {
  byId('accessPointSsid').value = accessPoint.ssid;
  byId('accessPointAlwaysOn').checked = accessPoint.always_on;
  const passwordField = byId('accessPointPassword');
  passwordField.value = '';
  delete passwordField.dataset.savedPassword;
  countUp(passwordField, 'passwordLoads');
  hidePassword('showAccessPointPasswordButton');
  showAccessPointSummary();
}

function showDefaultAccessPointName(accessPoint) {
  byId('accessPointSsid').placeholder = accessPoint.default_ssid;
  showAccessPointSummary();
}

function showAccessPointSummary() {
  const saved = savedAccessPoint();
  const alwaysOn = saved.always_on ? ', on all the time' : '';
  byId('accessPointSummaryText').textContent = 'Name: ' + (saved.ssid || defaultAccessPointName()) + alwaysOn;
}

// An empty or unchanged password field keeps the saved password. The device counts the name in
// UTF-8 bytes.
function readAccessPoint() {
  const accessPoint = { ssid: byId('accessPointSsid').value.trim(), always_on: byId('accessPointAlwaysOn').checked };
  if (new TextEncoder().encode(accessPoint.ssid).length > 32) throw new Error('Recovery WiFi name is too long: at most 32 bytes, fewer with accents or symbols');
  const passwordField = byId('accessPointPassword');
  const password = passwordField.value;
  if (!password || password === passwordField.dataset.savedPassword) return accessPoint;
  if (!RECOVERY_PASSWORD.test(password)) throw new Error('Recovery WiFi password must be 8 to 63 characters: English letters, digits, spaces or symbols, no accents');
  accessPoint.password = password;
  return accessPoint;
}

function accessPointSavedText(accessPoint, restarting) {
  if (!restarting) return 'Already saved.';
  const name = accessPoint.ssid || defaultAccessPointName();
  const password = accessPoint.password ? ' with the new password' : '';
  const alwaysOn = accessPoint.always_on ? ', on all the time' : ', on only when the home WiFi is lost';
  return 'Saved. The device restarts now. From now on, the recovery WiFi is ' + name + password + alwaysOn + '.';
}

// The first save restarts the device: a second click would fail and hide that the save worked.
// Close waits too, so an error shows next to the typed values.
async function saveAccessPoint() {
  const buttons = [byId('saveAccessPointButton'), byId('closeAccessPointButton')];
  for (const button of buttons) button.disabled = true;
  try {
    const accessPoint = readAccessPoint();
    const answer = await sendJson('/api/config', { access_point: accessPoint });
    keepSavedAccessPoint(accessPoint);
    fillAccessPoint(accessPoint);
    showAccessPointForm(false);
    showMessage('accessPointMessage', accessPointSavedText(accessPoint, answer.restarting), false);
    byId('changeAccessPointButton').focus();
  } catch (error) {
    showMessage('accessPointMessage', error.message, true);
  } finally {
    for (const button of buttons) button.disabled = false;
  }
}
