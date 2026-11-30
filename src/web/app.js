// Loaded last: the other files only declare, this one starts the page.

function showSettings(settings) {
  keepSavedWifi(settings.wifi);
  keepSavedHostname(settings.hostname);
  keepSavedMoonraker(settings.moonraker);
  keepSavedAccessPoint(settings.access_point);
  keepSavedMqtt(settings.mqtt);
  fillWifi(settings.wifi);
  fillHostname(settings.hostname);
  showHostnameForm(false);
  fillPrinter(settings.moonraker);
  fillAccessPoint(settings.access_point);
  showAccessPointForm(false);
  fillMqtt(settings.mqtt);
  showMqttForm(false);
  byId('mode').value = settings.cooling.mode;
  byId('manualPercent').value = settings.cooling.manual_percent;
  byId('autoStartPercent').value = settings.cooling.auto_start_percent;
  fillHotChamber(settings.cooling.hot_chamber);
  showSensors(settings.cooling.sensors);
  showFans(settings.fans);
  byId('boardLed').value = settings.board_led;
}

async function loadSettings() {
  try {
    keepFanPins((await getJson('/api/board')).fan_pins);
    showSettings(await getJson('/api/config'));
  } catch (error) {
    return showMessage('loadMessage', 'Could not load the settings, reload the page: ' + error.message, true);
  }
  scanSensors();
}

async function start() {
  fillModes(byId('controlMode'));
  fillModes(byId('mode'));
  wireTabs();
  wireThemeButton();
  byId('connectButton').onclick = connectWifi;
  byId('changeWifiButton').onclick = changeWifi;
  byId('changePrinterButton').onclick = changePrinter;
  byId('closeWifiButton').onclick = closeWifi;
  byId('closePrinterButton').onclick = closePrinter;
  byId('changeAccessPointButton').onclick = changeAccessPoint;
  byId('closeAccessPointButton').onclick = closeAccessPoint;
  byId('changeHostnameButton').onclick = changeHostname;
  byId('closeHostnameButton').onclick = closeHostname;
  byId('saveHostnameButton').onclick = saveHostname;
  // Typing keeps a form open: a link coming back must not fold it away mid-edit.
  byId('wifiFields').oninput = startEditingWifi;
  byId('printerFields').oninput = startEditingPrinter;
  byId('showPasswordButton').onclick = togglePassword;
  byId('showAccessPointPasswordButton').onclick = togglePassword;
  byId('saveAccessPointButton').onclick = saveAccessPoint;
  byId('changeMqttButton').onclick = changeMqtt;
  byId('closeMqttButton').onclick = closeMqtt;
  byId('showMqttPasswordButton').onclick = togglePassword;
  byId('saveMqttButton').onclick = saveMqtt;
  byId('testMqttButton').onclick = testMqtt;
  byId('disconnectMqttButton').onclick = disconnectMqtt;
  byId('staticIp').onchange = toggleStaticIp;
  byId('savePrinterButton').onclick = savePrinter;
  byId('fansSection').onchange = saveFanChange;
  byId('findNetworksButton').onclick = findNetworks;
  byId('findPrintersButton').onclick = findPrinters;
  byId('addSensorButton').onclick = addSensor;
  byId('useSuggestedButton').onclick = useSuggestedSensors;
  byId('addFanButton').onclick = addFan;
  byId('boardLed').onchange = refreshAddFanButton;
  byId('host').onchange = scanSensors;
  byId('port').onchange = scanSensors;
  byId('downloadButton').onclick = downloadSettings;
  byId('restoreButton').onclick = restoreSettings;
  byId('firmwareButton').onclick = uploadFirmware;
  byId('previousFirmwareButton').onclick = goBackToPreviousFirmware;
  // Settings first: the printer summary needs the saved address.
  await loadSettings();
  await refreshStatusForever();
  await loadControl();
}

start();
