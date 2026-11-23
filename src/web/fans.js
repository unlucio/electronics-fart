const MODES = ['off', 'manual', 'heater', 'auto'];
// The pins the device accepts for a fan (kFanCapablePins in device_settings.h).
const FAN_PINS = [0, 1, 3, 4, 5, 6, 7, 10];

function fillModes(select) {
  for (const mode of MODES) select.add(new Option(mode, mode));
}

// A fan needs a PWM pin; "(none)" is only for a fan with no tach wire.
function pinSelect(selectedPin, label, allowNone) {
  const select = document.createElement('select');
  select.setAttribute('aria-label', label);
  if (allowNone) select.add(new Option('(none)', ''));
  for (const pin of FAN_PINS) select.add(new Option('GPIO' + pin, String(pin)));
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

// Undefined when every pin is taken: each fan needs a PWM pin of its own.
function firstFreePin(fans) {
  const used = fans.flatMap(pinsOfFan);
  for (const pin of FAN_PINS) {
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
}

function removeFan(index) {
  const fans = fanRowValues();
  if (fans.length <= 1) return;
  showFans(fans.filter((fan, position) => position !== index));
}

function readFans() {
  return {
    cooling: {
      mode: byId('mode').value,
      manual_percent: readNumber(byId('manualPercent'), 'Manual speed'),
      heater_percent: readNumber(byId('heaterPercent'), 'Heater mode speed'),
      minimum_running_percent: readNumber(byId('minimumPercent'), 'Lowest running speed'),
      sensors: readSensors(),
    },
    fans: fanRowValues(),
  };
}

async function saveFans() {
  try {
    const answer = await sendJson('/api/config', readFans());
    showMessage('fansMessage', answer.restarting ? 'Saved. The device restarts now.' : 'Saved.', false);
    if (!answer.restarting) loadControl();
  } catch (error) {
    showMessage('fansMessage', error.message, true);
  }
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
