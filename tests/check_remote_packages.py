"""After publishing a tag, resolve its real packages from a fresh config directory."""
from pathlib import Path
import os
import subprocess
import tempfile
from package_configs import ROOT, Loader
import yaml
version=(ROOT/'VERSION').read_text().strip()
if os.environ.get('GITHUB_REF_TYPE') == 'tag':
    assert os.environ['GITHUB_REF_NAME'] == f'v{version}', 'Tag does not match VERSION'
subprocess.run(['git','ls-remote','--exit-code','https://github.com/guix77/esphome-aldes-usb-gateway.git',f'refs/tags/v{version}'],check=True)
with tempfile.TemporaryDirectory(prefix='aldes-public-tag-') as directory:
    env = {**os.environ, 'ESPHOME_DATA_DIR': str(Path(directory)/'.esphome')}
    for model in [*(f'{prefix}-{zone}' for prefix in ('aldes-tone-air', 'aldes-tone-aquaair') for zone in range(7)), 'aldes-discovery']:
        config=yaml.load((ROOT/f'firmware/{model}.yaml').read_text(),Loader=Loader)
        path=Path(directory)/f'{model}.yaml';path.write_text(yaml.safe_dump(config,sort_keys=False))
        subprocess.run(['esphome','config',str(path)],check=True,stdout=subprocess.DEVNULL,env=env)
        print(f'PASS public package: {model}@v{version}',flush=True)
    cache=Path(directory)/'.esphome/external_components'
    for source in (ROOT/'components/aldes_usb').glob('*'):
        if not source.is_file():continue
        copies=list(cache.glob(f'*/components/aldes_usb/{source.name}'))
        assert copies and all(p.read_bytes()==source.read_bytes() for p in copies),source.name
print('PASS: public tagged components match this checkout byte for byte')
