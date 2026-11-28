"""Compile five checkout-backed package configurations; never upload."""
import json
import subprocess
from package_configs import ROOT, OUTPUT, prepare, config, write, source_hashes

prepare()
initial_hashes = source_hashes()
cases = [('air-user', 'air', False, 3), ('air-developer', 'air', True, 6),
         ('aquaair-user', 'aquaair', False, 6), ('aquaair-developer', 'aquaair', True, 3),
         ('discovery', 'discovery', False, 0)]
for label, model, developer, zones in cases:
    data = config(model, developer, zones)
    if label == 'air-developer':
        data['sensor'] = [{'platform': 'template', 'id': 'external_room', 'lambda': 'return 20.0f;'}]
        data['substitutions']['configured_zones'] = [
            {'zone': i, 'climate': {'name': f'K{i}'}, 'temperature_sensor': 'external_room'} for i in range(1, 7)]
    if label == 'aquaair-developer':
        data['substitutions']['configured_zones'] = [{'zone': i, 'climate': {'name': f'K{i}'}} for i in (1, 3, 6)]
    data['esphome'] = {'name': 'aldes-release-validation', 'build_path': str(ROOT / 'build/compile-validation')}
    path = write(label, data)
    log = OUTPUT / f'{label}.log'
    print(f'Compiling {label}, current checkout, fictional credentials', flush=True)
    with log.open('w') as stream:
        result = subprocess.run(['esphome', 'compile', str(path)], stdout=stream, stderr=subprocess.STDOUT)
    if result.returncode:
        print('\n'.join(log.read_text().splitlines()[-70:])); raise SystemExit(result.returncode)
    generated = (ROOT / 'build/compile-validation/src/main.cpp').read_text()
    assert ('DebugK1Button' in generated) == developer
    if model == 'discovery':
        assert 'aldes_usb::DiscoveryUSB();' in generated and 'set_allow_writes' not in generated
        assert 'aldes_usb::AldesUSB' not in generated and 'ZoneClimate' not in generated
    else:
        assert f'set_model_aqua({str(model == "aquaair").lower()})' in generated
    assert 'set_experimental_report21_sensor' not in generated
    defines = (ROOT / 'build/compile-validation/src/esphome/core/defines.h').read_text()
    assert ('#define USE_ALDES_USB_DISCOVERY' in defines) == (model == 'discovery')
    assert ('#define USE_ALDES_USB_APPLICATION_TX' in defines) == (model != 'discovery')
    for retired in ('NavigationTestButton', 'Page22Button', 'Page23Button', 'RewriteSetpointButton', 'ExperimentalK6Button'):
        assert retired not in generated
    assert source_hashes() == initial_hashes
    print(f'PASS compile/codegen: {label}', flush=True)
(OUTPUT / 'compiled-source-sha256.json').write_text(json.dumps(initial_hashes, indent=2)+'\n')
print('PASS: five ESP32-S3/ESP-IDF configurations; no upload')
