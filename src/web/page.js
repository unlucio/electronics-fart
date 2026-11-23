function byId(id) {
  return document.getElementById(id);
}

// The page keeps its state in data- attributes of its elements, so the scripts need no variables.
function countOf(element, key) {
  return Number(element.dataset[key] || 0);
}

// A new start makes the work of every earlier start stale.
function countUp(element, key) {
  const count = countOf(element, key) + 1;
  element.dataset[key] = String(count);
  return count;
}

function showMessage(id, text, isError) {
  byId(id).textContent = text;
  byId(id).className = isError ? 'error' : 'ok';
}

// Number("") is 0, which the device accepts, so an empty field must stop the save.
function readNumber(input, name) {
  if (input.value.trim() === '') throw new Error(name + ' is empty');
  return Number(input.value);
}

function showTab(sectionId) {
  for (const section of document.querySelectorAll('main section')) section.classList.toggle('current', section.id === sectionId);
  for (const button of document.querySelectorAll('.tabs button')) button.setAttribute('aria-pressed', String(button.dataset.section === sectionId));
  window.scrollTo(0, 0);
}

function wireTabs() {
  for (const button of document.querySelectorAll('.tabs button')) button.onclick = () => showTab(button.dataset.section);
}

function tableHeader(table, titles) {
  const header = table.insertRow();
  header.className = 'head';
  for (const title of titles) header.insertCell().textContent = title;
}

function removeButton(label, isAllowed, onRemove) {
  const button = document.createElement('button');
  button.type = 'button';
  button.className = 'secondary';
  button.textContent = '-';
  button.setAttribute('aria-label', label);
  button.disabled = !isAllowed;
  button.onclick = onRemove;
  return button;
}

function actionCell(row, button) {
  const cell = row.insertCell();
  cell.className = 'action';
  cell.append(button);
}

function foundButton(title, chipText, detail, onPick) {
  const button = document.createElement('button');
  button.type = 'button';
  const name = document.createElement('span');
  name.textContent = title;
  button.append(name);
  if (chipText) {
    const chip = document.createElement('span');
    chip.className = 'chip';
    chip.textContent = chipText;
    button.append(chip);
  }
  const detailText = document.createElement('span');
  detailText.className = 'found-detail';
  detailText.textContent = detail;
  button.append(detailText);
  button.onclick = onPick;
  return button;
}

function showFound(listId, buttons) {
  const list = byId(listId);
  list.replaceChildren();
  for (const button of buttons) {
    const item = document.createElement('li');
    item.append(button);
    list.append(item);
  }
}

// Each eye button names its field in aria-controls.
function togglePassword(event) {
  const button = event.currentTarget;
  const show = button.getAttribute('aria-pressed') !== 'true';
  byId(button.getAttribute('aria-controls')).type = show ? 'text' : 'password';
  button.setAttribute('aria-pressed', String(show));
}

// A cleared field starts hidden again, so the next password is not typed in clear text.
function hidePassword(buttonId) {
  const button = byId(buttonId);
  byId(button.getAttribute('aria-controls')).type = 'password';
  button.setAttribute('aria-pressed', 'false');
}
