// WPA2 takes 8 to 63 printable ASCII characters.
const RECOVERY_PASSWORD = /^[ -~]{8,63}$/;

// The saved recovery WiFi: Close puts it back in the form. Empty until the settings load.
function savedAccessPoint() {
  return { ssid: byId('accessPointFields').dataset.savedSsid || '' };
}

function keepSavedAccessPoint(accessPoint) {
  byId('accessPointFields').dataset.savedSsid = accessPoint.ssid;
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
  byId('accessPointPassword').value = '';
  hidePassword('showAccessPointPasswordButton');
  showAccessPointSummary();
}

function showDefaultAccessPointName(accessPoint) {
  byId('accessPointSsid').placeholder = accessPoint.default_ssid;
  showAccessPointSummary();
}

function showAccessPointSummary() {
  byId('accessPointSummaryText').textContent = 'Name: ' + (savedAccessPoint().ssid || defaultAccessPointName());
}

// An empty password field keeps the saved password. The device counts the name in UTF-8 bytes.
function readAccessPoint() {
  const accessPoint = { ssid: byId('accessPointSsid').value.trim() };
  if (new TextEncoder().encode(accessPoint.ssid).length > 32) throw new Error('Recovery WiFi name is too long: at most 32 bytes, fewer with accents or symbols');
  const password = byId('accessPointPassword').value;
  if (!password) return accessPoint;
  if (!RECOVERY_PASSWORD.test(password)) throw new Error('Recovery WiFi password must be 8 to 63 characters: English letters, digits, spaces or symbols, no accents');
  accessPoint.password = password;
  return accessPoint;
}

function accessPointSavedText(accessPoint, restarting) {
  if (!restarting) return 'Already saved.';
  const name = accessPoint.ssid || defaultAccessPointName();
  const password = accessPoint.password ? ' with the new password' : '';
  return 'Saved. The device restarts now. From now on, the recovery WiFi is ' + name + password + '.';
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
