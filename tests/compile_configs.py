"""Compile checkout-backed package configurations; never upload."""
import json
import subprocess
import shlex
from package_configs import ROOT, OUTPUT, prepare, config, write, source_hashes
from test_tflow_config import full_config

prepare()
initial_hashes = source_hashes()
cases = [('tone-air-user', 'aldes-tone-air', False, 3), ('tone-air-developer', 'aldes-tone-air', True, 6),
         ('aquaair-user', 'aldes-tone-aquaair', False, 6), ('aquaair-developer', 'aldes-tone-aquaair', True, 3),
         ('aldes-discovery', 'aldes-discovery', False, 0),
         ('tflow-minimal', 'aldes-tflow', False, 0), ('tflow-all-entities', 'aldes-tflow', False, 0),
         ('tflow-nano-no-vmc', 'aldes-tflow', False, 0)]
for label, model, developer, zones in cases:
    data = config(model, developer, zones)
    if label == 'tflow-all-entities': data = full_config()
    if label == 'tflow-nano-no-vmc': data['substitutions'].update(model='NANO', integrated_vmc='false')
    if label == 'tone-air-developer':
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
        # Parallel builds may print the actual error long before the final lines.
        print(log.read_text()); raise SystemExit(result.returncode)
    generated = (ROOT / 'build/compile-validation/src/main.cpp').read_text()
    registrations = '\n'.join(line for line in generated.splitlines() if 'App.register_' in line)
    assert 'ESPHOME_PSTR("Debug K1' not in registrations
    for name in ('Top version', 'Program A schedule', 'Outside temperature', 'Unknown 0x21 83', 'Report: System information (0x20)'):
        assert (f'ESPHOME_PSTR("{name}")' in registrations) == developer, name
    if model in ('aldes-discovery', 'aldes-tflow'):
        cls = 'TFlowUSB' if model == 'aldes-tflow' else 'DiscoveryUSB'
        assert f'aldes_usb::{cls}();' in generated
        assert 'aldes_usb::AldesUSB' not in generated and 'ZoneClimate' not in generated
    else:
        assert f'set_model_aqua({str(model == "aldes-tone-aquaair").lower()})' in generated
    assert 'set_experimental_report21_sensor' not in generated
    defines = (ROOT / 'build/compile-validation/src/esphome/core/defines.h').read_text()
    tone = model not in ('aldes-discovery', 'aldes-tflow')
    assert ('#define USE_DATETIME_DATETIME' in defines) == tone
    assert ('#define ESPHOME_ENTITY_DATETIME_COUNT' in defines) == tone
    if tone:
        assert '#define ESPHOME_ENTITY_DATETIME_COUNT 2' in defines
    assert ('#define USE_ALDES_USB_DISCOVERY' in defines) == (model == 'aldes-discovery')
    assert ('#define USE_ALDES_USB_TFLOW_TX' in defines) == (model == 'aldes-tflow')
    assert ('#define USE_ALDES_USB_TFLOW' in defines) == (model == 'aldes-tflow')
    assert ('#define USE_ALDES_USB_APPLICATION_TX' in defines) == (model not in ('aldes-discovery', 'aldes-tflow'))
    # Validate the actual driver's macro environment without ESPHome's PCH.
    # A successful linked build alone can hide a missing defines.h include.
    database = json.loads((ROOT / 'build/compile-validation/build/compile_commands.json').read_text())
    if not tone:
        assert not any('/components/datetime/' in row['file'] for row in database)
    entry = next(row for row in database if row['file'].endswith('/aldes_usb/usb_transport.cpp'))
    arguments = iter(shlex.split(entry['command']))
    command = []
    for argument in arguments:
        if argument in ('-include', '-o'):
            next(arguments)
        elif argument != '-c':
            command.append(argument)
    preprocessed = subprocess.run(command + ['-E', '-dM'], cwd=entry['directory'], capture_output=True, text=True)
    assert preprocessed.returncode == 0, preprocessed.stderr
    for macro, expected in (
        ('USE_ALDES_USB_DISCOVERY', model == 'aldes-discovery'),
        ('USE_ALDES_USB_TFLOW', model == 'aldes-tflow'),
        ('USE_ALDES_USB_TFLOW_TX', model == 'aldes-tflow'),
        ('USE_ALDES_USB_APPLICATION_TX', model not in ('aldes-discovery', 'aldes-tflow')),
    ):
        assert (f'#define {macro}' in preprocessed.stdout) == expected, macro
    for retired in ('NavigationTestButton', 'Page22Button', 'Page23Button', 'RewriteSetpointButton', 'ExperimentalK6Button'):
        assert retired not in generated
    assert source_hashes() == initial_hashes
    print(f'PASS compile/codegen: {label}', flush=True)
(OUTPUT / 'compiled-source-sha256.json').write_text(json.dumps(initial_hashes, indent=2)+'\n')
print(f'PASS: {len(cases)} ESP32-S3/ESP-IDF configurations; no upload')
