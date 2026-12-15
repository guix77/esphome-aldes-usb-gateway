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

class ResolvedConfigLoader(yaml.SafeLoader):
    """ESPHome's validated output includes tagged lambda source."""

ResolvedConfigLoader.add_constructor('!lambda', lambda loader, node: loader.construct_scalar(node))

ROOT = Path(__file__).resolve().parents[1]
URL = 'https://guix77.github.io/esphome-aldes-usb-gateway'
VERSION = (ROOT / 'VERSION').read_text().strip()
VARIANTS = [f'{model}-{zones}' for model in ('aldes-tone-air', 'aldes-tone-aquaair') for zones in range(1, 7)] + ['aldes-tflow-hygro-fan']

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
    source = ROOT / 'build/web-validation/source/firmware' / f'{variant.removeprefix("aldes-")}.yaml'
    return f"""# The public variant, resolved against the current checkout.
packages:
  firmware: !include {source}
esphome:
  build_path: {build_path}
"""

def build(variant, output, validate_only):
    initial_hashes = source_hashes()
    work = ROOT / 'build/web-validation'
    work.mkdir(parents=True, exist_ok=True)
    build_path = ROOT / 'build/web-compile'
    config = work / f'{variant.removeprefix("aldes-")}.yaml'
    config.write_text(configuration(variant, build_path))
    source = work / 'source'
    shutil.copytree(ROOT/'packages', source/'packages', dirs_exist_ok=True)
    shutil.copytree(ROOT/'firmware', source/'firmware', dirs_exist_ok=True)
    for source_variant in VARIANTS:
        variant_path = source / 'firmware' / f'{source_variant.removeprefix("aldes-")}.yaml'
        package = 'tflow-distribution' if source_variant == 'aldes-tflow-hygro-fan' else 'distribution'
        published = f'github://guix77/esphome-aldes-usb-gateway/packages/{package}.yaml@v{VERSION}'
        variant_text = variant_path.read_text()
        assert published in variant_text, f'{source_variant}: unexpected public package reference'
        variant_path.write_text(variant_text.replace(published, f'!include ../packages/{package}.yaml'))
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
        data = yaml.load(result.stdout, Loader=ResolvedConfigLoader)
        assert data['esp32']['framework']['advanced']['flash_chip'] == 'generic'
        assert data['substitutions']['variant'] == variant
        assert data['esphome']['name'] == variant and data['esphome']['name_add_mac_suffix'] is True
        assert data['esphome']['friendly_name'] == 'Aldes Gateway'
        assert data['esphome']['project']['name'] == f'guix77.{variant}'
        assert data['update'][0]['source'] == f'{URL}/firmware/{variant}/manifest.json'
        a = data['aldes_usb']
        device, = data['esphome']['devices']
        assert device['id'] == 'aldes_equipment' and device['relation'] == 'via'
        for key, entity in a.items():
            if isinstance(entity, dict) and 'name' in entity:
                assert entity.get('device_id') == (None if key == 'last_message' else 'aldes_equipment'), key
        assert all('device_id' not in entity for entity in a['diagnostics'].values())
        assert all(entity['device_id'] == 'aldes_equipment' for entity in a.get('secondary', {}).values())
        assert 'device_id' not in data['update'][0]
        tflow = variant == 'aldes-tflow-hygro-fan'
        if tflow:
            assert a['profile'] == 'TFLOW' and a['model'] == 'HYGRO_PLUS' and a['integrated_vmc']
            assert 'zones' not in a and 'secondary' not in a and 'comfort_days' in a
        else:
            assert not a['developer_mode'] and a['automatic_recovery']
            assert 'secondary_polling' not in a and a['energy_poll_interval'] == '1h'
            assert a['model'] == ('TONE_AIR' if variant.rsplit('-', 1)[0] == 'aldes-tone-air' else 'TONE_AQUAAIR') and len(a['zones']) == int(variant.rsplit('-', 1)[1])
            assert 'timezone' not in data['time'][0]
            assert set(a['secondary']) <= {'dhw_energy','cooling_energy','heating_energy','total_energy','dhw_cost','cooling_cost','heating_cost','total_cost'}
        assert not data['api']['encryption'].get('key')
        assert 'ssid' not in data['wifi'] and 'password' not in data['wifi']
        assert {x['platform'] for x in data['ota']} == {'http_request', 'esphome'}
        assert '-DUSE_OTA_ENCRYPTION_REQUIRED' in data['esphome']['build_flags']
        assert data['dashboard_import']['package_import_url'].endswith(f'/firmware/{variant.removeprefix("aldes-")}.yaml@v{VERSION}')
        assert data['http_request']['verify_ssl']
        assert len(data['update']) == 1 and data['update'][0]['id'] == 'firmware_update'
        for key in ('report_system_information','report_tariffs_and_limits','report_weekly_schedules','report_switch_to_technical_monitoring','report_switch_to_normal_monitoring'):
            assert key not in a
        assert data['provisioning']['timeout'] == '10min' and 'improv_serial' in data
        print(f'PASS Web schema: {variant}', flush=True); return
    generated = (build_path/'src/main.cpp').read_text()
    defines = (build_path/'src/esphome/core/defines.h').read_text()
    tflow = variant == 'aldes-tflow-hygro-fan'
    if tflow:
        assert 'TFlowUSB' in generated and 'set_model(aldes_usb::tflow::Model::HYGRO_PLUS)' in generated
        assert 'set_min_value(50)' in generated and 'set_max_value(65)' in generated
    else:
        assert 'set_developer_mode(false)' in generated
    assert 'AcquisitionButton' not in generated and 'DebugK1Button' not in generated
    assert 'set_secondary_polling' not in generated and 'HttpRequestUpdate' in generated
    assert ('#define USE_HOMEASSISTANT_TIMEZONE' in defines) == (not tflow)
    assert '#define USE_API_NOISE_PSK_FROM_YAML' not in defines
    assert '#define USE_OTA_ENCRYPTION_PROVISIONED' in defines
    assert '-DUSE_OTA_ENCRYPTION_REQUIRED' in (build_path/'CMakeLists.txt').read_text() or '-DUSE_OTA_ENCRYPTION_REQUIRED' in (build_path/'build/compile_commands.json').read_text()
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
