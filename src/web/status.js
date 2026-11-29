// The device is on the home WiFi, so a printer can be reached. Kept on the page by showHomeWifi().
function isOnHomeWifi() {
  return document.body.dataset.homeWifi === 'true';
}

function fanReading(fan) {
  if (fan.rpm === null) return 'no tach';
  if (fan.stalled) return fan.rpm + ' rpm: not spinning properly, check it (stuck, or a wire disconnected)';
  return fan.rpm + ' rpm';
}

function mqttReading(mqtt) {
  if (!mqtt.on) return 'off';
  return mqtt.connected ? 'connected' : 'not connected: ' + mqtt.error;
}

function signalText(rssi) {
  return rssi === null ? '' : ' (' + rssi + ' dBm)';
}

function homeWifiFailure(station) {
  const lastTry = station.last_try ? ', last try: ' + station.last_try : '';
  return 'not connected' + lastTry + signalText(station.rssi);
}

function statusRows(status, hostname) {
  const printer = status.printer;
  const station = status.wifi.station;
  const accessPoint = status.wifi.access_point;
  const rows = [
    ['Fan speed', status.duty_percent + '% (' + status.reason + ')'],
    ['Mode', status.mode + (status.mode === 'manual' ? ' ' + status.manual_percent + '%' : '')],
  ];
  for (const fan of status.fans) rows.push(['Fan ' + fan.id, fanReading(fan)]);
  rows.push(['Printer', printer.connected ? 'connected to ' + printerLabel(printer) : 'not connected ' + printer.error]);
  rows.push(['Heaters on', printer.active_heaters.join(', ') || 'none']);
  for (const sensor of printer.sensors) rows.push([sensor.name, sensor.celsius === null ? 'no reading' : sensor.celsius.toFixed(1) + ' C']);
  rows.push(['Home WiFi', station.connected ? station.ssid + ' ' + station.ip + signalText(station.rssi) : homeWifiFailure(station)]);
  // Empty until the settings load: the status answer does not carry the name.
  if (hostname) rows.push(['Device name', hostname + '.local']);
  if (accessPoint.on) rows.push(['Recovery WiFi', accessPoint.ssid + ' ' + accessPoint.ip]);
  rows.push(['MQTT', mqttReading(status.mqtt)]);
  rows.push(['Firmware', status.firmware]);
  return rows;
}

// The printer part only makes sense once the device is on a network with the printer.
function showHomeWifi(connected) {
  if (connected === isOnHomeWifi()) return;
  document.body.dataset.homeWifi = String(connected);
  scanSensors();
}

function showStatus(status, isAboutSavedPrinter) {
  showHomeWifi(status.wifi.station.connected);
  showWifiPart(status.wifi.station);
  showDefaultAccessPointName(status.wifi.access_point);
  if (isAboutSavedPrinter) showPrinterPart(status.printer);
  const table = byId('status');
  table.replaceChildren();
  for (const [name, value] of statusRows(status, savedHostname())) {
    const row = table.insertRow();
    row.insertCell().textContent = name;
    row.insertCell().textContent = value;
  }
}

async function refreshStatus() {
  const savesBefore = printerSaveCount();
  try {
    const status = await getJson('/api/status');
    showStatus(status, savesBefore === printerSaveCount());
  } catch (error) {
    byId('status').textContent = 'Device not answering';
  }
}

// The next read waits for the last one: while a search holds the device, reads sent on a fixed
// beat would pile up and fill its queue.
async function refreshStatusForever() {
  await refreshStatus();
  setTimeout(refreshStatusForever, 2000);
}
