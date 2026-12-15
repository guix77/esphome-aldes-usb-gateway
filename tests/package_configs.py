"""Isolated package fixtures using the checkout, never a future release tag."""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import yaml

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / 'build/package-validation'

class Loader(yaml.SafeLoader):
    pass

Loader.add_constructor('!secret', lambda loader, node: {
    'wifi_ssid': 'ALDES_BUILD_ONLY', 'wifi_password': 'not-a-real-wifi-password',
    'api_encryption_key': 'AQIDBAUGBwgJCgsMDQ4PEBESExQVFhcYGRobHB0eHyA=',
    'ota_password': 'not-a-real-ota-password',
}[loader.construct_scalar(node)])
Loader.add_constructor('!include', lambda loader, node: loader.construct_scalar(node))
Loader.add_constructor('!lambda', lambda loader, node: loader.construct_scalar(node))

def source_hashes():
    paths = [p for p in (ROOT / 'components/aldes_usb').glob('*') if p.is_file()]
    paths += list((ROOT / 'packages').glob('*.yaml'))
    paths += list((ROOT / 'firmware').glob('*.yaml'))

    paths = [p for p in paths if p.name != 'secrets.yaml' and not p.name.startswith('validation-')]
    paths += [ROOT / 'VERSION']
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(paths)}

def prepare():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    target = OUTPUT / 'packages'
    # Mirror the checkout: stale files can hide a broken include after a rename.
    if target.exists():
        shutil.rmtree(target)
    shutil.copytree(ROOT / 'packages', target)
    path = target / 'base.yaml'
    common = yaml.safe_load(path.read_text())
    common['external_components'] = [{'source': {'type': 'local', 'path': str(ROOT / 'components')}, 'components': ['aldes_usb']}]
    path.write_text(yaml.safe_dump(common, sort_keys=False))
    return OUTPUT

def config(model, developer=False, zones=3):
    data = yaml.load((ROOT / f'{model}.yaml').read_text(), Loader=Loader)
    data['packages'] = {'gateway': f'__INCLUDE__packages/{model}.yaml'}
    if model not in ('discovery', 'tflow'):
        data['substitutions']['zone_count'] = str(zones)
    if developer:
        package = 'tflow-developer' if model == 'tflow' else 'tone-developer'
        data['packages']['developer'] = f'__INCLUDE__packages/{package}.yaml'
    return data

def tflow_reference(developer=False):
    data = yaml.load((ROOT / 'firmware/tflow.yaml').read_text(), Loader=Loader)
    if developer:
        version = (ROOT / 'VERSION').read_text().strip()
        data['packages']['developer'] = f'github://guix77/esphome-aldes-usb-gateway/packages/tflow-developer.yaml@v{version}'
    return data

def tflow_configs(remote=False):
    """Real packages with explicit hardware settings, independent of test labels."""
    for variant, model, vmc in (
        ('hygro-plus-fan', 'HYGRO_PLUS', True),
        ('hygro-plus', 'HYGRO_PLUS', False),
        ('nano-fan', 'NANO', True),
        ('nano', 'NANO', False),
    ):
        for developer in (False, True):
            data = tflow_reference(developer) if remote else config('tflow', developer)
            data['substitutions'].update(model=model, integrated_vmc=str(vmc).lower())
            yield f'tflow-{variant}-{"developer" if developer else "user"}', data, developer

def write(label, data):
    path = OUTPUT / f'{label}.yaml'
    text = yaml.safe_dump(data, allow_unicode=True, sort_keys=False)
    text = text.replace('__INCLUDE__', '!include ')
    path.write_text(text)
    return path

def validate(label, data, expected=True):
    path = write(label, data)
    result = subprocess.run(['esphome', 'config', str(path)], capture_output=True, text=True)
    if (result.returncode == 0) != expected:
        raise AssertionError(f'{label}: expected valid={expected}\n{result.stdout}\n{result.stderr}')
    print(f'PASS package: {label}', flush=True)
    return yaml.load(result.stdout, Loader=Loader) if expected else None

def check_restart_button(resolved, generated=None):
    restart, = resolved['button']
    assert restart['platform'] == 'restart' and restart['name'] == 'Restart'
    assert restart['entity_category'] == 'config' and restart['device_class'] == 'restart'
    assert 'device_id' not in restart
    if generated is not None:
        registration, = [line for line in generated.splitlines() if 'App.register_button(' in line]
        assert 'ESPHOME_PSTR("Restart")' in registration
        assert 'category:config' in registration and 'dc:restart' in registration

def check_equipment_device(resolved):
    """Check physical equipment ownership, independently of entity category."""
    if resolved['aldes_usb'].get('profile') == 'DISCOVERY':
        assert not resolved['esphome']['devices']
        return
    assert resolved['esphome']['friendly_name'] == 'Aldes Gateway'
    device, = resolved['esphome']['devices']
    assert device['id'] == 'aldes_equipment' and device['relation'] == 'via'
    assert device['name']
    gateway_keys = {'diagnostics', 'last_message', 'recovery_switch',
                    'continuous_technical_monitoring'}
    def check(value, path=()):
        if isinstance(value, dict):
            if 'name' in value:
                gateway = path[0] in gateway_keys or path[0].startswith(('report_', 'pong_', 'ack_'))
                assert value.get('device_id') == (None if gateway else 'aldes_equipment'), path
            else:
                for key, child in value.items():
                    check(child, (*path, key))
        elif isinstance(value, list):
            for child in value:
                check(child, path)
    check(resolved['aldes_usb'])
    for update in resolved.get('update', []):
        assert 'device_id' not in update

def check_heating_setback(a, developer=False):
    setback = a['heating_setback']
    assert setback['name'] == 'Active heating setback' and setback['unit_of_measurement'] == '°C'
    assert setback['entity_category'] == 'diagnostic' and setback['disabled_by_default'] == (not developer)
    assert setback['accuracy_decimals'] == 1 and setback['state_class'] == 'measurement'
    assert setback['icon'] == 'mdi:thermometer'
    assert 'unknown_75_76' not in a

if __name__ == '__main__':
    prepare()
    count = 0
    for model in ('tone-air', 'tone-aquaair'):
        for developer in (False, True):
            for zones in (0, 1, 3, 6):
                result = validate(f'{model}-{"developer" if developer else "user"}-zones{zones}', config(model, developer, zones))
                a = result['aldes_usb']
                check_equipment_device(result)
                assert result['esphome']['name'] == f'aldes-{model}-{zones}'
                assert result['esphome']['name_add_mac_suffix'] is True
                assert result['esp32']['framework']['advanced']['flash_chip'] == 'generic'
                assert a['model'] == ('TONE_AIR' if model == 'tone-air' else 'TONE_AQUAAIR') and len(a['zones']) == zones
                assert a['automatic_recovery'] is True
                assert 'secondary_polling' not in a
                assert a['energy_poll_interval'] == '1h'
                assert a['developer_mode'] == developer
                check_heating_setback(a, developer)
                raw = {k: v for k, v in a.items() if k.startswith(('unknown_20_', 'unknown_21_', 'unknown_22_', 'unknown_24_'))}
                assert len(raw) == ((36 if model == 'tone-air' else 30) if developer else 0)
                assert 'unknown_21_83' not in a
                assert ('household_composition' in a) == (model == 'tone-aquaair')
                if model == 'tone-aquaair':
                    household = a['household_composition']
                    assert household['name'] == 'Household composition'
                    assert household['entity_category'] == 'diagnostic'
                    assert household['disabled_by_default'] == (not developer)
                assert ('continuous_technical_monitoring' in a) == developer
                if developer:
                    assert a['continuous_technical_monitoring']['restore_mode'] == 'ALWAYS_OFF'
                for key, entity in raw.items():
                    assert entity['entity_category'] == 'diagnostic' and not entity['disabled_by_default']
                    assert entity['accuracy_decimals'] == 0
                    assert not any(entity.get(k) for k in ('unit_of_measurement','device_class','state_class'))
                if developer:
                    assert a['unknown_24_27_28']['name'] == 'Unknown 0x24 27-28'
                    assert ('unknown_24_61_62' in raw) == (model == 'tone-air')
                    assert ('unknown_24_63_64' in raw) == (model == 'tone-air')
                    for off in (29,31,33,35):
                        assert (f'unknown_24_{off}_{off+1}' in raw) == (model == 'tone-air')
                    assert 'unknown_24_75_76' in raw
                    assert not {'unknown_24_41_42','unknown_24_43_44','unknown_24_51_52','unknown_24_53_54','unknown_24_59_60','unknown_24_67_68'} & raw.keys()
                    secondary=a['secondary']
                    for key in ('valve_12_target_angle', 'valve_14_target_angle', 'valve_12_actual_angle', 'valve_14_actual_angle'):
                        assert (key in secondary) == (model == 'tone-aquaair')
                        if key in secondary:
                            entity=secondary[key]
                            assert entity['unit_of_measurement']=='°' and entity['accuracy_decimals']==0
                            assert entity['state_class']=='measurement' and entity['entity_category']=='diagnostic'
                            assert not entity['disabled_by_default'] and not entity.get('device_class')
                    assert 'unknown_22_39_40' not in a
                    for key in ('nominal_outlet_air_speed','high_outlet_air_speed'):
                        assert secondary[key]['unit_of_measurement']=='m/s' and secondary[key]['accuracy_decimals']==1
                    for stem in ('outlet_open_area','outlet_closed_area','outlet_size'):
                        for slot in range(1,11):
                            entity=secondary[f'{stem}_{slot}']
                            assert entity['accuracy_decimals']==0 and entity['entity_category']=='diagnostic'
                            assert not entity['disabled_by_default']
                            assert not any(entity.get(k) for k in ('unit_of_measurement','device_class','state_class'))
                    assert secondary['intermediate_airflow']['unit_of_measurement']=='m³/h'
                    assert secondary['intermediate_static_pressure']['unit_of_measurement']=='Pa'
                    assert secondary['configured_outlet_count']['accuracy_decimals']==0
                    assert {'air_coil_th5_temperature','air_coil_th6_temperature','gas_line_th3_temperature','outdoor_exchanger_thor1_temperature'} <= secondary.keys()
                    assert not {'gas_temperature','outside_exchanger_temperature','compressor_outlet_temperature'} & secondary.keys()
                    if model == 'tone-aquaair':
                        pressure=secondary['dhw_exchanger_pressure']
                        assert pressure['unit_of_measurement']=='bar' and pressure['device_class']=='pressure'
                        assert pressure['state_class']=='measurement' and pressure['entity_category']=='diagnostic'
                        assert not pressure['disabled_by_default']
                        assert {'dhw_liquid_line_th4_temperature','hp_temperature'} <= secondary.keys()
                    for key in ('compressor_target_frequency','compressor_frequency'):
                        entity = a['secondary'][key]
                        assert entity['unit_of_measurement'] == 'Hz' and entity['device_class'] == 'frequency'
                        assert entity['state_class'] == 'measurement' and entity['entity_category'] == 'diagnostic'
                        assert not entity['disabled_by_default']
                normal_enabled = {"usb_mounted", "data_available", "active_page", "status"}
                operational = normal_enabled | {"writes_available", "last_command",
                    "frame_errors"}
                assert not a['last_message']['disabled_by_default']
                for key in operational:
                    if key in normal_enabled or key in {"writes_available", "last_command"} or developer:
                        assert a['diagnostics'][key]['disabled_by_default'] == (not developer and key not in normal_enabled), key
                    else:
                        assert key not in a['diagnostics'], key
                assert not a['pac_clock']['disabled_by_default']
                assert ('ecs_mode' in a) == (model == 'tone-aquaair')
                for key, entity in a['secondary'].items():
                    if key.endswith('_cost'):
                        assert entity['state_class'] == 'total' and entity.get('entity_category') != 'diagnostic'
                        assert entity['disabled_by_default'] is False
                    if key.endswith('_energy'): assert entity['state_class'] == 'total_increasing'
                count += 1
    shutil.copytree(ROOT / 'firmware', OUTPUT / 'firmware', dirs_exist_ok=True)
    for developer in (False, True):
        data = config('tone-air', developer)
        data['packages'].pop('gateway')
        data['packages'] = {'web': '__INCLUDE__packages/distribution.yaml', **data['packages']}
        data['substitutions']['device_name'] = 'aldes-tone-air'
        result = validate(f'web-tone-air-{"developer" if developer else "user"}-diagnostics', data)
        a = result['aldes_usb']
        check_equipment_device(result)
        normal_enabled = {"usb_mounted", "data_available", "active_page", "status"}
        operational = normal_enabled | {"writes_available", "last_command",
            "frame_errors"}
        assert not a['last_message']['disabled_by_default']
        for key in operational:
            if key in normal_enabled or key in {"writes_available", "last_command"} or developer:
                assert a['diagnostics'][key]['disabled_by_default'] == (not developer and key not in normal_enabled), key
            else:
                assert key not in a['diagnostics'], key
        assert not a['pac_clock']['disabled_by_default']
        count += 1
    for bad in (-1, 7):
        validate(f'invalid-zone-count-{bad}', config('tone-air', zones=bad), False); count += 1
    data = config('tone-air')
    data['substitutions'].update(zone_1_name='Living room')
    data.setdefault('aldes_usb', {})
    data['aldes_usb']['secondary'] = {'cooling_cost': {'disabled_by_default': True}}
    result = validate('entity-and-permission-overrides', data)
    assert result['aldes_usb']['zones'][0]['climate']['name'] == 'Living room'
    assert result['aldes_usb']['secondary']['cooling_cost']['disabled_by_default'] is True
    count += 1
    data = config('tone-air', developer=True)
    data['aldes_usb'] = {key: {'disabled_by_default': True}
                         for key in ('installation_id', 'heating_setback')}
    result = validate('developer-explicit-diagnostic-defaults', data)
    assert all(result['aldes_usb'][key]['disabled_by_default']
               for key in ('installation_id', 'heating_setback'))
    count += 1
    data = config('tone-air')
    data['sensor'] = [{'platform': 'template', 'id': 'external_room', 'name': 'External room', 'lambda': 'return 20.0f;'}]
    data['substitutions']['configured_zones'] = [
        {'zone': 1, 'climate': {'name': 'K1'}, 'temperature_sensor': 'external_room'},
        {'zone': 3, 'climate': {'name': 'K3'}}, {'zone': 6, 'temperature': {'name': 'K6 temperature'}}]
    result = validate('sparse-zones-and-external-temperature', data)
    assert [z['zone'] for z in result['aldes_usb']['zones']] == [1, 3, 6]
    count += 1
    data.setdefault('aldes_usb', {})['zones'] = [{'zone': 1}]
    validate('unsafe-list-concatenation-rejected', data, False); count += 1
    data = config('discovery')
    result = validate('discovery', data)
    check_equipment_device(result)
    assert result['esp32']['framework']['advanced']['flash_chip'] == 'generic'
    assert result['aldes_usb']['profile'] == 'DISCOVERY'
    assert result['esphome']['name'] == 'aldes-discovery'
    assert result['esphome']['name_add_mac_suffix'] is True
    assert result['logger']['level'] == 'DEBUG'
    count += 1
    import copy
    forbidden = {'automatic_recovery': False, 'model': 'TONE_AIR',
                 'zones': [], 'secondary_polling': {}, 'energy_poll_interval': '0s',
                 'ack_21': {'name': 'Forbidden ACK'}, 'pong_13': {'name': 'Forbidden Pong'},
                 'experimental_k1_plus': {'name': 'Forbidden write'},
                 'report_system_information': {'name': 'Forbidden acquisition'},
                 'air_mode': {'name': 'Forbidden mode'}, 'developer_mode': False,
                 'raw_logging': False}
    for key, value in forbidden.items():
        invalid = copy.deepcopy(data)
        invalid.setdefault('aldes_usb', {})[key] = value
        validate('discovery-reject-'+key, invalid, False); count += 1
    invalid = copy.deepcopy(data); invalid['logger'] = {'level': 'INFO'}
    validate('discovery-reject-quiet-logger', invalid, False); count += 1
    invalid = copy.deepcopy(data); invalid['logger'] = {'hardware_uart': 'USB_SERIAL_JTAG'}
    validate('discovery-reject-native-console', invalid, False); count += 1
    # Adding a developer package must not silently introduce T.One actions.
    invalid = config('discovery', True)
    validate('discovery-reject-developer-package', invalid, False); count += 1
    (OUTPUT / 'source-sha256.json').write_text(json.dumps(source_hashes(), indent=2)+'\n')
    print(f'PASS: {count} package cases; source is the current checkout')
