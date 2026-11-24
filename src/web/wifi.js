// Until the settings load, no WiFi is saved.
const NO_SAVED_WIFI = { ssid: '', static_ip: null };
// The subnet mask most home networks use, filled in when Static IP is ticked.
const USUAL_SUBNET = '255.255.255.0';

// The saved home WiFi: Close puts it back in the form. A new WiFi name needs its password typed.
function savedWifi() {
  const saved = byId('wifiFields').dataset.saved;
  return saved ? JSON.parse(saved) : NO_SAVED_WIFI;
}

function keepSavedWifi(wifi) {
  byId('wifiFields').dataset.saved = JSON.stringify(wifi);
}

// Change was pressed or the form typed in: it stays open even while connected.
function isEditingWifi() {
  return byId('wifiFields').dataset.editing === 'true';
}

function setEditingWifi(editing) {
  byId('wifiFields').dataset.editing = String(editing);
}

function showWifiPart(station) {
  const collapsed = station.connected && !isEditingWifi();
  byId('wifiSummary').hidden = !collapsed;
  byId('wifiFields').hidden = collapsed;
  byId('closeWifiButton').hidden = !station.connected;
  byId('wifiSummaryText').textContent = 'Connected to ' + station.ssid + ', IP ' + station.ip;
}

function changeWifi() {
  setEditingWifi(true);
  byId('wifiSummary').hidden = true;
  byId('wifiFields').hidden = false;
}

// Close shows only while the summary fits the status, so it folds at once. Typed changes are
// dropped: a later Connect or Save must not send them.
function closeWifi() {
  setEditingWifi(false);
  fillWifi(savedWifi());
  byId('wifiSummary').hidden = false;
  byId('wifiFields').hidden = true;
}

function startEditingWifi() {
  setEditingWifi(true);
}

function pickNetwork(network) {
  byId('ssid').value = network.ssid;
  byId('openNetwork').checked = network.open;
  const next = network.open ? 'Press Connect to join it.' : 'Type its password, then press Connect.';
  showMessage('networksMessage', 'Filled in ' + network.ssid + '. ' + next, false);
}

function networkButton(network) {
  return foundButton(network.ssid, network.open ? 'open' : '', network.rssi + ' dBm', () => pickNetwork(network));
}

// The device listens for about 4 seconds and answers nothing else meanwhile.
async function findNetworks() {
  const button = byId('findNetworksButton');
  button.disabled = true;
  showFound('networks', []);
  showMessage('networksMessage', 'Listening for networks, about 4 seconds...', false);
  try {
    const networks = (await getJson('/api/wifi/networks')).networks;
    showFound('networks', networks.map(networkButton));
    showMessage('networksMessage', networks.length ? 'Pick one to fill the name.' : 'No networks found.', false);
  } catch (error) {
    showMessage('networksMessage', 'Search failed: ' + error.message, true);
  } finally {
    button.disabled = false;
  }
}

function showStaticIp(staticIp) {
  byId('staticIp').checked = staticIp !== null;
  byId('staticIpFields').hidden = staticIp === null;
  byId('staticIpAddress').value = staticIp ? staticIp.ip : '';
  byId('staticIpGateway').value = staticIp ? staticIp.gateway : '';
  byId('staticIpSubnet').value = staticIp ? staticIp.subnet : '';
  byId('staticIpDns').value = staticIp ? staticIp.dns : '';
}

function toggleStaticIp() {
  const on = byId('staticIp').checked;
  byId('staticIpFields').hidden = !on;
  if (on && !byId('staticIpSubnet').value) byId('staticIpSubnet').value = USUAL_SUBNET;
}

function fillWifi(wifi) {
  byId('ssid').value = wifi.ssid;
  byId('password').value = '';
  hidePassword('showPasswordButton');
  byId('openNetwork').checked = false;
  showStaticIp(wifi.static_ip);
}

// An empty password keeps the saved one, which only fits the saved network.
function readWifi() {
  const ssid = byId('ssid').value;
  const password = byId('password').value;
  const open = byId('openNetwork').checked;
  if (!ssid) throw new Error('Type or pick a WiFi name');
  if (ssid !== savedWifi().ssid && !password && !open) throw new Error('Type the password of ' + ssid + ', or tick Open network');
  const wifi = { ssid, static_ip: readStaticIp() };
  if (password) wifi.password = password;
  if (open) wifi.password = '';
  return { wifi };
}

// Unticked is null, which is DHCP. The device checks the addresses.
function readStaticIp() {
  if (!byId('staticIp').checked) return null;
  return {
    ip: byId('staticIpAddress').value.trim(),
    gateway: byId('staticIpGateway').value.trim(),
    subnet: byId('staticIpSubnet').value.trim(),
    dns: byId('staticIpDns').value.trim(),
  };
}

// The name is empty only when the settings did not load.
function joiningText(ssid, hostname) {
  const address = hostname ? ' On that WiFi, open http://' + hostname + '.local/.' : '';
  return 'Saved. The device restarts and joins ' + ssid + '.' + address + ' If it cannot join, its recovery network comes back in about 20 seconds.';
}

// Saving the same WiFi again restarts nothing, so the device joins on its own retry, which waits
// until nobody is on the recovery network.
function unchangedWifiText() {
  if (isOnHomeWifi()) return 'The device is already on this WiFi.';
  return 'This WiFi is already saved. Leave the recovery network: the device tries again 30 seconds later.';
}

async function connectWifi() {
  try {
    const settings = readWifi();
    const answer = await sendJson('/api/config', settings);
    setEditingWifi(answer.restarting);
    showMessage('wifiMessage', answer.restarting ? joiningText(settings.wifi.ssid, savedHostname()) : unchangedWifiText(), false);
  } catch (error) {
    showMessage('wifiMessage', error.message, true);
  }
}
