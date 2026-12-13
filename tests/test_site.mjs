import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';
import test from 'node:test';

const source = readFileSync(new URL('../site/site.js', import.meta.url), 'utf8');
const version = readFileSync(new URL('../VERSION', import.meta.url), 'utf8').trim();
const translations = JSON.parse(readFileSync(new URL('../site/translations.js', import.meta.url), 'utf8')
  .split('export const translations = ')[1].trim().replace(/;$/, ''));

function page() {
  const elements = Object.fromEntries(['model', 'zones', 'zones-field', 'installer', 'status', 'readme']
    .map(id => [id, {value: id === 'model' ? 'aldes-tone-air' : '3',
      addEventListener(event, callback) { this[event] = callback; },
      setAttribute(key, value) { this[key] = value; }}]));
  const requests = [];
  const context = {translations, navigator: {language: 'en'},
    document: {documentElement: {}, querySelector: id => elements[id.slice(1)], querySelectorAll: () => []},
    fetch: async url => { requests.push(url); return {ok: true, json: async () => ({version})}; }};
  runInNewContext(source.replace("import {translations} from './translations.js';", ''), context);
  return {elements, requests, context};
}

test('Hygro+ uses its own manifest without zones and switching back restores T.One selection', async () => {
  const {elements: e, requests} = page();
  await new Promise(setImmediate);
  assert.equal(e.installer.manifest, 'firmware/aldes-tone-air-3/manifest.json');
  e.model.value = 'aldes-tflow-hygro-fan';
  await e.model.change();
  assert.equal(e.installer.manifest, 'firmware/aldes-tflow-hygro-fan/manifest.json');
  assert.equal(e['zones-field'].hidden, true);
  assert.equal(e.zones.disabled, true);
  assert.equal(e.installer.hidden, false);
  e.model.value = 'aldes-tone-aquaair';
  await e.model.change();
  assert.equal(e.installer.manifest, 'firmware/aldes-tone-aquaair-3/manifest.json');
  assert.equal(e['zones-field'].hidden, false);
  assert.equal(e.zones.disabled, false);
  assert.equal(requests.length, 3);
});

test('all languages describe Hygro+ firmware without a thermostat count', async () => {
  const {elements: e, context} = page();
  e.model.value = 'aldes-tflow-hygro-fan';
  await e.model.change();
  for (const language of Object.keys(translations)) {
    context.setLanguage(language);
    assert.ok(e.status.textContent.includes(`v${version}`));
    assert.match(e.status.textContent, /T.Flow Hygro\+/);
    assert.doesNotMatch(e.status.textContent, /zones|\{\w+\}/);
  }
});

test('hidden fields override the site display rules', () => {
  const html = readFileSync(new URL('../site/index.html', import.meta.url), 'utf8');
  const css = html.match(/<style>([\s\S]*?)<\/style>/)[1];
  // Author display rules such as label{display:block} override the browser's
  // default hidden styling unless the site gives hidden elements precedence.
  assert.match(css, /\[hidden\]\s*\{\s*display\s*:\s*none\s*!important\s*;?\s*\}/);
});
