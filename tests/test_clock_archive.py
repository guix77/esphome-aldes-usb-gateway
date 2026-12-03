"""Check the withdrawn clock trial's sanitized evidence without compilation."""
import datetime as dt
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / 'research/topics/clock-write'
sys.path.insert(0, str(ARCHIVE))
from extract import decode
from extract_third import extract_trial

trial = json.loads((ARCHIVE / 'third-trial.json').read_text())
frames = trial['frames']
assert len(frames) == 12
assert sum(f['kind'] == 'Settings TX' for f in frames) == 1
assert trial['pre_write_rx_available'] is False
assert trial['settings_unchanged_between_available_rx_reports'] is True
assert trial['incomplete_frames_omitted'] == [
    {'elapsed_ms': 208044, 'kind': 'RAW RX', 'received_bytes': 64, 'declared_bytes': 90}]
for f in frames:
    data = bytes.fromhex(f['hex'])
    assert len(data) == f['length'] == data[2]
    assert data[-2] == 0xFE and sum(data) % 256 == 0
    assert decode(int.from_bytes(data[77:81], 'little')).isoformat(sep=' ') == f['clock']
    if f['kind'] == 'RAW RX':
        assert data[:5] == bytes.fromhex('FF FD 5A FF 21')
        assert not any(data[5:77]) and not any(data[81:88])
    else:
        assert data[:5] == bytes.fromhex('FD FA 58 FF 10')
        assert f['elapsed_ms'] == 0 and f['clock'] == '2020-01-01 12:00:00'
        assert data[53:73] == bytes(20)
        assert all(data[i] == 0xFF for i in range(5, 86) if not 53 <= i <= 72 and not 77 <= i <= 80)
old_clock = [f for f in frames if f['kind'] == 'RAW RX' and f['elapsed_ms'] < 100000]
assert len(old_clock) == 6
for f in old_clock:
    observed = dt.datetime.fromisoformat(f['clock'])
    # The unchanged device clock is still far outside the candidate's readback window.
    assert (observed - dt.datetime(2020, 1, 1, 12)).total_seconds() > f['elapsed_ms']/1000 + 3000
corrected = next(f for f in frames if f['elapsed_ms'] == 108008)
assert corrected['clock'] == '2020-01-01 12:00:28'
assert any(e['elapsed_ms'] == 8074 and 'delivery complete' in e['text'] for e in trial['events'])
assert any(e['elapsed_ms'] == 68095 and 'unconfirmed_no_retry' in e['text'] for e in trial['events'])
# The public log must carry exactly the JSON frames in the same order.
logged = []
for line in (ARCHIVE / 'third-trial.log').read_text().splitlines():
    match = re.search(r'\[([+\-]\d+) ms\] (Settings TX|RAW RX) \+(\d+): ([0-9A-F ]+)', line)
    if not match:
        continue
    at, kind, offset, chunk = match.groups()
    if int(offset) == 0:
        logged.append((int(at), kind, bytearray()))
    assert len(logged[-1][2]) == int(offset)
    logged[-1][2].extend(bytes.fromhex(chunk))
assert [(at, kind, bytes(data)) for at, kind, data in logged] == [
    (f['elapsed_ms'], f['kind'], bytes.fromhex(f['hex'])) for f in frames]
# If private originals are available, compare extraction and reject checksum damage.
tx = ROOT / 'captures/clock-after-ihm-tx-20261203.log'
rx = ROOT / 'captures/clock-after-ihm-rx-20261203.log'
if tx.exists() and rx.exists():
    assert extract_trial(tx, rx) == trial
    with tempfile.TemporaryDirectory() as directory:
        corrupt = Path(directory) / 'tx.log'
        corrupt.write_text(tx.read_text().replace('FE FC', 'FE FD'))
        try:
            extract_trial(corrupt, rx)
        except AssertionError:
            pass
        else:
            raise AssertionError('Corrupt original TX checksum accepted')
for name in ('__init__.py', 'aldes_usb.h', 'aldes_usb.cpp', 'protocol.h', 'protocol.cpp'):
    source = (ROOT / 'components/aldes_usb' / name).read_text()
    assert not any(key in source for key in ('sync_clock', 'ClockSyncButton', 'request_clock_sync', 'clock_command', 'CommandKind::CLOCK'))
subprocess.run(['git', 'apply', '--check', str(ARCHIVE / 'clock-write-after-ihm.patch')], cwd=ROOT, check=True)
print('PASS: clock archive frames/checksums, old-clock progression, manual correction, logs, extraction, withdrawn symbols and restorable patch')
