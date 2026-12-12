"""Resolve public packages from a fresh cache; never compile or upload."""
import argparse
from pathlib import Path
import os
import subprocess
import tempfile
from package_configs import ROOT, Loader, tflow_configs
import yaml

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--tflow-only', action='store_true', help='Resolve only the eight T.Flow user/developer configurations')
parser.add_argument('--ref', help='Pre-release T.Flow check against an existing remote commit/tag, not the future release tag')
args = parser.parse_args()
if args.ref and not args.tflow_only:
    parser.error('--ref requires --tflow-only; published release checks keep their exact version pins')
version = (ROOT / 'VERSION').read_text().strip()
if os.environ.get('GITHUB_REF_TYPE') == 'tag':
    assert os.environ['GITHUB_REF_NAME'] == f'v{version}', 'Tag does not match VERSION'
if not args.ref:
    subprocess.run(['git', 'ls-remote', '--exit-code', 'https://github.com/guix77/esphome-aldes-usb-gateway.git', f'refs/tags/v{version}'], check=True)

with tempfile.TemporaryDirectory(prefix='aldes-public-tag-') as directory:
    directory = Path(directory)
    (directory / 'secrets.yaml').write_text(
        'wifi_ssid: ALDES_BUILD_ONLY\nwifi_password: not-a-real-wifi-password\n'
        'api_encryption_key: AQIDBAUGBwgJCgsMDQ4PEBESExQVFhcYGRobHB0eHyA=\n')
    env = {**os.environ, 'ESPHOME_DATA_DIR': str(directory / '.esphome')}
    def resolve(label, data):
        path = directory / f'{label}.yaml'
        path.write_text(yaml.safe_dump(data, sort_keys=False))
        result = subprocess.run(['esphome', 'config', str(path)], capture_output=True, text=True, env=env)
        assert result.returncode == 0, f'{label}: {result.stderr}\n{result.stdout}'
        print(f'PASS remote package: {label}@{args.ref or "v" + version}', flush=True)
        return yaml.load(result.stdout, Loader=Loader)

    if not args.tflow_only:
        for model in [*(f'{prefix}-{zone}' for prefix in ('tone-air', 'tone-aquaair') for zone in range(7)), 'discovery', 'tflow-hygro-fan', 'inspirair']:
            data = yaml.load((ROOT / f'firmware/{model}.yaml').read_text(), Loader=Loader)
            resolve(model, data)

    developer_keys = {'state_raw', 'counter_1_raw', 'counter_2_raw', 'off_peak_input_raw',
                      'comp_c', 'comp_r', 'dp_raw', 'hp_active_raw'}
    vmc_keys = {'vmc_temperature', 'vmc_energy', 'ventilation_flow', 'ventilation_speed', 'filter_wear'}
    for label, data, developer in tflow_configs(remote=True):
        assert 'component_source' not in data['substitutions']
        for package in data['packages'].values():
            assert package.endswith(f'@v{version}'), package
        if args.ref:
            # Keep the real remote package resolver and nested relative includes.
            # Only the release pin changes; the not-yet-published firmware reference
            # is supplied by the working tree, and components use the same revision.
            data['packages'] = {key: value.removesuffix(f'@v{version}') + '@' + args.ref
                                for key, value in data['packages'].items()}
            data['substitutions']['component_source'] = f'github://guix77/esphome-aldes-usb-gateway@{args.ref}'
        else:
            # Published-tag CI also resolves the user's full remote entry point.
            data['packages']['gateway'] = f'github://guix77/esphome-aldes-usb-gateway/firmware/tflow.yaml@v{version}'
        result = resolve(label, data)
        component = result['aldes_usb']
        assert component['profile'] == 'TFLOW'
        assert component['model'] == data['substitutions']['model']
        assert component['integrated_vmc'] == (data['substitutions']['integrated_vmc'] == 'true')
        assert developer_keys & component.keys() == (developer_keys if developer else set())
        assert vmc_keys & component.keys() == (vmc_keys if component['integrated_vmc'] else set())
        assert result['esphome']['name'] == 'aldes-tflow'
        assert result['esphome']['name_add_mac_suffix'] is False
        assert not any(result.get(key) for key in ('provisioning', 'dashboard_import', 'update'))

    cache = directory / '.esphome/external_components'
    for source in (ROOT / 'components/aldes_usb').glob('*'):
        if not source.is_file():
            continue
        copies = list(cache.glob(f'*/components/aldes_usb/{source.name}'))
        assert copies and all(p.read_bytes() == source.read_bytes() for p in copies), source.name
print('PASS: remote components match this checkout byte for byte; no firmware compilation')
