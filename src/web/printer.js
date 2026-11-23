// The saved printer: Close puts it back in the form.
let savedMoonraker = { host: "", port: 7125 };
// The saved printer, "host:port", shown once the device reads it.
let savedPrinter = "";
// Change was pressed or the form typed in: it stays open even while connected.
let editingPrinter = false;
// Counts printer saves: a status read sent before a save is about the old printer.
let printerSaves = 0;

function printerLabel(printer) {
  if (!printer.name) return savedPrinter;
  return savedPrinter ? printer.name + " (" + savedPrinter + ")" : printer.name;
}

function printerAddress(moonraker) {
  return moonraker.host ? moonraker.host + ":" + moonraker.port : "";
}

// The printer read is about the saved address, so the summary needs it loaded.
function showPrinterPart(printer) {
  const canCollapse = onHomeWifi && printer.connected && savedPrinter !== "";
  const collapsed = canCollapse && !editingPrinter;
  byId("printerOffNote").hidden = onHomeWifi;
  byId("printerSummary").hidden = !collapsed;
  byId("printerFields").hidden = !onHomeWifi || collapsed;
  byId("closePrinterButton").hidden = !canCollapse;
  byId("printerSummaryText").textContent = "Connected to " + printerLabel(printer);
}

function changePrinter() {
  editingPrinter = true;
  byId("printerSummary").hidden = true;
  byId("printerFields").hidden = false;
}

// A picked printer filled the sensor lists with its sensors, so they are read again.
function closePrinter() {
  editingPrinter = false;
  const picked = byId("host").value !== savedMoonraker.host || byId("port").value !== String(savedMoonraker.port);
  fillPrinter(savedMoonraker);
  byId("printerSummary").hidden = false;
  byId("printerFields").hidden = true;
  if (picked) scanSensors();
}

function startEditingPrinter() { editingPrinter = true; }

function fillPrinter(moonraker) {
  byId("host").value = moonraker.host;
  byId("port").value = moonraker.port;
}

function pickPrinter(printer) {
  byId("host").value = printer.host;
  byId("port").value = printer.port;
  showMessage("printersMessage", "Filled in " + printer.name + ". Press Save printer to keep it.", false);
  scanSensors();
}

function printerButton(printer) {
  return foundButton(printer.name, printer.model, printer.host + ":" + printer.port, () => pickPrinter(printer));
}

// The device searches for about 6 seconds and answers nothing else meanwhile.
async function findPrinters() {
  const button = byId("findPrintersButton");
  button.disabled = true;
  showFound("printers", []);
  showMessage("printersMessage", "Searching the network, about 6 seconds...", false);
  try {
    const printers = (await getJson("/api/printers")).printers;
    showFound("printers", printers.map(printerButton));
    showMessage("printersMessage", printers.length ? "Pick one to fill the address." : "No printers found.", false);
  } catch (error) {
    showMessage("printersMessage", "Search failed: " + error.message, true);
  } finally {
    button.disabled = false;
  }
}

async function savePrinter() {
  try {
    const moonraker = { host: byId("host").value, port: readNumber(byId("port"), "Moonraker port") };
    await sendJson("/api/config", { moonraker });
    savedMoonraker = moonraker;
    savedPrinter = printerAddress(moonraker);
    printerSaves += 1;
    editingPrinter = false;
    showMessage("printerSavedMessage", "Saved.", false);
  } catch (error) {
    showMessage("printerSavedMessage", error.message, true);
  }
}
