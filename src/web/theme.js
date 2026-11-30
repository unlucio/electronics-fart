// Loaded in the head, before the page shows, so a saved dark choice never flashes light first.
// The choice lives in this browser only: the device keeps no page looks.

function systemTheme() {
  return matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light';
}

// A browser that blocks site storage throws here; the page then follows the system each visit.
function savedTheme() {
  try {
    return localStorage.getItem('theme');
  } catch {
    return null;
  }
}

// Same: with storage blocked the switch still holds for this visit.
function saveTheme(theme) {
  try {
    localStorage.setItem('theme', theme);
  } catch {
    return;
  }
}

function showTheme(theme) {
  document.documentElement.dataset.theme = theme;
}

function isDark() {
  return document.documentElement.dataset.theme === 'dark';
}

function markThemeButton() {
  document.getElementById('themeButton').setAttribute('aria-pressed', String(isDark()));
}

function switchTheme() {
  const theme = isDark() ? 'light' : 'dark';
  showTheme(theme);
  markThemeButton();
  saveTheme(theme);
}

// Until a choice is saved, the page follows the system, also when it switches at sunset.
function followSystem() {
  if (savedTheme()) return;
  showTheme(systemTheme());
  markThemeButton();
}

function wireThemeButton() {
  markThemeButton();
  document.getElementById('themeButton').onclick = switchTheme;
}

showTheme(savedTheme() || systemTheme());
matchMedia('(prefers-color-scheme: dark)').addEventListener('change', followSystem);
