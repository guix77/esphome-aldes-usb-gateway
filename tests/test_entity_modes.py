"""Check actual registrations, including parity of Web and package entities."""
import re
import subprocess
from package_configs import ROOT, prepare, config, write

prepare()
standard = {}
for model in ('tone-air', 'tone-aquaair'):
    for mode in ('user', 'developer', 'distribution'):
        data = config(model, mode == 'developer', 3)
        if mode == 'distribution':
            source = ROOT / 'build/web-validation/source/firmware' / f'{model}-3.yaml'
            data = {'packages': {'firmware': '__INCLUDE__' + str(source)}}
        build = ROOT / f'build/entity-validation/{model}-{mode}'
        data['esphome'] = {'build_path': str(build)}
        path = write(f'{model}-{mode}', data)
        result = subprocess.run(['esphome', 'compile', str(path), '--only-generate'], capture_output=True, text=True)
        if result.returncode: raise AssertionError(result.stderr + result.stdout)
        generated = (build / 'src/main.cpp').read_text()
        lines = [line for line in generated.splitlines() if 'App.register_' in line]
        # ESPHome normalizes '/' in entity names to UTF-8 fraction slash U+2044.
        entries = {re.search(r'ESPHOME_PSTR\("([^"]+)"\)', line).group(1).replace(r'\342\201\204', '/'): line
                   for line in lines if 'ESPHOME_PSTR(' in line}
        dev = mode == 'developer'
        name = 'Continuous technical monitoring (0x24)'
        assert (name in entries) == dev
        if dev:
            assert 'App.register_switch' in entries[name] and 'category:diagnostic' in entries[name]
            sensor_id = re.search(r'App.register_switch\((\w+),',entries[name]).group(1)
            assert f'gateway->set_continuous_monitoring_switch({sensor_id});' in generated
            assert f'{sensor_id}->set_restore_mode(switch_::SWITCH_ALWAYS_OFF);' in generated
        assert ('DHW heating' in entries) == (dev and model == 'tone-aquaair')
        if dev and model == 'tone-aquaair':
            heating = entries['DHW heating']
            assert 'App.register_binary_sensor' in heating and 'category:diagnostic' in heating
            heating_id = re.search(r'App.register_binary_sensor\((\w+),', heating).group(1)
            assert f'gateway->set_dhw_heating({heating_id});' in generated
        assert 'Unknown 0x21 83' not in entries
        assert ('Household composition' in entries) == (model == 'tone-aquaair')
        if model == 'tone-aquaair':
            household = entries['Household composition']
            assert 'App.register_text_sensor' in household and 'category:diagnostic' in household
            assert ('disabled_by_default' in household) == (not dev)
            household_id = re.search(r'App.register_text_sensor\((\w+),', household).group(1)
            assert f'gateway->set_household_composition({household_id});' in generated
        installation = entries['Installation ID']
        assert 'App.register_text_sensor' in installation and 'category:diagnostic' in installation
        assert ('disabled_by_default' in installation) == (not dev)
        assert 'uom:' not in installation and 'state_class:' not in installation
        installation_sensor = re.search(r'App.register_text_sensor\((\w+),', installation).group(1)
        assert f'gateway->set_installation_id({installation_sensor});' in generated

        raw_calls = re.findall(r'gateway->set_raw_sensor\((\d+), (\d+), (\d+), (\d+), (\w+)\);', generated)
        assert len(raw_calls) == ((27 if model == 'tone-air' else 21) if dev else 0)
        assert sum((page, offset, width) == ('36', '27', '2') for _, page, offset, width, _ in raw_calls) == int(dev)
        for _, page, offset, width, sensor_id in raw_calls:
            name = f'Unknown 0x{int(page):02X} {offset}' + (f'-{int(offset)+1}' if width == '2' else '')
            registration = entries[name]
            assert 'category:diagnostic' in registration and 'disabled_by_default' not in registration
            assert 'uom:' not in registration and 'state_class:' not in registration and 'device_class:' not in registration
            assert f'{sensor_id}->set_accuracy_decimals(0);' in generated
        removed = ('Debug reconnect USB', 'Debug reset USB stack', 'Recovery attempts',
                   'PAC command pending', 'Report 0x21 fresh', 'Report 0x21 age', 'Report 0x24 age',
                   'Report 26 age', 'Invalid frames', 'USB device descriptor requests',
                   'USB configuration descriptor requests', 'USB string descriptor requests',
                   'USB CDC get line coding requests', 'USB CDC set line coding requests',
                   'USB CDC set control line state requests', 'USB CDC send break requests')
        assert not set(removed) & entries.keys()
        for name in ('Air coil TH5 temperature','Air coil TH6 temperature','Gas line TH3 temperature','Outdoor exchanger ThoR1 temperature'):
            assert (name in entries)==dev
        for name in ('HP temperature','DHW liquid line Th4 temperature','DHW exchanger pressure'):
            assert (name in entries)==(dev and model=='tone-aquaair')
        for valve, role, slot in (('1/2','target',81),('1/4','target',82),('1/2','actual',83),('1/4','actual',84)):
            name=f'Three-way valve {valve} {role} angle'
            assert (name in entries)==(dev and model=='tone-aquaair')
            if name in entries:
                sensor_id=re.search(r'App.register_sensor\((\w+),',entries[name]).group(1)
                assert f'gateway->set_secondary_sensor({slot}, {sensor_id});' in generated
                assert 'category:diagnostic' in entries[name] and 'disabled_by_default' not in entries[name]
                assert f'{sensor_id}->set_accuracy_decimals(0);' in generated
        for off in (29,31,33,35):
            assert (f'Unknown 0x24 {off}-{off+1}' in entries)==(dev and model=='tone-air')
        assert not {'Gas temperature','Outside exchanger temperature','Compressor outlet temperature'} & entries.keys()
        for name in ('Nominal outlet air speed','Intermediate airflow','Diff high','Configured outlet count'):
            assert (name in entries)==dev
        for stem in ('Outlet open area','Outlet closed area','Outlet size'):
            for slot in range(1,11):
                name=f'{stem} {slot}'
                assert (name in entries)==dev
                if dev:
                    assert 'uom:' not in entries[name] and 'state_class:' not in entries[name]
        assert 'Unknown 0x22 39-40' not in entries
        assert 'Active heating setback' in entries
        setback_id = re.search(r'App.register_sensor\((\w+),', entries['Active heating setback']).group(1)
        assert f'{setback_id}->set_accuracy_decimals(1);' in generated
        assert 'mdi:thermometer' in entries['Active heating setback']
        assert ('disabled_by_default' in entries['Active heating setback']) == (not dev)
        assert 'category:diagnostic' in entries['Active heating setback']
        assert 'Unknown 75-76' not in entries
        assert 'set_heating_setback(' in generated and 'set_unknown_75_76(' not in generated
        registration = entries['Recovery diagnostic']
        assert 'category:diagnostic' in registration
        assert ('disabled_by_default' in registration) == (not dev)
        recovery_id = re.search(r'App.register_text_sensor\((\w+),', registration).group(1)
        assert f'gateway->set_diagnostic_text(3, {recovery_id});' in generated
        assert 'Device clock' in entries
        clock = entries['Clock out of sync']
        assert 'App.register_binary_sensor' in clock and 'category:diagnostic' in clock and 'dc:problem' in clock
        assert 'disabled_by_default' not in clock
        clock_id = re.search(r'App.register_binary_sensor\((\w+),', clock).group(1)
        assert f'gateway->set_clock_out_of_sync({clock_id});' in generated
        for name in ('Device clock', 'Active report', 'Recovery diagnostic', 'Valid frames', 'Frame errors',
                     'Recognized report interruptions', 'Last valid report age', 'Temperature limits source',
                     'Effective heating minimum', 'Effective heating maximum', 'Effective cooling minimum', 'Effective cooling maximum'):
            assert ('disabled_by_default' in entries[name]) == (not dev), name
        for name in ('Last message', 'USB mounted', 'Data available', 'Protocol status'):
            assert 'disabled_by_default' not in entries[name], name
        assert 'Synchronize clock' not in entries
        for name, slot in (('Compressor target frequency',27),('Compressor frequency',28)):
            assert (name in entries) == dev
            if dev:
                registration = entries[name]
                assert 'category:diagnostic' in registration and 'disabled_by_default' not in registration
                sensor_id = re.search(r'App.register_sensor\((\w+),', registration).group(1)
                assert f'gateway->set_secondary_sensor({slot}, {sensor_id});' in generated
                assert 'uom:Hz' in registration and 'dc:frequency' in registration
                assert f'{sensor_id}->set_state_class(sensor::STATE_CLASS_MEASUREMENT);' in generated
        assert not {'Unknown 0x24 41-42','Unknown 0x24 43-44'} & entries.keys()
        if dev:
            assert 'category:diagnostic' in entries['Unknown 0x21 86']
            assert 'disabled_by_default' not in entries['Unknown 0x21 86']
            assert 'uom:' not in entries['Unknown 0x21 86']
            unknown86_id = re.search(r'App.register_sensor\((\w+),', entries['Unknown 0x21 86']).group(1)
            assert f'{unknown86_id}->set_accuracy_decimals(0);' in generated
            assert f'gateway->set_unknown_86({unknown86_id});' in generated
            required = {'Temperature limits source', 'Automatic recovery',
                        'Debug pong 0x13',
                        'Report: System information (0x20)', 'Report: Tariffs and limits (0x22)',
                        'Report: Weekly schedules (0x23)', 'Report: Switch to technical monitoring (0x24)', 'Report: Switch to normal monitoring (0x21)'}
            required.update(f'Debug ACK 0x{page:02x}' for page in range(0x20,0x29))
            required.update(prefix + limit for prefix in ('', 'Effective ')
                            for limit in ('heating minimum','heating maximum','cooling minimum','cooling maximum'))
            assert {name.lower() for name in required} <= {name.lower() for name in entries}
            disabled = {name for name, line in entries.items() if 'disabled_by_default' in line}
            assert not disabled, (model, mode, disabled)
        for name in ('Top version', 'Program A schedule', 'Outside temperature',
                     'Unknown 0x21 25-26', 'Unknown 0x21 27-28', 'Unknown 0x21 29-30', 'Unknown 0x21 31-32',
                     'Unknown 0x21 65-66', 'Unknown 0x21 67-68', 'Unknown 0x21 69-70', 'Unknown 0x21 71-72',
                     'Unknown 0x21 86', 'Report: System information (0x20)'):
            assert (name in entries) == dev, (model, mode, name)
        energy_names = ('Cooling energy', 'Heating energy', 'Total energy') + (('DHW energy',) if model == 'tone-aquaair' else ())
        cost_names = ('Cooling cost', 'Heating cost', 'Total cost') + (('DHW cost',) if model == 'tone-aquaair' else ())
        assert ('DHW cost' in entries) == (model == 'tone-aquaair')
        for name in cost_names:
            assert ('disabled_by_default' in entries[name]) == (not dev), name
            assert 'category:' not in entries[name] and 'uom:EUR' in entries[name] and 'dc:monetary' in entries[name]
        for name in energy_names:
            assert 'disabled_by_default' not in entries[name] and 'uom:kWh' in entries[name], name
        for name in ('Writes available', 'Last command result'):
            assert ('disabled_by_default' in entries[name]) == (not dev)
        for name in ('Vacation departure', 'Vacation return'):
            assert 'category:config' not in entries[name], entries[name]
        for name in ('Vacation departure draft', 'Vacation return draft', 'Program vacation'):
            assert 'category:config' in entries[name], entries[name]
        assert 'category:config' in entries['Clear vacation'], entries['Clear vacation']
        if mode == 'user': standard[model] = entries
        if mode == 'distribution':
            entries.pop('Firmware update')
            assert entries.keys() == standard[model].keys(), (model, entries.keys() ^ standard[model].keys())
            for name in entries:
                for flag in ('disabled_by_default', 'category:config', 'category:diagnostic'):
                    assert (flag in entries[name]) == (flag in standard[model][name]), (name, flag)
        print(f'PASS actual entity registrations: {model} {mode} ({len(entries)})', flush=True)

# T.Flow's public Web variant must preserve standard package entities and defaults.
tflow_standard = None
for mode in ('user', 'distribution'):
    data = config('tflow')
    if mode == 'distribution':
        source = ROOT / 'build/web-validation/source/firmware/tflow-hygro-fan.yaml'
        data = {'packages': {'firmware': '__INCLUDE__' + str(source)}}
    build = ROOT / f'build/entity-validation/tflow-parity-{mode}'
    data['esphome'] = {'build_path': str(build)}
    path = write(f'tflow-parity-{mode}', data)
    result = subprocess.run(['esphome', 'compile', str(path), '--only-generate'], capture_output=True, text=True)
    assert result.returncode == 0, result.stderr + result.stdout
    generated = (build / 'src/main.cpp').read_text()
    entries = {re.search(r'ESPHOME_PSTR\("([^"]+)"\)', line).group(1):
               tuple(flag in line for flag in ('disabled_by_default', 'category:config', 'category:diagnostic'))
               for line in generated.splitlines() if 'App.register_' in line and 'ESPHOME_PSTR(' in line}
    if mode == 'user':
        tflow_standard = entries
    else:
        entries.pop('Firmware update')
        assert entries == tflow_standard, (entries, tflow_standard)
    print(f'PASS T.Flow standard/Web entity parity: {mode}', flush=True)
