"""Focused InspirAIR schema and profile isolation; no firmware builds or uploads."""
import copy
import subprocess
import yaml
from package_configs import ROOT, Loader, prepare, write, validate, config, check_restart_button, check_equipment_device

prepare()
data = yaml.load((ROOT / 'inspirair.yaml').read_text(), Loader=Loader)
data['packages'] = {'gateway': '__INCLUDE__packages/inspirair.yaml'}
resolved = validate('inspirair-top', data)
check_equipment_device(resolved)
assert resolved['aldes_usb']['profile'] == 'INSPIRAIR'
assert resolved['aldes_usb']['model'] == 'TOP'
assert resolved['aldes_usb']['slave_address'] == 2
assert not any(resolved.get(k) for k in ('climate','number','select','switch','time','datetime'))
check_restart_button(resolved)
for key,value in {
    'model':'SIDE', 'slave_address':0, 'target_temperature':{'name':'bad'},
    'operating_mode':{'name':'bad'}, 'zones':[{'zone':1}], 'ack_21':{'name':'bad'},
    'automatic_recovery':True, 'developer_mode':True, 'integrated_vmc':True,
    'writes_enabled':True, 'secondary':{}, 'energy_poll_interval':'15min',
    'registers':[0x0421], 'framing':'alternative',
}.items():
    bad = copy.deepcopy(data); bad['aldes_usb'] = {key:value}
    validate('inspirair-reject-' + key, bad, False)
for address in (-1,248):
    bad = copy.deepcopy(data); bad['aldes_usb'] = {'slave_address':address}
    validate('inspirair-reject-address-' + str(address), bad, False)
for address in (1,247):
    good = copy.deepcopy(data); good['aldes_usb'] = {'slave_address':address}
    assert validate('inspirair-address-' + str(address), good)['aldes_usb']['slave_address'] == address
for logger in ({'level':'INFO'}, {'hardware_uart':'USB_CDC'}, {'hardware_uart':'USB_SERIAL_JTAG'}):
    bad=copy.deepcopy(data);bad['logger']=logger
    validate('inspirair-reject-logger',bad,False)
# The explicit model is mandatory even outside the reusable package.
bad=copy.deepcopy(resolved);del bad['aldes_usb']['model']
validate('inspirair-require-model',bad,False)
# Resolve the public user reference against this checkout before its tag exists.
reference = yaml.load((ROOT / 'firmware/inspirair.yaml').read_text(), Loader=Loader)
version = (ROOT / 'VERSION').read_text().strip()
assert reference['packages']['gateway'] == f'github://guix77/esphome-aldes-usb-gateway/packages/inspirair.yaml@v{version}'
assert 'component_source' not in reference['substitutions']
reference['packages'] = {'gateway': '__INCLUDE__packages/inspirair.yaml'}
remote_resolved = validate('inspirair-remote-reference', reference)
assert remote_resolved['aldes_usb'] == resolved['aldes_usb']
assert not any(remote_resolved.get(k) for k in ('provisioning','dashboard_import','update'))
for label, fixture in [('inspirair',data), ('inspirair-remote',reference)] + [(p,config(p)) for p in ('tone-air','tone-aquaair','tflow')]:
    build = ROOT / 'build/entity-validation' / (label + '-inspirair-isolation')
    fixture['esphome'] = {'build_path':str(build)}
    path=write(label + '-inspirair-isolation',fixture)
    result=subprocess.run(['esphome','compile',str(path),'--only-generate'],capture_output=True,text=True)
    assert result.returncode == 0,result.stderr+result.stdout
    generated=(build / 'src/main.cpp').read_text()
    defines=(build / 'src/esphome/core/defines.h').read_text()
    assert ('aldes_usb::InspirAIRUSB();' in generated) == label.startswith('inspirair')
    assert ('#define USE_ALDES_USB_INSPIRAIR\n' in defines) == label.startswith('inspirair')
    if label.startswith('inspirair'):
        assert 'ESPHOME_PSTR("RX bytes")' in generated
        assert not any('disabled_by_default' in line for line in generated.splitlines() if 'App.register_' in line)
        for forbidden in ('aldes_usb::AldesUSB','aldes_usb::TFlow','ZoneClimate','AckButton','PongButton',
                          'App.register_climate','App.register_number','App.register_select','App.register_switch'):
            assert forbidden not in generated,forbidden
        check_restart_button(resolved, generated)
        for forbidden in ('USE_ALDES_USB_APPLICATION_TX','USE_ALDES_USB_TFLOW'):
            assert forbidden not in defines
        assert 'set_slave_address(2)' in generated
        for slot in (0,3,4,5,6,7): assert f'set_sensor({slot},' in generated
        for slot in (0,1): assert f'set_identity({slot},' in generated
print('PASS InspirAIR schema and generated profile isolation')
