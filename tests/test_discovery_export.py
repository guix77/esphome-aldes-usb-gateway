"""Lossless payload extraction; no network identifiers or silent truncation."""
from pathlib import Path
import importlib.util
spec=importlib.util.spec_from_file_location('capture_export', Path(__file__).resolve().parents[1]/'scripts/extract-discovery.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
payload=bytes(range(64)).hex().upper()
rows=list(module.extract([
    '[D][wifi:10]: SSID=PRIVATE_NETWORK address=192.0.2.1',
    f'\x1b[36m[D][aldes_usb:1]: CAPTURE seq=1 t_ms=4294967295 generation=2 kind=0 length=64 hex={payload}\x1b[0m',
    '[D][aldes_usb:1]: CAPTURE seq=2 t_ms=0 generation=2 kind=0 length=0 hex=',
    '@64ms [D][aldes_usb:1]: CAPTURE seq=2 t_ms=0 generation=2 kind=0 length=0 hex=',
    '[W][aldes_usb:2]: CAPTURE_LOSS t_ms=1 rx_dropped=3 trace_dropped=2 errors=1',
    '[D][aldes_usb:3]: CTRL @1 SETUP bRequest=0x06',
    '[W][logger:1]: Replaying boot logs (16000 bytes used, 2 lines dropped)',
]))
assert len(rows)==6 and rows[0]['hex']==payload and rows[0]['t_ms']==4294967295
assert rows[1]['length']==0 and rows[2]['replayed'] and rows[1]['sequence']==rows[2]['sequence']
assert rows[3]['type']=='capture_loss' and rows[5]['type']=='boot_replay'
assert 'PRIVATE_NETWORK' not in str(rows)
for malformed in ('CAPTURE seq=1 t_ms=1 generation=1 kind=0 length=64 hex=00',
                  'CAPTURE seq=1 t_ms=1 generation=1 kind=0 length=1 hex=GG'):
    try:list(module.extract([malformed]))
    except ValueError:pass
    else:raise AssertionError('Truncated capture accepted')
print('PASS: Discovery export, 64-byte/ZLP/wrap/replay/loss records, network-line exclusion, truncation rejection')

rows=list(module.extract(['STREAM seq=1 t_ms=2 length=3 hex=00FF12']))
assert rows[0]['type']=='byte_stream' and rows[0]['hex']=='00FF12'
assert 'generation' not in rows[0] and 'kind' not in rows[0]
for malformed in ('STREAM seq=1 t_ms=2 length=2 hex=00', 'STREAM seq=1 t_ms=2 length=1 hex=GG'):
    try: list(module.extract([malformed]))
    except ValueError: pass
    else: raise AssertionError('Malformed stream accepted')
