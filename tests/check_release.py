"""Check public source metadata, captures and internal Markdown links (no network)."""
from pathlib import Path
import ast
import html
import json
import os
import re
import subprocess
import unicodedata
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]
errors = []
def require(value, message):
    if not value: errors.append(message)

version = (ROOT / 'VERSION').read_text().strip()
if os.environ.get('GITHUB_REF_TYPE') == 'tag':
    require(os.environ['GITHUB_REF_NAME'] == f'v{version}', 'Tag does not match VERSION')
common = (ROOT / 'packages/base.yaml').read_text()
require(f'github://guix77/esphome-aldes-usb-gateway@v{version}' in common, 'Package/component version mismatch')
require(f"version: {version}" in common, 'Project/version mismatch')
for model in ('aldes-tone-air', 'aldes-tone-aquaair'):
    for zone in range(7):
        variant = f'{model}-{zone}'
        filename = variant.removeprefix('aldes-') + '.yaml'
        body = (ROOT / f'firmware/{filename}').read_text()
        require(f'packages/distribution.yaml@v{version}' in body, f'{variant}: stale package ref')
        require(f'firmware/{filename}@v{version}' in body, f'{variant}: stale adoption ref')
variant = 'tflow-hygro-fan'
body = (ROOT / f'firmware/{variant}.yaml').read_text()
require(f'release_version: {version}' in body, 'Web T.Flow: stale release version')
require(f'packages/tflow-distribution.yaml@v{version}' in body, 'Web T.Flow: stale package ref')
require(f'firmware/{variant}.yaml@v{version}' in body, 'Web T.Flow: stale adoption ref')
for name in ('distribution', 'distribution-common'):
    require(f'release_version: {version}' in (ROOT / f'packages/{name}.yaml').read_text(), f'{name}: stale release version')
require(f'packages/discovery.yaml@v{version}' in (ROOT / 'firmware/discovery.yaml').read_text(), 'Discovery: stale package ref')
require(f'packages/tflow.yaml@v{version}' in (ROOT / 'firmware/tflow.yaml').read_text(), 'T.Flow: stale package ref')
require(f'packages/inspirair.yaml@v{version}' in (ROOT / 'firmware/inspirair.yaml').read_text(), 'InspirAIR: stale package ref')
for path in (ROOT / 'packages').glob('*.yaml'):
    require('!secret' not in path.read_text(), f'{path.name}: remote secret lookup')
require(subprocess.run(['git','check-ignore','-q','NOTES.private.md'], cwd=ROOT).returncode == 0, 'Private notes must be ignored')
tracked = subprocess.check_output(['git','ls-files'], cwd=ROOT, text=True).splitlines()
require('NOTES.private.md' not in tracked, 'Private notes are tracked')
for name in tracked:
    require(not name.startswith(('build/', 'captures/', '.references/')), f'Local file tracked: {name}')

count = 0
for path in (ROOT / 'research/captures').glob('*.jsonl'):
    for line, text in enumerate(path.read_text().splitlines(), 1):
        row = json.loads(text); data = bytes.fromhex(row['hex'])
        require(len(data) == data[2] == row['length'] and data[-2] == 254 and sum(data)%256 == 0, f'{path.name}:{line}: invalid capture')
        if data[4] == 0x20: require(not any(data[13:20]), f'{path.name}:{line}: report20 redaction')
        if data[4] == 0x21: require(not any(data[5:13]) and not any(data[77:81]), f'{path.name}:{line}: report21 redaction')
        if data[4] == 0x22: require(not any(data[5:9]), f'{path.name}:{line}: report22 installation ID redaction')
        count += 1
for row in json.loads((ROOT/'research/captures/writes-2026-11-27.json').read_text()):
    if 'original_sum_mod256' in row:
        require(sum(bytes.fromhex(row['hex']))%256 == row['original_sum_mod256'], 'Write capture syndrome changed')
from test_capture_privacy import validate as validate_capture_privacy
try:
    validate_capture_privacy()
except (AssertionError, ValueError) as error:
    require(False, f'Installation-ID capture privacy failed: {error}')
from test_queue_captures import validate as validate_queue_captures, render_header, HEADER
try:
    queue_corpus = validate_queue_captures()
    require(HEADER.read_text() == render_header(queue_corpus), 'Queue capture native fixture differs from corpus')
    count += sum(frame['complete'] for frame in queue_corpus['frames'].values())
except (AssertionError, KeyError, ValueError) as error:
    require(False, f'Queue capture validation failed: {error}')
from test_field_evidence import validate as validate_field_evidence, render_header as render_field_header, HEADER as FIELD_HEADER
try:
    field_corpus = validate_field_evidence()
    require(FIELD_HEADER.read_text() == render_field_header(field_corpus), "AquaAIR native fixture differs from corpus")
    count += sum(row['complete'] for row in field_corpus['payloads'].values())
except (AssertionError, KeyError, ValueError) as error:
    require(False, f'December field evidence validation failed: {error}')
for path in (ROOT/'research/captures/ihm').glob('*.jpeg'):
    data=path.read_bytes()
    require(not any(marker in data for marker in (b'Exif\x00\x00', b'http://ns.adobe.com/xap/', b'Photoshop 3.0')), f'{path.name}: image metadata')

excluded = {'.git', '.references', 'build', '__pycache__', '.esphome'}
markdown = [p for p in ROOT.rglob('*.md') if not any(x in excluded for x in p.relative_to(ROOT).parts) and not p.relative_to(ROOT).parts[0] == 'captures' and p.name != 'NOTES.private.md']
def anchors(path):
    seen={}; result=set()
    for heading in re.findall(r'^#{1,6}\s+(.+?)\s*#*$', path.read_text(), re.M):
        heading=html.unescape(re.sub(r'<[^>]+>', '', heading)).lower()
        slug=''.join(c for c in heading if c in '_- ' or unicodedata.category(c)[0] in 'LN').replace(' ','-')
        n=seen.get(slug,0);seen[slug]=n+1;result.add(slug if n==0 else f'{slug}-{n}')
    result.update(re.findall(r'<a\s+(?:id|name)=["\']([^"\']+)',path.read_text()))
    return result
for path in markdown:
    text=path.read_text()
    for target in re.findall(r'\]\(([^)\s]+)(?:\s+"[^"]*")?\)',text):
        if '://' in target or target.startswith(('mailto:', 'data:')):continue
        filename, _, fragment = unquote(target).partition('#')
        dest=(path.parent/filename).resolve() if filename else path
        require(dest.exists(), f'{path.relative_to(ROOT)}: missing {target}')
        if dest.is_file() and dest.suffix=='.md' and fragment:
            require(fragment in anchors(dest),f'{path.relative_to(ROOT)}: missing anchor {target}')
# Check repository documentation links and translated labels in the static site.
site = (ROOT / 'site/index.html').read_text()
site_prefix = 'https://github.com/guix77/esphome-aldes-usb-gateway/blob/main/'
for href in re.findall(r'href="([^"]+)"', site):
    if not href.startswith(site_prefix): continue
    name, _, fragment = unquote(href[len(site_prefix):]).partition('#')
    dest = ROOT / name
    require(dest.is_file(), f'site/index.html: missing {href}')
    if dest.is_file() and dest.suffix == '.md' and fragment:
        require(fragment in anchors(dest), f'site/index.html: missing anchor {href}')
translations_source = (ROOT / 'site/translations.js').read_text()
zone_select = re.search(r'<select id="zones">(.*?)</select>', site, re.S)
require(zone_select is not None and re.findall(r'<option(?:\s+selected)?>(\d+)</option>', zone_select.group(1)) == list('123456'), 'Web zone selector must offer exactly 1–6 zones')
model_select = re.search(r'<select id="model">(.*?)</select>', site, re.S)
require(model_select is not None and re.findall(r'value="([^"]+)"', model_select.group(1)) == ['aldes-tone-air','aldes-tone-aquaair','aldes-tflow-hygro-fan'], 'Web installer must offer AIR, AquaAIR and only Hygro+ with VMC')
aqua_row = re.search(r'<tr><th scope="row">T.One AquaAIR</th>(.*?)</tr>',site,re.S)
require(aqua_row is not None and 'experimental' not in aqua_row.group(1), 'Standard Web AquaAIR must not be experimental')
translation_json = translations_source.split('export const translations = ', 1)[1].strip().removesuffix(';')
translations = json.loads(translation_json)
site_keys = set(re.findall(r'data-i18n="([^"]+)"', site)) | {'checking', 'unavailable', 'version', 'versionTflow'}
require(set(translations) == {'en', 'fr', 'es', 'pt', 'it'}, 'Site languages differ from README languages')
for language, values in translations.items():
    require(values.get('aquaOption') == 'T.One AquaAIR', f'Standard AquaAIR label: {language}')
    for key in site_keys:
        require(isinstance(values.get(key), str) and bool(values[key]), f'Site: missing {language}.{key}')
navigation = [site.find('docs/installation.md#'+anchor) for anchor in ('web-installation', 'adoption-into-esphome', 'esphome-packages-installation')]
require(all(position >= 0 for position in navigation) and navigation == sorted(navigation), 'Site installation navigation must follow Web, adoption, packages')
require(all((ROOT/name).exists() for name in ('README.md','README.fr.md','README.es.md','README.pt.md','README.it.md')), 'Five first-level READMEs required')
# Keep the five user entry points aligned and the funding badge in the contribution section.
readme_links = None
for name in ('README.md','README.fr.md','README.es.md','README.pt.md','README.it.md'):
    body = (ROOT/name).read_text()
    badge = re.search(r'\[!\[Buy Me a Coffee\]\(https://img\.shields\.io/[^)]+\)\]\(https://buymeacoffee\.com/guix77\)', body)
    sections = list(re.finditer(r'^## ', body, re.M))
    require(badge is not None and sections and sections[-1].start() < badge.start(), f'{name}: funding badge position')
    require('<div align="center">\n\n[![Buy Me a Coffee]' in body, f'{name}: centered funding badge')
    require('Buy_Me_a_Coffee-FFDD00?' in body, f'{name}: funding badge style')
    require(len(sections) == 6, f'{name}: entry point hierarchy')
    navigation = [body.find(target) for target in (
        'https://guix77.github.io/esphome-aldes-usb-gateway/',
        'docs/installation.md#adoption-into-esphome',
        'docs/installation.md#esphome-packages-installation',
    )]
    require(all(position >= 0 for position in navigation) and navigation == sorted(navigation), f'{name}: installation navigation order')
    links = set(re.findall(r'\]\(([^)]+)\)',body))
    if readme_links is None: readme_links = links
    require(links == readme_links, f'{name}: entry point links differ')
# Build inventory from the existing declarations, not from a second entity registry.
module=ast.parse((ROOT/'components/aldes_usb/__init__.py').read_text())
ns={}
for node in module.body:
    if isinstance(node,(ast.Assign,ast.AnnAssign)):
        targets=node.targets if isinstance(node,ast.Assign) else [node.target]
        if len(targets)==1 and isinstance(targets[0],ast.Name) and targets[0].id in ('P22_FIELDS','DIAGNOSTIC_SENSORS','DIAGNOSTIC_TEXT','DIAGNOSTIC_BINARY','SECONDARY_SENSORS','ACQUISITION_BUTTONS','RAW_FIELDS','LIMIT_KEYS','DISCOVERY_SENSORS','TFLOW_SENSORS','TFLOW_FLAGS','TFLOW_COUNTERS'):
            ns[targets[0].id]=eval(compile(ast.Expression(node.value),'schema inventory','eval'), {'dict':dict,'enumerate':enumerate}, ns)
entities={field[0] for field in ns['RAW_FIELDS']}
for registry in ('DIAGNOSTIC_SENSORS','DIAGNOSTIC_TEXT','DIAGNOSTIC_BINARY'):
    entities.update('diagnostics.'+k for k in ns[registry])
entities.update('secondary.'+k for k in ns['SECONDARY_SENSORS'])
entities.update('secondary.program_'+p+'_schedule' for p in 'abcd')
entities.update(ns['ACQUISITION_BUTTONS'])
entities.update('discovery.'+k for k in ns['DISCOVERY_SENSORS'])
entities.update(('discovery.capture_status','discovery.usb_mounted','web.firmware_update'))
entities.update('tflow.'+k for k in (*ns['TFLOW_SENSORS'], *ns['TFLOW_FLAGS'], 'software', 'target_temperature', 'operating_mode', 'comfort_days', 'vacation_days'))
entities.update('tflow.diagnostics.'+k for k in (*ns['TFLOW_COUNTERS'], 'status', 'capture_status', 'last_command', 'usb_mounted', 'data_available'))
entities.update('effective_'+k for k in ns['LIMIT_KEYS'])
def optional_key(node):
    if (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)
            and node.func.attr == "Optional" and node.args
            and isinstance(node.args[0], ast.Constant)):
        return node.args[0].value

# Locate the root component dictionary; skip nested schemas and comprehensions.
root_schema = next(node for node in ast.walk(module) if isinstance(node, ast.Dict)
                   and any(optional_key(k) == "model" for k in node.keys))
for key_node, value in zip(root_schema.keys, root_schema.values):
    key = optional_key(key_node)
    if key in (None, "secondary", "diagnostics", "zones"):
        continue
    calls = [n for n in ast.walk(value) if isinstance(n, ast.Call)]
    if any((isinstance(n.func, ast.Attribute) and n.func.attr.endswith("_schema")
            and isinstance(n.func.value, ast.Name)
            and n.func.value.id in ("climate", "sensor", "select", "text_sensor", "button", "binary_sensor", "datetime", "switch"))
           or (isinstance(n.func, ast.Name) and n.func.id == "debug_button_schema")
           for n in calls):
        entities.add(key)
entities.update(('zones.climate','zones.temperature','ack_20','ack_21','ack_22','ack_23','ack_24','ack_25','ack_26','ack_27','ack_28'))
catalogue=ROOT/'docs/entities.md'
if catalogue.exists():
    documented=set(re.findall(r'<!-- entity: ([\w.]+) -->',catalogue.read_text()))
    require(entities==documented, f'Entity coverage missing={sorted(entities-documented)} extra={sorted(documented-entities)}')
else:require(False,'Missing entity catalogue')
if errors:
    raise SystemExit('\n'.join(errors))
print(f'PASS release checks: {count} complete captures, {len(markdown)} Markdown files, {len(entities)} entity keys, versions and private-file exclusion')
