// Until the settings load, no printer is saved.
const NO_SAVED_PRINTER = { host: '', port: 7125 };

// The saved printer: Close puts it back in the form.
function savedMoonraker() {
  const saved = byId('printerFields').dataset.saved;
  return saved ? JSON.parse(saved) : NO_SAVED_PRINTER;
}

function keepSavedMoonraker(moonraker) {
  byId('printerFields').dataset.saved = JSON.stringify(moonraker);
}

// Change was pressed or the form typed in: it stays open even while connected.
function isEditingPrinter() {
  return byId('printerFields').dataset.editing === 'true';
}

function setEditingPrinter(editing) {
  byId('printerFields').dataset.editing = String(editing);
}

function printerAddress(moonraker) {
  return moonraker.host ? moonraker.host + ':' + moonraker.port : '';
}

// Counts printer saves: a status read sent before a save is about the old printer.
function printerSaveCount() {
  return countOf(byId('printerFields'), 'saves');
}

// The saved printer, "host:port", shown once the device reads it.
function savedPrinterAddress() {
  return printerAddress(savedMoonraker());
}

function printerLabel(printer) {
  const address = savedPrinterAddress();
  if (!printer.name) return address;
  return address ? printer.name + ' (' + address + ')' : printer.name;
}

// The printer read is about the saved address, so the summary needs it loaded.
function showPrinterPart(printer) {
  const onHomeWifi = isOnHomeWifi();
  const canCollapse = onHomeWifi && printer.connected && savedPrinterAddress() !== '';
  const collapsed = canCollapse && !isEditingPrinter();
  byId('printerOffNote').hidden = onHomeWifi;
  byId('printerSummary').hidden = !collapsed;
  byId('printerFields').hidden = !onHomeWifi || collapsed;
  byId('closePrinterButton').hidden = !canCollapse;
  byId('printerSummaryText').textContent = 'Connected to ' + printerLabel(printer);
}

function changePrinter() {
  setEditingPrinter(true);
  byId('printerSummary').hidden = true;
  byId('printerFields').hidden = false;
}

// A picked printer filled the sensor lists with its sensors, so they are read again.
function closePrinter() {
  setEditingPrinter(false);
  const saved = savedMoonraker();
  const picked = byId('host').value !== saved.host || byId('port').value !== String(saved.port);
  fillPrinter(saved);
  byId('printerSummary').hidden = false;
  byId('printerFields').hidden = true;
  if (picked) scanSensors();
}

function startEditingPrinter() {
  setEditingPrinter(true);
}

function fillPrinter(moonraker) {
  byId('host').value = moonraker.host;
  byId('port').value = moonraker.port;
}

function pickPrinter(printer) {
  byId('host').value = printer.host;
  byId('port').value = printer.port;
  showMessage('printersMessage', 'Filled in ' + printer.name + '. Press Save printer to keep it.', false);
  scanSensors();
}

function printerButton(printer) {
  return foundButton(printer.name, printer.model, printer.host + ':' + printer.port, () => pickPrinter(printer));
}

// The device searches for about 6 seconds and answers nothing else meanwhile.
async function findPrinters() {
  const button = byId('findPrintersButton');
  button.disabled = true;
  showFound('printers', []);
  showMessage('printersMessage', 'Searching the network, about 6 seconds...', false);
  try {
    const printers = (await getJson('/api/printers')).printers;
    showFound('printers', printers.map(printerButton));
    showMessage('printersMessage', printers.length ? 'Pick one to fill the address.' : 'No printers found.', false);
  } catch (error) {
    showMessage('printersMessage', 'Search failed: ' + error.message, true);
  } finally {
    button.disabled = false;
  }
}

async function savePrinter() {
  try {
    const moonraker = { host: byId('host').value, port: readNumber(byId('port'), 'Moonraker port') };
    await sendJson('/api/config', { moonraker });
    keepSavedMoonraker(moonraker);
    countUp(byId('printerFields'), 'saves');
    setEditingPrinter(false);
    showMessage('printerSavedMessage', 'Saved.', false);
    scanSensors({ fillTemplate: true });
  } catch (error) {
    showMessage('printerSavedMessage', error.message, true);
  }
}
