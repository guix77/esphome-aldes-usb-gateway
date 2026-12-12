"""Validate a complete local Web distribution without network access or devices."""
import argparse
import hashlib
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
VERSION=(ROOT/'VERSION').read_text().strip()
URL='https://guix77.github.io/esphome-aldes-usb-gateway/'
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('directory',type=Path,nargs='?',default=ROOT/'build/web-site')
args=parser.parse_args()
output=args.directory
variants={f'{model}-{zones}' for model in ('aldes-tone-air','aldes-tone-aquaair') for zones in range(1, 7)} | {'aldes-tflow-hygro-fan'}
assert {p.parent.name for p in (output/'firmware').glob('*/manifest.json')} == variants
for variant in sorted(variants):
    path=output/'firmware'/variant/'manifest.json'
    manifest=json.loads(path.read_text())
    assert manifest['version']==VERSION
    build,=manifest['builds'];assert build['chipFamily']=='ESP32-S3'
    part,=build['parts'];assert part['offset']==0
    for field,name in [(part,'factory.bin'),(build['ota'],'ota.bin')]:
        assert field['path']==f'{URL}firmware/v{VERSION}/{variant}/{name}'
    folder=output/'firmware'/f'v{VERSION}'/variant
    ota=(folder/'ota.bin').read_bytes();factory=(folder/'factory.bin').read_bytes()
    assert ota[0]==factory[0]==0xE9
    assert factory[0x10000:0x10000+len(ota)]==ota, variant
    assert hashlib.md5(ota).hexdigest()==build['ota']['md5']
    assert not any(token in ota for token in [b'ALDES_BUILD_ONLY',b'not-a-real-wifi-password'])
    assert json.loads((folder/'manifest.json').read_text())==manifest
    for name,expected in json.loads((folder/'sources-sha256.json').read_text()).items():
        assert hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==expected,(variant,name)
assert (output/'LICENSE').read_bytes()==(ROOT/'LICENSE').read_bytes()
assert (output/'NOTICE').read_bytes()==(ROOT/'NOTICE').read_bytes()
assert (output/'licenses/Apache-2.0.txt').is_file()
assert (output/'licenses/dependencies/ESPHome-LICENSE').is_file()
assert (output/'licenses/dependencies/ESP-IDF-LICENSE').is_file()
for site_file in ('index.html', 'site.js', 'translations.js'):
    assert (output/site_file).read_bytes()==(ROOT/'site'/site_file).read_bytes(), site_file
print('PASS: thirteen Web manifests, factory/OTA image correspondence, checksums, source hashes, notices and current site')
