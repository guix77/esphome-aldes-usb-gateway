"""T.Flow schema, packages and actual generated registrations; no uploads."""
import ast
import copy
import subprocess
import yaml
from package_configs import ROOT, prepare, config, write, validate, Loader

def registries():
    nodes = ast.parse((ROOT / 'components/aldes_usb/__init__.py').read_text()).body
    result = {}
    for node in nodes:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
            key = node.targets[0].id
            if key in ('TFLOW_SENSORS', 'TFLOW_FLAGS'):
                result[key] = ast.literal_eval(node.value)
    return result

def full_config():
    data = config('aldes-tflow')
    r = registries()
    data['aldes_usb'] = {key: {'name': 'Experimental ' + key} for key in (*r['TFLOW_SENSORS'], *r['TFLOW_FLAGS'])}
    return data

if __name__ == '__main__':
    prepare()
    data = config('aldes-tflow')
    resolved = validate('tflow-package', data)
    assert resolved['aldes_usb']['profile'] == 'TFLOW'
    assert not any(resolved.get(key) for key in ('time', 'button', 'switch', 'climate'))
    assert resolved['aldes_usb']['model'] == 'HYGRO_PLUS'
    assert resolved['aldes_usb']['integrated_vmc'] is True
    assert {'target_temperature', 'operating_mode', 'comfort_days', 'vacation_days'} <= resolved['aldes_usb'].keys()
    for key in ('vmc_temperature', 'vmc_energy', 'ventilation_flow', 'ventilation_speed', 'filter_wear'):
        assert key in resolved['aldes_usb']
    assert 'state_class' not in resolved['aldes_usb']['hp_energy']
    validate('tflow-full', full_config())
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
    validate('tflow-reject-developer', config('aldes-tflow', True), False)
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
    # Validate the user-facing checkout reference as well as root/package fixtures.
    reference = yaml.load((ROOT / 'firmware/aldes-tflow.yaml').read_text(), Loader=Loader)
    assert (ROOT / 'firmware' / reference['substitutions']['component_source']['path']).resolve() == ROOT / 'components'
    assert (ROOT / 'firmware' / reference['packages']['gateway']).resolve() == ROOT / 'packages/aldes-tflow.yaml'
    reference['packages'] = {'gateway':'__INCLUDE__' + str(ROOT / 'packages/aldes-tflow.yaml')}
    reference['substitutions']['component_source']['path'] = str(ROOT / 'components')
    validate('tflow-user-reference', reference)
    scenarios = [('tflow-minimal', config('aldes-tflow')), ('tflow-all-entities', full_config())]
    for model in ('HYGRO_PLUS', 'NANO'):
        for vmc in (True, False):
            variant = config('aldes-tflow')
            variant['substitutions'].update(model=model, integrated_vmc=str(vmc).lower())
            resolved_variant=validate(f'tflow-{model}-vmc{vmc}', variant)
            a=resolved_variant['aldes_usb']
            assert a['model']==model and a['integrated_vmc']==vmc
            for key in ('vmc_temperature','vmc_energy','ventilation_flow','ventilation_speed','filter_wear'):
                assert (key in a)==vmc
            scenarios.append((f'tflow-{model}-vmc{vmc}',variant))
    for label, data in scenarios:
        build = ROOT / 'build/entity-validation' / label
        data['esphome'] = {'build_path':str(build)}
        path = write(label, data)
        result = subprocess.run(['esphome','compile',str(path),'--only-generate'], capture_output=True,text=True)
        assert result.returncode == 0, result.stderr + result.stdout
        generated = (build / 'src/main.cpp').read_text()
        defines = (build / 'src/esphome/core/defines.h').read_text()
        assert 'aldes_usb::TFlowUSB();' in generated
        for forbidden in ('aldes_usb::AldesUSB', 'ZoneClimate', 'AckButton', 'PongButton', 'AcquisitionButton',
                          'App.register_button', 'App.register_switch', 'App.register_climate'):
            assert forbidden not in generated, forbidden
        assert 'aldes_usb::TFlowNumber();' in generated
        assert 'aldes_usb::TFlowModeSelect();' in generated
        assert 'set_step(0.5f)' in generated
        assert ('set_min_value(50)' if 'NANO' in label else 'set_min_value(45)') in generated
        assert '#define USE_ALDES_USB_TFLOW_TX' in defines
        assert '#define USE_ALDES_USB_TFLOW' in defines and '#define USE_ALDES_USB_APPLICATION_TX' not in defines
        assert '#define USE_ALDES_USB_DISCOVERY' not in defines
        print('PASS generated T.Flow registrations:', label)
    for profile in ('aldes-tone-air', 'aldes-tone-aquaair', 'aldes-discovery'):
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
        assert ('#define USE_ALDES_USB_APPLICATION_TX' in defines)==(profile!='aldes-discovery')
        print('PASS T.Flow codegen isolation:',profile)
    print('PASS T.Flow schema, package and code generation')
