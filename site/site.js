import {translations} from './translations.js';

const model = document.querySelector('#model');
const zones = document.querySelector('#zones');
const installer = document.querySelector('#installer');
const status = document.querySelector('#status');
const readmes = {en:'README.md',fr:'README.fr.md',es:'README.es.md',pt:'README.pt.md',it:'README.it.md'};
let language;
let request = 0;
let firmware = null;

function chooseLanguage() {
  for (const locale of (navigator.languages?.length ? navigator.languages : [navigator.language])) {
    const base = (locale || '').toLowerCase().split('-')[0];
    if (Object.hasOwn(translations, base)) return base;
  }
  return 'en';
}
function renderStatus() {
  const t = translations[language];
  status.textContent = firmware === null ? t.checking : firmware === false ? t.unavailable :
    (model.value === 'aldes-tflow-hygro-fan' ? t.versionTflow : t.version).replace('{version}', firmware.version).replace('{model}', model.value.toUpperCase()).replace('{zones}', zones.value);
}
function setLanguage(next) {
  language = next;
  document.documentElement.lang = next;
  const t = translations[next];
  document.querySelectorAll('[data-i18n]').forEach(element => { element.textContent = t[element.dataset.i18n]; });
  document.querySelector('#readme').href = `https://github.com/guix77/esphome-aldes-usb-gateway/blob/main/${readmes[next]}`;
  renderStatus();
}
async function chooseFirmware() {
  const current = ++request;
  installer.hidden = true;
  firmware = null;
  renderStatus();
  const tflow = model.value === 'aldes-tflow-hygro-fan';
  document.querySelector('#zones-field').hidden = tflow;
  zones.disabled = tflow;
  const variant = tflow ? model.value : `${model.value}-${zones.value}`;
  const url = `firmware/${variant}/manifest.json`;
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
model.addEventListener('change', chooseFirmware);
zones.addEventListener('change', chooseFirmware);
setLanguage(chooseLanguage());
chooseFirmware();
