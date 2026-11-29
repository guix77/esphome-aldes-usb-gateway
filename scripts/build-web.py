#!/usr/bin/env python3
"""Build public Web/OTA artifacts from this checkout; never upload to hardware."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import yaml

ROOT = Path(__file__).resolve().parents[1]
URL = 'https://guix77.github.io/esphome-aldes-usb-gateway'
VERSION = (ROOT / 'VERSION').read_text().strip()
VARIANTS = [f'{model}-{zones}' for model in ('air', 'aquaair') for zones in range(7)]

def source_hashes():
    paths = [p for folder, pattern in [('components/aldes_usb','*'),('packages','*.yaml'),('firmware','*.yaml')]
             for p in sorted((ROOT/folder).glob(pattern)) if p.is_file()]
    paths += [ROOT/'VERSION', ROOT/'scripts/build-web.py']
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}


def collect_licenses(output, build_path):
    """Carry project notices and license files from the actual build dependencies."""
    for name in ('LICENSE', 'NOTICE'):
        shutil.copy2(ROOT/name, output/name)
    shutil.copytree(ROOT/'licenses', output/'licenses', dirs_exist_ok=True)
    description = json.loads((build_path/'build/project_description.json').read_text())
    import esphome
    esphome_license = Path(esphome.__file__).resolve().parents[1]/'LICENSE'
    assert esphome_license.is_file(), 'ESPHome license missing from build environment'
    destination = output/'licenses/dependencies'
    destination.mkdir(parents=True, exist_ok=True)
    shutil.copy2(esphome_license, destination/'ESPHome-LICENSE')
    idf = Path(description['idf_path'])
    shutil.copy2(idf/'LICENSE', destination/'ESP-IDF-LICENSE')
    allowed = [idf.resolve(), (build_path/'managed_components').resolve(),
               (ROOT/'build/web-validation/.esphome/pio_components').resolve()]
    for directory in map(Path, description['build_component_paths']):
        if not any(directory.resolve().is_relative_to(root) for root in allowed):
            continue  # Ignore the main project root and unrelated local files.
        for pattern in ('LICENSE*', 'LICENCE*', 'COPYING*', 'NOTICE*'):
            for source in directory.rglob(pattern):
                if source.is_file():
                    target = destination/directory.name/source.relative_to(directory)
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(source,target)


def configuration(variant, build_path):
    model, count = variant.split('-')
    dhw = '''  ecs_mode:\n    name: DHW mode\n  ecs_level:\n    name: DHW level\n  secondary:\n    dhw_energy:\n      name: DHW energy\n    dhw_cost:\n      name: DHW cost\n''' if model == 'aquaair' else ''
    return f'''# Generated from the current checkout, with no secrets.
substitutions:
  model: {model.upper()}
  variant: {variant}
  zone_count: '{count}'
  device_name: aldes-{model}
  release_version: {VERSION}
packages:
  web: !include {ROOT / 'build/web-validation/source/firmware/web.yaml'}
esphome:
  build_path: {build_path}
aldes_usb:
{dhw or '  allow_writes: true' }
'''

def build(variant, output, validate_only):
    initial_hashes = source_hashes()
    work = ROOT / 'build/web-validation'
    work.mkdir(parents=True, exist_ok=True)
    build_path = ROOT / 'build/web-compile'
    config = work / f'{variant}.yaml'
    config.write_text(configuration(variant, build_path))
    source = work / 'source'
    shutil.copytree(ROOT/'packages', source/'packages', dirs_exist_ok=True)
    shutil.copytree(ROOT/'firmware', source/'firmware', dirs_exist_ok=True)
    base_path = source/'packages/base.yaml'
    base = yaml.safe_load(base_path.read_text())
    base['external_components'] = [{'source': {'type': 'local', 'path': str(ROOT/'components')}, 'components': ['aldes_usb']}]
    base_path.write_text(yaml.safe_dump(base, sort_keys=False))
    log = work / f'{variant}.log'
    result = subprocess.run(['esphome', 'config' if validate_only else 'compile', str(config)], capture_output=True, text=True)
    log.write_text(result.stderr + result.stdout)
    if result.returncode:
        print('\n'.join(log.read_text().splitlines()[-90:])); raise SystemExit(result.returncode)
    if validate_only:
        data = yaml.safe_load(result.stdout)
        assert data['esp32']['framework']['advanced']['flash_chip'] == 'generic'
        a = data['aldes_usb']
        assert a['allow_writes'] and not a['developer_mode'] and not a['automatic_recovery']
        assert not a['secondary_polling']['enabled'] and not a['secondary_polling']['allow_temporary_setpoint_return']
        assert a['model'] == variant.split('-')[0].upper() and len(a['zones']) == int(variant.split('-')[1])
        assert 'timezone' not in data['time'][0] and not data['api']['encryption'].get('key')
        assert 'ssid' not in data['wifi'] and 'password' not in data['wifi']
        assert all(x['platform'] == 'http_request' for x in data['ota'])
        assert data['http_request']['verify_ssl']
        for key in ('refresh_system_information','refresh_tariffs_and_limits','refresh_weekly_schedules','start_technical_monitoring','resume_normal_operation'):
            assert key not in a
        assert set(a['secondary']) <= {'dhw_energy','cooling_energy','heating_energy','total_energy','dhw_cost','cooling_cost','heating_cost','total_cost'}
        print(f'PASS Web schema: {variant}', flush=True); return
    generated = (build_path/'src/main.cpp').read_text()
    defines = (build_path/'src/esphome/core/defines.h').read_text()
    assert 'set_allow_writes(true)' in generated and 'set_developer_mode(false)' in generated
    assert 'AcquisitionButton' not in generated and 'DebugK1Button' not in generated
    assert 'set_secondary_polling(false' in generated and 'GuardedUpdate' in generated
    assert '#define USE_HOMEASSISTANT_TIMEZONE' in defines
    assert '#define USE_API_NOISE_PSK_FROM_YAML' not in defines
    collect_licenses(output, build_path)
    binary = build_path / 'build'
    # ESPHome build directories use the configured base name, before the MAC suffix.
    target = output / 'firmware' / f'v{VERSION}' / variant
    target.mkdir(parents=True, exist_ok=True)
    for source, name in [('firmware.factory.bin', 'factory.bin'), ('firmware.ota.bin', 'ota.bin')]:
        shutil.copy2(binary / source, target / name)
    manifest = {
        'name': f'Aldes USB Gateway {variant}', 'version': VERSION,
        'new_install_prompt_erase': True,
        'builds': [{'chipFamily': 'ESP32-S3',
                    'parts': [{'path': f'{URL}/firmware/v{VERSION}/{variant}/factory.bin', 'offset': 0}],
                    'ota': {'path': f'{URL}/firmware/v{VERSION}/{variant}/ota.bin',
                            'md5': hashlib.md5((target / 'ota.bin').read_bytes()).hexdigest(),
                            'release_url': f'https://github.com/guix77/esphome-aldes-usb-gateway/releases/tag/v{VERSION}'}}]}
    channel = output / 'firmware' / variant
    channel.mkdir(parents=True, exist_ok=True)
    (channel / 'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    (target / 'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    assert source_hashes() == initial_hashes, 'Sources changed during compilation; rebuild this variant'
    hashes = initial_hashes
    (target / 'sources-sha256.json').write_text(json.dumps(hashes, indent=2)+'\n')
    print(f'PASS Web build: {variant}', flush=True)

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--variant', choices=VARIANTS)
    parser.add_argument('--validate-only', action='store_true')
    parser.add_argument('--output', type=Path, default=ROOT/'build/web-site')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    shutil.copytree(ROOT/'site', args.output, dirs_exist_ok=True)
    for variant in [args.variant] if args.variant else VARIANTS:
        build(variant, args.output, args.validate_only)
