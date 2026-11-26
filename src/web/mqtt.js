// Until the settings load, no broker is saved.
const NO_SAVED_MQTT = { host: '', port: 1883, user: '', password_set: false };
// What Disconnect saves: an empty address turns MQTT off.
const MQTT_OFF = { host: '', port: 1883, user: '', password: '' };

// The saved broker: Close puts it back in the form. /api/config leaves the password out.
function savedMqtt() {
  const saved = byId('mqttFields').dataset.saved;
  return saved ? JSON.parse(saved) : NO_SAVED_MQTT;
}

function keepSavedMqtt(mqtt) {
  byId('mqttFields').dataset.saved = JSON.stringify({ host: mqtt.host, port: mqtt.port, user: mqtt.user, password_set: mqtt.password_set });
}

function showMqttForm(open) {
  byId('mqttSummary').hidden = open;
  byId('mqttFields').hidden = !open;
  byId('changeMqttButton').setAttribute('aria-expanded', String(open));
}

function mqttSummaryText(mqtt) {
  if (!mqtt.host) return 'Off';
  const user = mqtt.user ? ', user ' + mqtt.user : '';
  return 'Broker: ' + mqtt.host + ':' + mqtt.port + user;
}

function fillMqtt(mqtt) {
  byId('mqttHost').value = mqtt.host;
  byId('mqttPort').value = mqtt.port;
  byId('mqttUser').value = mqtt.user;
  byId('mqttPassword').value = '';
  hidePassword('showMqttPasswordButton');
  byId('mqttSummaryText').textContent = mqttSummaryText(mqtt);
  byId('disconnectMqttButton').hidden = !mqtt.host;
}

// The focused button is hidden by the switch, so focus moves to what replaced it.
function changeMqtt() {
  showMessage('mqttMessage', '', false);
  showMqttForm(true);
  byId('mqttHost').focus();
}

// Typed changes are dropped: a later Save must not send them.
function closeMqtt() {
  fillMqtt(savedMqtt());
  showMqttForm(false);
  showMessage('mqttMessage', '', false);
  byId('changeMqttButton').focus();
}

function checkLoginBytes(text, name) {
  if (new TextEncoder().encode(text).length > 64) throw new Error(name + ' is too long: at most 64 bytes, fewer with accents or symbols');
}

// An empty password field keeps the saved password, but only for the same user: the saved one
// belongs to that user. With no user the device sends no password, so it is cleared too.
function passwordToSend(user, typedPassword) {
  if (!user) return '';
  if (typedPassword) return typedPassword;
  return user === savedMqtt().user ? undefined : '';
}

function readMqtt() {
  const user = byId('mqttUser').value;
  const typedPassword = byId('mqttPassword').value;
  checkLoginBytes(user, 'MQTT user');
  checkLoginBytes(typedPassword, 'MQTT password');
  const broker = { host: byId('mqttHost').value.trim(), port: readNumber(byId('mqttPort'), 'MQTT port'), user };
  const password = passwordToSend(user, typedPassword);
  return password === undefined ? broker : { ...broker, password };
}

function savedMqttView(mqtt) {
  const passwordSet = mqtt.password === undefined ? savedMqtt().password_set : mqtt.password !== '';
  return { host: mqtt.host, port: mqtt.port, user: mqtt.user, password_set: passwordSet };
}

function setMqttFormBusy(busy) {
  for (const id of ['saveMqttButton', 'testMqttButton', 'closeMqttButton']) byId(id).disabled = busy;
}

async function saveMqtt() {
  setMqttFormBusy(true);
  try {
    const mqtt = readMqtt();
    await sendJson('/api/config', { mqtt });
    keepSavedMqtt(savedMqttView(mqtt));
    fillMqtt(savedMqtt());
    showMqttForm(false);
    showMessage('mqttMessage', mqtt.host ? 'Saved. The Status tab shows if the broker is reached.' : 'Saved. MQTT is off.', false);
    byId('changeMqttButton').focus();
  } catch (error) {
    showMessage('mqttMessage', error.message, true);
  } finally {
    setMqttFormBusy(false);
  }
}

async function testMqtt() {
  setMqttFormBusy(true);
  showMessage('mqttMessage', 'Testing…', false);
  try {
    await sendJson('/api/mqtt/test', readMqtt());
    showMessage('mqttMessage', 'Connected to the broker. Not saved yet.', false);
  } catch (error) {
    showMessage('mqttMessage', error.message, true);
  } finally {
    setMqttFormBusy(false);
  }
}

// Change stays off meanwhile: the answer refills the form, which would drop what was typed. The
// focused button is hidden once MQTT is off, so focus moves to Change.
async function disconnectMqtt() {
  const buttons = [byId('disconnectMqttButton'), byId('changeMqttButton')];
  for (const button of buttons) button.disabled = true;
  try {
    await sendJson('/api/config', { mqtt: MQTT_OFF });
  } catch (error) {
    showMessage('mqttMessage', error.message, true);
    return;
  } finally {
    for (const button of buttons) button.disabled = false;
  }
  keepSavedMqtt(savedMqttView(MQTT_OFF));
  fillMqtt(savedMqtt());
  showMessage('mqttMessage', 'Disconnected. MQTT is off.', false);
  // A disabled button cannot take focus, so this comes after the finally.
  byId('changeMqttButton').focus();
}
