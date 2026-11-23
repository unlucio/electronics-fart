// A failed request may not carry JSON (a restart mid-request, a captive-portal page).
async function readAnswer(response) {
  const text = await response.text();
  let answer = null;
  try { answer = JSON.parse(text); } catch (error) { answer = null; }
  if (!response.ok) throw new Error((answer && answer.error) || ("HTTP " + response.status));
  if (answer === null) throw new Error("unexpected answer from the device");
  return answer;
}

async function getJson(path) {
  return readAnswer(await fetch(path));
}

async function sendJson(path, body) {
  return readAnswer(await fetch(path, { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) }));
}
