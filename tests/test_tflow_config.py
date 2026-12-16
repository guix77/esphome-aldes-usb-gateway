"""T.Flow schema, packages and actual generated registrations; no uploads."""
import ast
import copy
import re
import subprocess
from package_configs import ROOT, prepare, config, write, validate, tflow_configs, tflow_reference, check_restart_button, check_equipment_device

def registries():
    nodes = ast.parse((ROOT / 'components/aldes_usb/__init__.py').read_text()).body
    result = {}
    for node in nodes:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
            key = node.targets[0].id
            if key in ('TFLOW_SENSORS', 'TFLOW_FLAGS'):
                result[key] = ast.literal_eval(node.value)
    return result

if __name__ == '__main__':
    prepare()
    data = config('tflow')
    resolved = validate('tflow-hygro-plus-fan-user', data)
    assert resolved['aldes_usb']['profile'] == 'TFLOW'
    assert not any(resolved.get(key) for key in ('time', 'switch', 'climate'))
    check_restart_button(resolved)
    assert resolved['aldes_usb']['model'] == 'HYGRO_PLUS'
    assert resolved['aldes_usb']['integrated_vmc'] is True
    assert {'target_temperature', 'operating_mode', 'comfort_days', 'vacation_days'} <= resolved['aldes_usb'].keys()
    for key in ('vmc_temperature', 'vmc_energy', 'ventilation_flow', 'ventilation_speed', 'filter_wear'):
        assert key in resolved['aldes_usb']
    assert 'state_class' not in resolved['aldes_usb']['hp_energy']
    for key, value in {
        'model':'TONE_AIR', 'developer_mode':True, 'automatic_recovery':True,
        'secondary_polling':{'enabled':True}, 'energy_poll_interval':'15min',
        'zones':[{'zone':1}], 'air_mode':{'name':'bad'}, 'ecs_mode':{'name':'bad'},
        'secondary':{}, 'time_id':'unused', 'pac_identity':'bad',
        'ack_21':{'name':'bad'}, 'pong_13':{'name':'bad'}, 'clear_vacation':{'name':'bad'},
        'report_system_information':{'name':'bad'}, 'reset_usb':{'name':'bad'},
        'reconnect_usb':{'name':'bad'}, 'recovery_switch':{'name':'bad'},
        'writes_enabled':True, 'raw_logging':False,
    }.items():
        invalid = copy.deepcopy(data); invalid['aldes_usb'] = {key:value}
        validate('tflow-reject-' + key, invalid, False)
    invalid = config('tflow'); invalid['packages']['developer'] = '__INCLUDE__packages/tone-developer.yaml'
    validate('tflow-reject-tone-developer', invalid, False)
    for logger in ({'level':'INFO'}, {'level':'DEBUG','initial_level':'INFO'},
                   {'level':'DEBUG','logs':{'aldes_usb':'WARN'}},
                   {'hardware_uart':'USB_CDC'}, {'hardware_uart':'USB_SERIAL_JTAG'}):
        invalid = copy.deepcopy(data); invalid['logger'] = logger
        validate('tflow-reject-logger', invalid, False)
    for values in ({'model': 'INVALID'}, {'integrated_vmc': 'invalid'}):
        invalid = copy.deepcopy(data);invalid['substitutions'].update(values)
        validate('tflow-invalid-' + next(iter(values)), invalid, False)
    invalid = copy.deepcopy(data);invalid['substitutions']['integrated_vmc']='false'
    invalid['aldes_usb']={'vmc_temperature':{'name':'Invalid ventilation'}}
    validate('tflow-no-vmc-reject-entity', invalid, False)
    # Resolve the public reference against this checkout before its release tag exists.
    reference = tflow_reference()
    version = (ROOT / 'VERSION').read_text().strip()
    assert reference['packages']['gateway'] == f'github://guix77/esphome-aldes-usb-gateway/packages/tflow.yaml@v{version}'
    assert 'component_source' not in reference['substitutions']
    reference['packages'] = {'gateway':'__INCLUDE__packages/tflow.yaml'}
    validate('tflow-hygro-plus-fan-user-reference', reference)
    r = registries()
    developer_keys = {'state_raw', 'counter_1_raw', 'counter_2_raw', 'off_peak_input_raw',
                      'comp_c', 'comp_r', 'dp_raw', 'hp_active_raw'}
    vmc_keys = {'vmc_temperature', 'vmc_energy', 'ventilation_flow', 'ventilation_speed', 'filter_wear'}
    for label, data, developer in tflow_configs():
        model = data['substitutions']['model']
        vmc = data['substitutions']['integrated_vmc'] == 'true'
        resolved_variant = validate(label, data)
        check_equipment_device(resolved_variant)
        a = resolved_variant['aldes_usb']
        for key in ('heating_mode_code', 'software', *(('ventilation_flow',) if vmc else ())):
            assert a[key]['disabled_by_default'] == (not developer), key
        for key, entity in a['diagnostics'].items():
            assert entity['disabled_by_default'] == (not developer and key not in ('status', 'last_command', 'usb_mounted', 'data_available')), key
        assert a['model'] == model and a['integrated_vmc'] == vmc
        assert resolved_variant['esphome']['name'] == 'aldes-tflow'
        assert resolved_variant['esphome']['name_add_mac_suffix'] is False
        assert resolved_variant['esphome']['friendly_name'] == 'Aldes Gateway'
        expected_sensors = set(r['TFLOW_SENSORS']) - (set() if developer else developer_keys) - (set() if vmc else vmc_keys)
        assert set(r['TFLOW_SENSORS']) & a.keys() == expected_sensors
        assert set(r['TFLOW_FLAGS']) <= a.keys()
        for key in developer_keys:
            if developer:
                entity = a[key]
                assert entity['entity_category'] == 'diagnostic' and not entity['disabled_by_default']
                assert not any(entity.get(k) for k in ('unit_of_measurement', 'device_class', 'state_class'))
                assert entity['accuracy_decimals'] == (1 if key in ('comp_c', 'comp_r') else 0)
        build = ROOT / 'build/entity-validation' / label
        data['esphome'] = {'build_path':str(build)}
        path = write(label, data)
        result = subprocess.run(['esphome','compile',str(path),'--only-generate'], capture_output=True,text=True)
        assert result.returncode == 0, result.stderr + result.stdout
        generated = (build / 'src/main.cpp').read_text()
        registrations = [line for line in generated.splitlines() if 'App.register_' in line]
        disabled = {re.search(r'ESPHOME_PSTR\("([^"]+)"\)', line).group(1) for line in registrations if 'disabled_by_default' in line}
        expected_disabled = {'Heating mode code', 'Software raw hex', 'RX bytes', 'USB capture status',
                             'Last T.Flow report age', 'Valid T.Flow reports', 'Rejected T.Flow candidates', 'Abandoned T.Flow fragments'}
        if vmc: expected_disabled.add('Ventilation flow without confirmed unit')
        assert disabled == (set() if developer else expected_disabled), disabled
        defines = (build / 'src/esphome/core/defines.h').read_text()
        assert 'aldes_usb::TFlowUSB();' in generated
        for forbidden in ('aldes_usb::AldesUSB', 'ZoneClimate', 'AckButton', 'PongButton', 'AcquisitionButton',
                          'App.register_switch', 'App.register_climate'):
            assert forbidden not in generated, forbidden
        check_restart_button(resolved_variant, generated)
        assert 'aldes_usb::TFlowNumber();' in generated
        assert 'aldes_usb::TFlowModeSelect();' in generated
        assert 'set_step(0.5f)' in generated
        assert 'set_min_value(50)' in generated
        # Check each actual sensor slot, including all eight optional raw diagnostics.
        for index, key in enumerate(r['TFLOW_SENSORS']):
            assert bool(re.search(rf'tflow_gateway->set_sensor\({index},', generated)) == (key in expected_sensors), key
        assert '#define USE_ALDES_USB_TFLOW' in defines and '#define USE_ALDES_USB_APPLICATION_TX' not in defines
        print('PASS generated T.Flow registrations:', label)
    for profile in ('tone-air', 'tone-aquaair'):
        data=config(profile)
        build=ROOT / 'build/entity-validation' / (profile + '-tflow-isolation')
        data['esphome']={'build_path':str(build)}
        path=write(profile + '-tflow-isolation',data)
        result=subprocess.run(['esphome','compile',str(path),'--only-generate'],capture_output=True,text=True)
        assert result.returncode==0,result.stderr+result.stdout
        generated=(build / 'src/main.cpp').read_text()
        defines=(build / 'src/esphome/core/defines.h').read_text()
        assert 'aldes_usb::TFlow' not in generated
        assert '#define USE_ALDES_USB_TFLOW' not in defines
        assert '#define USE_NUMBER' not in defines
        assert '#define USE_ALDES_USB_APPLICATION_TX' in defines
        print('PASS T.Flow codegen isolation:',profile)
    print('PASS T.Flow schema, package and code generation')
