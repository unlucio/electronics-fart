const MODES = ['off', 'manual', 'auto'];

// The pins the device accepts for a fan, from /api/board: they differ from board to board.
function fanPins() {
  return JSON.parse(byId('fans').dataset.pins || '[]');
}

function keepFanPins(pins) {
  byId('fans').dataset.pins = JSON.stringify(pins);
}

function fillModes(select) {
  for (const mode of MODES) select.add(new Option(mode, mode));
}

// A fan needs a PWM pin; "(none)" is only for a fan with no tach wire.
function pinSelect(selectedPin, label, allowNone) {
  const select = document.createElement('select');
  select.setAttribute('aria-label', label);
  if (allowNone) select.add(new Option('(none)', ''));
  for (const pin of fanPins()) select.add(new Option('GPIO' + pin, String(pin)));
  select.value = selectedPin === null || selectedPin === undefined ? '' : String(selectedPin);
  select.onchange = refreshAddFanButton;
  return select;
}

function fanOfRow(row) {
  const [pwm, tach] = row.querySelectorAll('select');
  return { pwm_pin: Number(pwm.value), tach_pin: tach.value ? Number(tach.value) : null };
}

function fanRowValues() {
  return Array.from(byId('fans').rows).slice(1).map(fanOfRow);
}

// A pin picked or freed by hand changes whether one is left for a new fan.
function refreshAddFanButton() {
  byId('addFanButton').disabled = firstFreePin(fanRowValues()) === undefined;
}

function showFans(fans) {
  const table = byId('fans');
  table.replaceChildren();
  tableHeader(table, ['Fan', 'PWM pin', 'Tach pin', '']);
  fans.forEach((fan, index) => {
    const name = 'Fan ' + (index + 1);
    const row = table.insertRow();
    row.insertCell().textContent = name;
    row.insertCell().append(pinSelect(fan.pwm_pin, name + ' PWM pin', false));
    row.insertCell().append(pinSelect(fan.tach_pin, name + ' tach pin', true));
    actionCell(
      row,
      removeButton('Remove ' + name.toLowerCase(), fans.length > 1, () => removeFan(index)),
    );
  });
  refreshAddFanButton();
}

function pinsOfFan(fan) {
  return [fan.pwm_pin, fan.tach_pin];
}

// kBlueLedPin in device_config.h: the device refuses a fan on it while Board LED is blue.
const BLUE_LED_PIN = 8;

function ledPins() {
  return byId('boardLed').value === 'blue' ? [BLUE_LED_PIN] : [];
}

// Undefined when every pin is taken: each fan needs a PWM pin of its own.
function firstFreePin(fans) {
  const used = [...fans.flatMap(pinsOfFan), ...ledPins()];
  for (const pin of fanPins()) {
    if (!used.includes(pin)) return pin;
  }
  return undefined;
}

function addFan() {
  const fans = fanRowValues();
  const pwmPin = firstFreePin(fans);
  if (pwmPin === undefined) {
    showMessage('fansMessage', 'Every pin is in use: free one to add a fan.', true);
    return;
  }
  showFans([...fans, { pwm_pin: pwmPin, tach_pin: null }]);
  saveFans('fansMessage');
}

function removeFan(index) {
  const fans = fanRowValues();
  if (fans.length <= 1) return;
  showFans(fans.filter((fan, position) => position !== index));
  saveFans('fansMessage');
}

function readSavedSettings() {
  return {
    cooling: {
      mode: byId('mode').value,
      manual_percent: readNumber(byId('manualPercent'), 'Default Manual speed'),
      auto_start_percent: readNumber(byId('autoStartPercent'), 'Auto Starts speed'),
      hot_chamber: readHotChamber(),
    },
  };
}

function readFanList() {
  return { fans: fanRowValues(), board_led: byId('boardLed').value };
}

// Each panel sends only its own fields, so a mistake in one panel never blocks saving another.
const PANEL_FIELDS = {
  savedSettingsMessage: readSavedSettings,
  sensorsMessage: () => ({ cooling: { sensors: readSensors() } }),
  fansMessage: readFanList,
};

// The running mode is not kept over a power-off, so it has its own endpoint.
const RUNNING_MODE_FIELDS = ['controlMode', 'controlPercent'];

// Hot Chamber on is ticked before its thermometer or heater can be picked.
function waitsForChamberPick(field) {
  return field.id === 'hotChamberEnabled' && field.checked && !byId('hotChamberThermometer').value && !byId('hotChamberHeater').value;
}

// A sensor row is kept only once its sensor is picked.
function isUnpickedSensorRow(field) {
  const row = field.closest('#sensors tr');
  return row !== null && !row.querySelector('select').value;
}

function saveFanChange(event) {
  if (RUNNING_MODE_FIELDS.includes(event.target.id)) return applyControl();
  if (waitsForChamberPick(event.target) || isUnpickedSensorRow(event.target)) return;
  return saveFans(event.target.closest('.panel').dataset.message);
}

// Saves are not queued: only the panel's latest one may report, or an old "Saved." hides a newer error.
function showLatestFanMessage(save, messageId, text, isError) {
  if (countOf(byId(messageId), 'saves') !== save) return;
  showMessage(messageId, text, isError);
}

// A fan or Board LED change restarts the device: the tab waits, or a change sent meanwhile is lost.
async function saveFans(messageId, savedText = 'Saved.') {
  const section = byId('fansSection');
  const canRestart = messageId === 'fansMessage';
  const save = countUp(byId(messageId), 'saves');
  if (canRestart) section.inert = true;
  try {
    const answer = await sendJson('/api/config', PANEL_FIELDS[messageId]());
    if (answer.restarting) return await waitForFanRestart(messageId, savedText);
    showLatestFanMessage(save, messageId, savedText, false);
    loadControl();
  } catch (error) {
    showLatestFanMessage(save, messageId, error.message, true);
  } finally {
    if (canRestart) section.inert = false;
  }
}

async function waitForFanRestart(messageId, savedText) {
  showMessage(messageId, savedText + ' The device restarts now...', false);
  const status = await waitForRestart(Date.now());
  if (!status) return showMessage(messageId, 'Saved, but the device is not back after a minute. Reload the page to check.', true);
  showMessage(messageId, savedText + ' Restart done.', false);
}

async function applyControl() {
  try {
    await sendJson('/api/control', { mode: byId('controlMode').value, manual_percent: readNumber(byId('controlPercent'), 'Manual speed') });
    showMessage('controlMessage', 'Applied.', false);
    refreshStatus();
  } catch (error) {
    showMessage('controlMessage', error.message, true);
  }
}

// The running mode can change from a settings save or from another client.
async function loadControl() {
  try {
    const status = await getJson('/api/status');
    byId('controlMode').value = status.mode;
    byId('controlPercent').value = status.manual_percent;
  } catch (error) {
    showMessage('controlMessage', 'Could not load the running mode: ' + error.message, true);
  }
}
