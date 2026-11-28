import {translations} from './translations.js';

const model = document.querySelector('#model');
const zones = document.querySelector('#zones');
const installer = document.querySelector('#installer');
const status = document.querySelector('#status');
const buttons = document.querySelectorAll('[data-language]');
const storageKey = 'aldes-usb-language';
const readmes = {en:'README.md',fr:'README.fr.md',es:'README.es.md',pt:'README.pt.md',it:'README.it.md'};
let language;
let request = 0;
let firmware = null;

function savedLanguage() {
  try { return localStorage.getItem(storageKey); } catch { return null; }
}
function chooseLanguage() {
  const saved = savedLanguage();
  if (saved && Object.hasOwn(translations, saved)) return saved;
  for (const locale of (navigator.languages?.length ? navigator.languages : [navigator.language])) {
    const base = (locale || '').toLowerCase().split('-')[0];
    if (Object.hasOwn(translations, base)) return base;
  }
  return 'en';
}
function renderStatus() {
  const t = translations[language];
  status.textContent = firmware === null ? t.checking : firmware === false ? t.unavailable :
    t.version.replace('{version}', firmware.version).replace('{model}', model.value.toUpperCase()).replace('{zones}', zones.value);
}
function setLanguage(next, remember = false) {
  language = next;
  document.documentElement.lang = next;
  const t = translations[next];
  document.querySelector('#languages').setAttribute('aria-label', t.language);
  document.querySelectorAll('[data-i18n]').forEach(element => { element.textContent = t[element.dataset.i18n]; });
  document.querySelector('#readme').href = `https://github.com/guix77/esphome-aldes-usb-gateway/blob/main/${readmes[next]}`;
  buttons.forEach(button => button.setAttribute('aria-current', String(button.dataset.language === next)));
  if (remember) { try { localStorage.setItem(storageKey, next); } catch { /* Private browsing can block storage. */ } }
  renderStatus();
}
async function chooseFirmware() {
  const current = ++request;
  installer.hidden = true;
  firmware = null;
  renderStatus();
  const url = `firmware/${model.value}-${zones.value}/manifest.json`;
  try {
    const response = await fetch(url, {cache:'no-store'});
    if (!response.ok) throw new Error('manifest unavailable');
    const manifest = await response.json();
    if (current !== request) return;
    installer.setAttribute('manifest', url);
    installer.hidden = false;
    firmware = manifest;
  } catch {
    if (current !== request) return;
    firmware = false;
  }
  renderStatus();
}
buttons.forEach(button => button.addEventListener('click', () => setLanguage(button.dataset.language, true)));
model.addEventListener('change', chooseFirmware);
zones.addEventListener('change', chooseFirmware);
setLanguage(chooseLanguage());
chooseFirmware();
