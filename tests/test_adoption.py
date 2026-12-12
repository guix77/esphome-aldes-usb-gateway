"""Validate Device Builder's adoption YAML against checkout-backed variants."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import yaml
from esphome_device_builder.helpers.device_yaml._generation import generate_adoption_yaml

ROOT = Path(__file__).resolve().parents[1]
VERSION = (ROOT / 'VERSION').read_text().strip()
SOURCE = ROOT / 'build/web-validation/source/firmware'
KEY = 'AQIDBAUGBwgJCgsMDQ4PEBESExQVFhcYGRobHB0eHyA='

class Loader(yaml.SafeLoader):
    pass

Loader.add_constructor('!secret', lambda loader, node: loader.construct_scalar(node))

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--variant')
args = parser.parse_args()
variants = [(f'{model}-{zones}', expected, zones)
            for model, expected in (('aldes-tone-air', 'TONE_AIR'), ('aldes-tone-aquaair', 'TONE_AQUAAIR'))
            for zones in range(1, 7)] + [('aldes-tflow-hygro-fan', 'HYGRO_PLUS', None)]
if args.variant:
    variants = [entry for entry in variants if entry[0] == args.variant]
    if not variants: parser.error('unknown Web variant')

with tempfile.TemporaryDirectory(prefix='adoption-', dir=ROOT / 'build') as directory:
    directory = Path(directory)
    (directory / 'secrets.yaml').write_text('wifi_ssid: validation\nwifi_password: validation-password\n')
    for variant, expected, zones in variants:
        filename = variant.removeprefix('aldes-') + '.yaml'
        name = f'{variant}-a1b2c3'
        url = f'github://guix77/esphome-aldes-usb-gateway/firmware/{filename}@v{VERSION}'
        text = generate_adoption_yaml(name, 'Aldes test', 'aldes.project', url,
                                      network_provided=False, api_encryption_key=KEY)
        quoted = f'"{url}"'
        assert quoted in text, 'Device Builder package format changed'
        text = text.replace(quoted, f'!include {SOURCE / filename}')
        path = directory / filename
        path.write_text(text)
        result = subprocess.run(['esphome', 'config', str(path)], capture_output=True, text=True)
        if result.returncode:
            raise AssertionError(f'{variant}: {result.stderr}\n{result.stdout}')
        data = yaml.load(result.stdout, Loader=Loader)
        assert data['esphome']['name'] == name and not data['esphome']['name_add_mac_suffix']
        assert KEY in data['api']['encryption']['key']
        assert data['aldes_usb']['model'] == expected
        if zones is None:
            assert data['aldes_usb']['profile'] == 'TFLOW' and data['aldes_usb']['integrated_vmc']
            assert 'zones' not in data['aldes_usb']
        else:
            assert len(data['aldes_usb']['zones']) == zones
        assert {ota['platform'] for ota in data['ota']} == {'http_request', 'esphome'}
        assert not data.get('update'), 'Adopted device must not offer stock updates'
        assert '-DUSE_OTA_ENCRYPTION_REQUIRED' in data['esphome']['build_flags']
        print(f'PASS adoption: {variant}', flush=True)
