// Null for text that is not JSON: the callers say what they expected instead.
function parseJsonOrNull(text) {
  try {
    return JSON.parse(text);
  } catch (error) {
    return null;
  }
}

// A failed request may not carry JSON (a restart mid-request, a captive-portal page).
async function readAnswer(response) {
  const answer = parseJsonOrNull(await response.text());
  if (!response.ok) throw new Error((answer && answer.error) || 'HTTP ' + response.status);
  if (answer === null) throw new Error('unexpected answer from the device');
  return answer;
}

async function getJson(path) {
  return readAnswer(await fetch(path));
}

async function sendJson(path, body) {
  return readAnswer(await fetch(path, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) }));
}
