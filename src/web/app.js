// Loaded last: the other files only declare, this one starts the page.

function showSettings(settings) {
  savedWifi = { wifi: settings.wifi, hostname: settings.hostname };
  savedMoonraker = settings.moonraker;
  savedPrinter = printerAddress(settings.moonraker);
  savedAccessPoint = settings.access_point;
  fillWifi(savedWifi);
  fillPrinter(savedMoonraker);
  fillAccessPoint(savedAccessPoint);
  showAccessPointForm(false);
  byId("mode").value = settings.cooling.mode;
  byId("manualPercent").value = settings.cooling.manual_percent;
  byId("heaterPercent").value = settings.cooling.heater_percent;
  byId("minimumPercent").value = settings.cooling.minimum_running_percent;
  showSensors(settings.cooling.sensors);
  showFans(settings.fans);
}

async function loadSettings() {
  try {
    showSettings(await getJson("/api/config"));
  } catch (error) {
    return showMessage("loadMessage", "Could not load the settings, reload the page: " + error.message, true);
  }
  scanSensors();
}

async function start() {
  fillModes(byId("controlMode"));
  fillModes(byId("mode"));
  wireTabs();
  byId("controlButton").onclick = applyControl;
  byId("connectButton").onclick = connectWifi;
  byId("changeWifiButton").onclick = changeWifi;
  byId("changePrinterButton").onclick = changePrinter;
  byId("closeWifiButton").onclick = closeWifi;
  byId("closePrinterButton").onclick = closePrinter;
  byId("changeAccessPointButton").onclick = changeAccessPoint;
  byId("closeAccessPointButton").onclick = closeAccessPoint;
  // Typing keeps a form open: a link coming back must not fold it away mid-edit.
  byId("wifiFields").oninput = startEditingWifi;
  byId("printerFields").oninput = startEditingPrinter;
  byId("showPasswordButton").onclick = togglePassword;
  byId("showAccessPointPasswordButton").onclick = togglePassword;
  byId("saveAccessPointButton").onclick = saveAccessPoint;
  byId("staticIp").onchange = toggleStaticIp;
  byId("savePrinterButton").onclick = savePrinter;
  byId("saveFansButton").onclick = saveFans;
  byId("findNetworksButton").onclick = findNetworks;
  byId("findPrintersButton").onclick = findPrinters;
  byId("addSensorButton").onclick = addSensor;
  byId("useSuggestedButton").onclick = useSuggestedSensors;
  byId("addFanButton").onclick = addFan;
  byId("host").onchange = scanSensors;
  byId("port").onchange = scanSensors;
  byId("downloadButton").onclick = downloadSettings;
  byId("restoreButton").onclick = restoreSettings;
  byId("firmwareButton").onclick = uploadFirmware;
  // Settings first: the printer summary needs the saved address.
  await loadSettings();
  await refreshStatusForever();
  await loadControl();
}

start();
