"""Targeted clock withdrawal/vacation configuration checks; no compilation."""
import copy
from package_configs import prepare, config, validate

prepare()
for model in ('tone-air', 'tone-aquaair'):
    for mode in ('user', 'developer', 'distribution'):
        data = config(model, mode == 'developer', 3)
        if mode == 'distribution':
            data['packages'] = {'web': '__INCLUDE__packages/distribution.yaml'}
            data['substitutions']['model'] = 'TONE_AIR' if model.endswith('-air') else 'TONE_AQUAAIR'
        resolved = validate(f'clock-withdrawn-{model}-{mode}', data)
        component = resolved['aldes_usb']
        assert 'sync_clock' not in component
        assert component['pac_clock']['name'] == 'Device clock'
        assert component['pac_clock']['device_class'] == 'timestamp'
        assert component['pac_clock']['disabled_by_default'] == (mode != 'developer')
        diagnostic = component['clock_out_of_sync']
        assert diagnostic['name'] == 'Clock out of sync'
        assert diagnostic['entity_category'] == 'diagnostic'
        assert diagnostic['device_class'] == 'problem' and not diagnostic['disabled_by_default']
        for key in ('vacation_departure', 'vacation_return', 'vacation_departure_draft',
                    'vacation_return_draft', 'program_vacation', 'clear_vacation'):
            assert key in component and component[key]['disabled_by_default'] is False
        for key in ('vacation_departure_draft', 'vacation_return_draft', 'program_vacation', 'clear_vacation'):
            assert component[key]['entity_category'] == 'config'
        invalid = copy.deepcopy(data)
        invalid.setdefault('aldes_usb', {})['sync_clock'] = {'name': 'Synchronize clock'}
        validate(f'clock-write-rejected-{model}-{mode}', invalid, False)
print('PASS: clock writes removed; Device clock and vacation entities preserved in six T.One configurations')
