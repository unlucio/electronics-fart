// The saved device name: Close puts it back in the form. Empty until the settings load.
function savedHostname() {
  return byId('hostnameFields').dataset.saved || '';
}

function keepSavedHostname(hostname) {
  byId('hostnameFields').dataset.saved = hostname;
}

function showHostnameForm(open) {
  byId('hostnameSummary').hidden = open;
  byId('hostnameFields').hidden = !open;
  byId('changeHostnameButton').setAttribute('aria-expanded', String(open));
}

function fillHostname(hostname) {
  byId('hostname').value = hostname;
  byId('hostnameSummaryText').textContent = 'Name: ' + hostname + '.local';
}

// The focused button is hidden by the switch, so focus moves to what replaced it.
function changeHostname() {
  showMessage('hostnameMessage', '', false);
  showHostnameForm(true);
  byId('hostname').focus();
}

// Typed changes are dropped: a later Save must not send them.
function closeHostname() {
  fillHostname(savedHostname());
  showHostnameForm(false);
  showMessage('hostnameMessage', '', false);
  byId('changeHostnameButton').focus();
}

function hostnameSavedText(hostname, restarting) {
  if (!restarting) return 'Already saved.';
  return 'Saved. The device restarts now. On the home WiFi, open http://' + hostname + '.local/';
}

// The first save restarts the device: a second click would fail and hide that the save worked.
// Close waits too, so an error shows next to the typed name.
async function saveHostname() {
  const buttons = [byId('saveHostnameButton'), byId('closeHostnameButton')];
  for (const button of buttons) button.disabled = true;
  try {
    const hostname = byId('hostname').value.trim();
    const answer = await sendJson('/api/config', { hostname });
    keepSavedHostname(hostname);
    fillHostname(hostname);
    showHostnameForm(false);
    showMessage('hostnameMessage', hostnameSavedText(hostname, answer.restarting), false);
    // After the restart this page's old address is gone: Change stays off so the message stays.
    byId('changeHostnameButton').disabled = answer.restarting;
    byId('changeHostnameButton').focus();
  } catch (error) {
    showMessage('hostnameMessage', error.message, true);
  } finally {
    for (const button of buttons) button.disabled = false;
  }
}
