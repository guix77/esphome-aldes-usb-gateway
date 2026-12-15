"""Validate schema boundaries from the same packages used by real devices."""
import copy
import re
import subprocess
import yaml
from package_configs import ROOT as root, Loader, prepare, config, write

prepare()
path = write('schema-developer-source', config('tone-aquaair', True, 6))
result = subprocess.run(['esphome', 'config', str(path)], capture_output=True, text=True)
if result.returncode: raise AssertionError(result.stderr + result.stdout)
base = yaml.load(result.stdout, Loader=Loader)
def plain(value):
    if isinstance(value, dict): return {k: plain(v) for k, v in value.items()}
    if isinstance(value, list): return [plain(v) for v in value]
    if isinstance(value, str): return re.sub(r'\x1b\[[0-9;]*m', '', value).replace('\\033[8m', '').replace('\\033[28m', '')
    return value
base = plain(base)
assert base["aldes_usb"]["installation_id"]["entity_category"] == "diagnostic"
assert base["aldes_usb"]["installation_id"]["disabled_by_default"] is False
assert base["aldes_usb"]["heating_setback"]["disabled_by_default"] is False
assert "unit_of_measurement" not in base["aldes_usb"]["installation_id"]
assert "state_class" not in base["aldes_usb"]["installation_id"]
assert base["aldes_usb"]["ecs_level"]["unit_of_measurement"] == "/5"
assert base["aldes_usb"]["ecs_level"]["accuracy_decimals"] == 0
# Resolved configuration has absolute build path from the container; this is build-only.
cases = []
def case(name, expected, change):
    value = copy.deepcopy(base)
    change(value)
    value["aldes_usb"].setdefault("id", base["aldes_usb"]["id"])
    cases.append((name, expected, value))

case('developer package', True, lambda c: None)
case('standard rejects DHW heating', False, lambda c: c.update(aldes_usb={'model':'TONE_AQUAAIR','dhw_heating':{'name':'forbidden'}}))
case('AIR rejects DHW heating', False, lambda c: c.update(aldes_usb={'developer_mode':True,'model':'TONE_AIR','dhw_heating':{'name':'wrong model'}}))
case('standard rejects continuous monitoring', False, lambda c: c.update(aldes_usb={'continuous_technical_monitoring':{'name':'forbidden'}}))
case('continuous monitoring cannot restore on', False, lambda c: c['aldes_usb']['continuous_technical_monitoring'].update(restore_mode='RESTORE_DEFAULT_ON'))
case('continuous monitoring cannot invert', False, lambda c: c['aldes_usb']['continuous_technical_monitoring'].update(inverted=True))
for suffix in ('25_26', '27_28', '29_30', '31_32', '65_66', '67_68', '69_70', '71_72', '83', '86'):
    key='unknown_'+suffix
    case('obsolete '+key,False,lambda c,key=key:c['aldes_usb'].update({key:{'name':'obsolete'}}))

for key in ('unknown_22_39_40','unknown_24_41_42','unknown_24_43_44','unknown_24_51_52','unknown_24_53_54','unknown_24_59_60','unknown_24_67_68'):
    case('removed '+key,False,lambda c,key=key:c['aldes_usb'].update({key:{'name':'obsolete'}}))

for key in ('unknown_20_7_8','unknown_21_74','unknown_24_25_26','unknown_24_27_28'):
    case('standard rejects '+key,False,lambda c,key=key:c.update(aldes_usb={key:{'name':'forbidden'}}))
for key in ('unknown_24_61_62','unknown_24_63_64','unknown_24_29_30','unknown_24_31_32','unknown_24_33_34','unknown_24_35_36'):
    case('AquaAIR rejects '+key,False,lambda c,key=key:c['aldes_usb'].update({key:{'name':'wrong model'}}))
for key in ('unknown_24_51_52','unknown_24_53_54','unknown_24_59_60','unknown_24_67_68'):
    case('AIR rejects '+key,False,lambda c,key=key:c.update(aldes_usb={'developer_mode':True,'model':'TONE_AIR',key:{'name':'wrong model'}}))

for key in ('unknown_75_76','experimental_k1_plus','experimental_k1_minus','technical_poll_interval','technical_monitoring_duration','secondary_polling'):
    case('removed '+key,False,lambda c,key=key:c['aldes_usb'].update({key:{}}))
for key in ('reconnect_usb','reset_usb'):
    case('removed '+key,False,lambda c,key=key:c['aldes_usb'].update({key:{'name':'removed'}}))
for key in ('device_descriptors','configuration_descriptors','string_descriptors','get_line_coding',
            'set_line_coding','set_control_line_state','send_break','report_age','invalid_frames',
            'recovery_attempts','report24_age','report26_age','command_pending','report21_fresh'):
    case('removed diagnostic '+key,False,lambda c,key=key:c['aldes_usb']['diagnostics'].update({key:{'name':'removed'}}))

case('vacation requires time', False, lambda c: c['aldes_usb'].pop('time_id'))
case('clock synchronization removed', False, lambda c: c['aldes_usb'].update(sync_clock={'name':'Synchronize clock'}))
case('old combined vacation removed', False, lambda c: c['aldes_usb'].update(vacation={'name':'obsolete'}))
case('technical interval too short', False, lambda c: c['aldes_usb'].update(secondary_polling={'technical_interval':'1min'}))
case('AquaAIR automatic acquisition rejected', False, lambda c: c['aldes_usb'].update(secondary_polling={'enabled':True}))
case('shared probes on AquaAIR', True, lambda c: c['aldes_usb']['secondary'].update(air_coil_th5_temperature={'name':'probe'}))
for key in ('gas_temperature','outside_exchanger_temperature','compressor_outlet_temperature'):
    case('removed secondary '+key,False,lambda c,key=key:c['aldes_usb']['secondary'].update({key:{'name':'obsolete'}}))
for key in ('hp_temperature','dhw_exchanger_pressure','dhw_liquid_line_th4_temperature','valve_12_target_angle','valve_14_target_angle','valve_12_actual_angle','valve_14_actual_angle'):
    case('AquaAIR-only '+key,False,lambda c,key=key:c.update(aldes_usb={'developer_mode':True,'model':'TONE_AIR','secondary':{key:{'name':'wrong model'}}}))
case('inverted limits', False, lambda c: c['aldes_usb'].update(fallback_temperature_limits={'heating_min':25,'heating_max':24}))
case('fractional limits', False, lambda c: c['aldes_usb'].update(fallback_temperature_limits={'heating_min':16.1}))
case('removed PAC identity', False, lambda c: c['aldes_usb'].update(pac_identity='old'))
case('standard heating setback', True, lambda c: c.update(aldes_usb={'heating_setback':{'name':'Active heating setback'}}))
case('standard household composition', True, lambda c: c.update(aldes_usb={'model':'TONE_AQUAAIR','household_composition':{'name':'Household composition'}}))
case('AIR rejects household composition', False, lambda c: c.update(aldes_usb={'model':'TONE_AIR','household_composition':{'name':'Household composition'}}))
case('removed unknown_21_83', False, lambda c: c['aldes_usb'].update(unknown_21_83={'name':'obsolete'}))
case('passive minimal' , True, lambda c: c.update(aldes_usb={}))
for key in ('navigation_test','advance_page22','advance_page23','rewrite_current_setpoint','experimental_k6_16','experimental_k6_zero','active_temperature_setback','valve_routing'):
    case('removed '+key,False,lambda c,key=key:c['aldes_usb'].update({key:{'name':'obsolete'}}))
for key in ('unknown_21_25_26','unknown_21_27_28','unknown_21_29_30','unknown_21_31_32','unknown_21_65_66','unknown_21_67_68','unknown_21_69_70','unknown_21_71_72','unknown_21_83','unknown_21_86','report_system_information','ack_21'):
    def forbidden(c, key=key):
        c['aldes_usb']={'developer_mode':False,key:{'name':'forbidden'}}
    case('standard rejects '+key,False,forbidden)
for key in ('top_version','heating_minimum','peak_energy_tariff','program_a_schedule','outside_temperature','valve_12_target_angle','nominal_outlet_air_speed','outlet_open_area_10'):
    case('standard rejects secondary '+key,False,lambda c,key=key:c.update(aldes_usb={'secondary':{key:{'name':'forbidden'}}}))
case('standard rejects raw traces',False,lambda c:c.update(aldes_usb={'raw_logging':True}))
case('standard rejects periodic technical acquisition',False,lambda c:c.update(aldes_usb={'secondary_polling':{'enabled':True}}))
case('standard rejects debug diagnostics',False,lambda c:c.update(aldes_usb={'diagnostics':{'rx_packets':{'name':'forbidden'}}}))
case("zero zone", False, lambda c: c["aldes_usb"]["zones"].append({"zone": 0}))
case("removed diagnostic mode", False, lambda c: c["aldes_usb"].update(diagnostic_mode=True))
case("native tinyusb coexistence", True, lambda c: None)
case("native CDC coexistence", True, lambda c: None)
case("USB host conflict", False, lambda c: c.update(usb_host={}))
case("CDC console conflict", False, lambda c: c["logger"].update(hardware_uart="USB_CDC"))
case("JTAG PHY conflict", False, lambda c: c["logger"].update(hardware_uart="USB_SERIAL_JTAG"))
case("D- pin conflict", False, lambda c: c.update(binary_sensor=[{"platform":"gpio", "name":"Conflicting pin", "pin":19}]))
case("D+ pin conflict", False, lambda c: c.update(output=[{"platform":"gpio", "id":"conflicting_pin", "pin":20}]))
case("reference S2 PSRAM rejected", False, lambda c: c["esp32"].update(board="esp32-s2-saola-1", variant="esp32s2"))
case("Arduino unsupported", False, lambda c: c["esp32"].update(framework={"type":"arduino"}))


checked = 0
for name, expected, value in cases:
    if __import__("sys").argv[1:] and name not in __import__("sys").argv[1:]:
        continue
    checked += 1
    path = write('schema-case', value)
    result = subprocess.run(['esphome','config',str(path)],capture_output=True,text=True)
    if (result.returncode == 0) != expected:
        raise AssertionError(f'{name}: expected valid={expected}\n{result.stderr}\n{result.stdout}')
    print(f'PASS YAML: {name}',flush=True)
print(f'PASS: {checked} schema cases')
