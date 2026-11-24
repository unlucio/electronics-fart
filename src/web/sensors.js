const MAX_SENSORS = 4;
const NEW_SENSOR = { name: '', start_celsius: 50, full_celsius: 80 };
const NO_SENSORS = { sensors: [], heaters: [], suggested: [] };

// The sensors of the printer in the Moonraker fields, read by scanSensors().
function availableSensors() {
  return JSON.parse(byId('sensors').dataset.available || '[]');
}

function keepAvailableSensors(names) {
  byId('sensors').dataset.available = JSON.stringify(names);
}

// The heaters of that printer, for the Hot Chamber heater.
function availableHeaters() {
  return JSON.parse(byId('sensors').dataset.heaters || '[]');
}

function keepAvailableHeaters(names) {
  byId('sensors').dataset.heaters = JSON.stringify(names);
}

// The sensors the device proposes for that printer, with their curves.
function suggestedSensors() {
  return JSON.parse(byId('useSuggestedButton').dataset.sensors || '[]');
}

// A saved sensor the printer did not list stays offered, so a failed read never drops it.
function sensorSelect(selectedName, label) {
  const select = document.createElement('select');
  select.setAttribute('aria-label', label);
  fillSensorOptions(select, selectedName);
  return select;
}

function fillSensorOptions(select, selectedName) {
  fillNameOptions(select, availableSensors(), selectedName, '(pick a sensor)');
}

function fillNameOptions(select, available, selectedName, emptyLabel) {
  select.replaceChildren(new Option(emptyLabel, ''));
  const names = available.includes(selectedName) || !selectedName ? available : [selectedName, ...available];
  for (const name of names) select.add(new Option(name, name));
  select.value = selectedName;
}

function numberInput(value, label) {
  const input = document.createElement('input');
  input.type = 'number';
  input.step = '0.5';
  input.value = value;
  input.setAttribute('aria-label', label);
  return input;
}

function sensorRows() {
  return Array.from(byId('sensors').rows)
    .slice(1)
    .map((row) => row.querySelectorAll('select, input'));
}

// What is typed now, so a row added or removed keeps the other rows as they are.
function sensorRowValues() {
  return sensorRows().map(([select, start, full]) => ({ name: select.value, start_celsius: start.value, full_celsius: full.value }));
}

function showSensors(sensors) {
  const table = byId('sensors');
  table.replaceChildren();
  byId('addSensorButton').disabled = sensors.length >= MAX_SENSORS;
  if (sensors.length === 0) return;
  tableHeader(table, ['Sensor', 'Start at (°C)', 'Full fart at (°C)', '']);
  sensors.forEach((sensor, index) => {
    const name = 'Sensor ' + (index + 1);
    const row = table.insertRow();
    row.insertCell().append(sensorSelect(sensor.name, name));
    row.insertCell().append(numberInput(sensor.start_celsius, name + ' start at (°C)'));
    row.insertCell().append(numberInput(sensor.full_celsius, name + ' full fart at (°C)'));
    actionCell(
      row,
      removeButton('Remove ' + name.toLowerCase(), true, () => removeSensor(index)),
    );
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
    if (!select.value) throw new Error('Sensor ' + (index + 1) + ': pick a sensor or remove the row');
    return { name: select.value, start_celsius: readNumber(start, select.value + ' start'), full_celsius: readNumber(full, select.value + ' full') };
  });
}

function sensorsPath(host, port) {
  return '/api/printers/sensors?host=' + encodeURIComponent(host) + '&port=' + encodeURIComponent(port);
}

function sensorsFoundText(names, suggested) {
  if (names.length === 0) return 'The printer lists no temperature sensors.';
  return names.length + ' sensors found on the printer, ' + suggested.length + ' suggested.';
}

function showSuggestedSensors(suggested) {
  byId('useSuggestedButton').dataset.sensors = JSON.stringify(suggested);
  byId('useSuggestedButton').disabled = suggested.length === 0;
}

// Fills the rows only: nothing is kept until Save fans.
function useSuggestedSensors() {
  showSensors(suggestedSensors());
  showSensorsMessage('Filled in the suggested sensors. Press Save fans to keep them.', false);
}

// Shown next to the sensors and next to the printer address: on a phone only one tab shows.
function showSensorsMessage(text, isError) {
  showMessage('sensorsMessage', text, isError);
  showMessage('printerSensorsMessage', text, isError);
}

// No printer offers no sensors: a list left from another printer would be picked by mistake.
function forgetSensors(reason) {
  startSensorScan();
  keepAvailableSensors([]);
  keepAvailableHeaters([]);
  showSuggestedSensors([]);
  showSensors(sensorRowValues());
  refreshChamberSensors();
  showSensorsMessage(reason, false);
}

// The device reads the printer for up to about 10 seconds (about 35 for a name that does not
// resolve) and answers nothing else meanwhile.
async function scanSensors() {
  const host = byId('host').value;
  const port = byId('port').value;
  if (!isOnHomeWifi()) return forgetSensors("Connect the device to your WiFi to list the printer's sensors.");
  if (!host) return forgetSensors('Set the printer address to list its sensors.');
  const scan = startSensorScan();
  showSensorsMessage('Reading the sensors of ' + host + '...', false);
  const { answer, failure } = await readPrinterSensors(host, port);
  if (!isLatestSensorScan(scan)) return;
  keepAvailableSensors(answer.sensors);
  keepAvailableHeaters(answer.heaters);
  showSuggestedSensors(answer.suggested);
  showSensors(sensorRowValues());
  refreshChamberSensors();
  if (failure) return showSensorsMessage("Could not read the printer's sensors: " + failure.message, true);
  if (answer.template && sensorRows().length === 0) return useTemplateSensors(answer.template);
  showSensorsMessage(sensorsFoundText(answer.sensors, answer.suggested), false);
}

// A known printer model: its sensors are the suggested ones. Only an empty list is filled.
function useTemplateSensors(templateName) {
  showSensors(suggestedSensors());
  showSensorsMessage(templateName + ' sensors filled in. Press Save fans to keep them.', false);
}

// A failed read still fills the lists: empty, next to the reason.
async function readPrinterSensors(host, port) {
  try {
    return { answer: await getJson(sensorsPath(host, port)), failure: null };
  } catch (error) {
    return { answer: NO_SENSORS, failure: error };
  }
}

// Only the latest sensor read may fill the lists: the address can change while one runs.
function startSensorScan() {
  return countUp(byId('sensors'), 'scans');
}

function isLatestSensorScan(scan) {
  return countOf(byId('sensors'), 'scans') === scan;
}
