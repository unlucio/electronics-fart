const MAX_SENSORS = 4;
const NEW_SENSOR = { name: "", start_celsius: 50, full_celsius: 80 };
// The sensors of the printer in the Moonraker fields, read by scanSensors().
let availableSensors = [];
// The sensors the device proposes for that printer, with their curves.
let suggestedSensors = [];
// Only the latest sensor read may fill the lists: the address can change while one runs.
let sensorScanCount = 0;

// A saved sensor the printer did not list stays offered, so a failed read never drops it.
function sensorSelect(selectedName, label) {
  const select = document.createElement("select");
  select.setAttribute("aria-label", label);
  select.add(new Option("(pick a sensor)", ""));
  const names = availableSensors.includes(selectedName) || !selectedName ? availableSensors : [selectedName, ...availableSensors];
  for (const name of names) select.add(new Option(name, name));
  select.value = selectedName;
  return select;
}

function numberInput(value, label) {
  const input = document.createElement("input");
  input.type = "number";
  input.step = "0.5";
  input.value = value;
  input.setAttribute("aria-label", label);
  return input;
}

function sensorRows() {
  return Array.from(byId("sensors").rows).slice(1).map(row => row.querySelectorAll("select, input"));
}

// What is typed now, so a row added or removed keeps the other rows as they are.
function sensorRowValues() {
  return sensorRows().map(([select, start, full]) => ({ name: select.value, start_celsius: start.value, full_celsius: full.value }));
}

function showSensors(sensors) {
  const table = byId("sensors");
  table.replaceChildren();
  byId("addSensorButton").disabled = sensors.length >= MAX_SENSORS;
  if (sensors.length === 0) return;
  tableHeader(table, ["Sensor", "Start C", "Full C", ""]);
  sensors.forEach((sensor, index) => {
    const name = "Sensor " + (index + 1);
    const row = table.insertRow();
    row.insertCell().append(sensorSelect(sensor.name, name));
    row.insertCell().append(numberInput(sensor.start_celsius, name + " start C"));
    row.insertCell().append(numberInput(sensor.full_celsius, name + " full C"));
    actionCell(row, removeButton("Remove " + name.toLowerCase(), true, () => removeSensor(index)));
  });
}

function addSensor() {
  const sensors = sensorRowValues();
  if (sensors.length >= MAX_SENSORS) return;
  showSensors([...sensors, NEW_SENSOR]);
}

function removeSensor(index) {
  showSensors(sensorRowValues().filter((sensor, position) => position !== index));
}

function readSensors() {
  return sensorRows().map(([select, start, full], index) => {
    if (!select.value) throw new Error("Sensor " + (index + 1) + ": pick a sensor or remove the row");
    return { name: select.value, start_celsius: readNumber(start, select.value + " start"), full_celsius: readNumber(full, select.value + " full") };
  });
}

function sensorsPath(host, port) {
  return "/api/printers/sensors?host=" + encodeURIComponent(host) + "&port=" + encodeURIComponent(port);
}

function sensorsFoundText(names, suggested) {
  if (names.length === 0) return "The printer lists no temperature sensors.";
  return names.length + " sensors found on the printer, " + suggested.length + " suggested.";
}

function showSuggestedSensors(suggested) {
  suggestedSensors = suggested;
  byId("useSuggestedButton").disabled = suggested.length === 0;
}

// Fills the rows only: nothing is kept until Save fans.
function useSuggestedSensors() {
  showSensors(suggestedSensors);
  showSensorsMessage("Filled in the suggested sensors. Press Save fans to keep them.", false);
}

// Shown next to the sensors and next to the printer address: on a phone only one tab shows.
function showSensorsMessage(text, isError) {
  showMessage("sensorsMessage", text, isError);
  showMessage("printerSensorsMessage", text, isError);
}

// No printer offers no sensors: a list left from another printer would be picked by mistake.
function forgetSensors(reason) {
  sensorScanCount++;
  availableSensors = [];
  showSuggestedSensors([]);
  showSensors(sensorRowValues());
  showSensorsMessage(reason, false);
}

// The device reads the printer for up to about 10 seconds (about 35 for a name that does not
// resolve) and answers nothing else meanwhile.
async function scanSensors() {
  const host = byId("host").value;
  if (!onHomeWifi) return forgetSensors("Connect the device to your WiFi to list the printer's sensors.");
  if (!host) return forgetSensors("Set the printer address to list its sensors.");
  const scan = ++sensorScanCount;
  showSensorsMessage("Reading the sensors of " + host + "...", false);
  let answer = { sensors: [], suggested: [] };
  let failure = null;
  try {
    answer = await getJson(sensorsPath(host, byId("port").value));
  } catch (error) {
    failure = error;
  }
  if (scan !== sensorScanCount) return;
  availableSensors = answer.sensors;
  showSuggestedSensors(answer.suggested);
  showSensors(sensorRowValues());
  if (failure) return showSensorsMessage("Could not read the printer's sensors: " + failure.message, true);
  showSensorsMessage(sensorsFoundText(answer.sensors, answer.suggested), false);
}
