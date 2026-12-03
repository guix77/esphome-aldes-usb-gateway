"""Sanitize the owner-provided third trial; no device I/O or firmware compilation."""
import argparse
import datetime as dt
import hashlib
import json
from pathlib import Path
import re

from extract import decode, encode


def milliseconds(stamp):
    h, m, s = stamp.split(':')
    return round((int(h) * 3600 + int(m) * 60 + float(s)) * 1000)


def extract_trial(tx_path, rx_path):
    frames, events, incomplete = [], [], []
    for path in (tx_path, rx_path):
        active = None
        def finish():
            nonlocal active
            if active is None:
                return
            data = active['data']
            if len(data) != data[2]:
                # The supplied RX attachment ends after offsets 000 and 032.
                assert path == rx_path and len(data) == 64 and data[2] == 90
                incomplete.append({'elapsed_ms': active['at'], 'kind': active['kind'],
                                   'received_bytes': len(data), 'declared_bytes': data[2]})
            else:
                assert data[-2] == 0xFE and sum(data) % 256 == 0
                assert data[:5] == (bytes.fromhex('FD FA 58 FF 10') if active['kind'] == 'Settings TX'
                                    else bytes.fromhex('FF FD 5A FF 21'))
                frames.append(active)
            active = None
        for line in path.read_text().splitlines():
            line = line.replace('\u00a0', ' ').replace('\\:', ':')
            stamp = re.match(r'\[([0-9:.]+)\]', line)
            if not stamp:
                continue
            at = milliseconds(stamp[1])
            raw = re.search(r'(Settings TX|RAW RX) \+(\d+): ([0-9A-F ]+)', line)
            if raw:
                kind, offset, chunk = raw.groups()
                offset = int(offset)
                if offset == 0:
                    finish()
                    active = {'at': at, 'kind': kind, 'data': bytearray()}
                assert active is not None and kind == active['kind'] and offset == len(active['data'])
                active['data'].extend(bytes.fromhex(chunk))
                if len(active['data']) == active['data'][2]:
                    finish()
            elif any(key in line for key in ('Settings request kind=', 'Session USB delivery complete;',
                                             "'Last message' >>", "'Last command result' >>", "'Protocol status' >>")):
                events.append({'at': at, 'text': line.split(']: ', 1)[1]})
        finish()
    txs = [f for f in frames if f['kind'] == 'Settings TX']
    assert len(txs) == 1
    tx = txs[0]
    origin = tx['at']
    target = decode(int.from_bytes(tx['data'][77:81], 'little'))
    shift = dt.datetime(2020, 1, 1, 12) - target
    neutral = bytearray([0xFF] * 88)
    neutral[:5] = bytes.fromhex('FD FA 58 FF 10')
    neutral[53:73] = bytes(20)
    neutral[86] = 0xFE
    assert all(tx['data'][i] == neutral[i] for i in range(87) if not 77 <= i <= 80)
    reports = [f for f in frames if f['kind'] == 'RAW RX']
    assert reports and all(f['at'] > origin for f in reports)
    protected = list(range(5, 25)) + [81, 82]
    assert all(all(f['data'][i] == reports[0]['data'][i] for i in protected) for f in reports)
    assert any('awaiting_readback' in e['text'] and 'delivery complete' in e['text'] for e in events)
    assert any('unconfirmed_no_retry' in e['text'] for e in events)
    output = []
    for f in frames:
        data = bytearray(f['data'])
        raw = int.from_bytes(data[77:81], 'little')
        clock = decode(raw) + shift
        if f['kind'] == 'RAW RX':
            data[5:88] = bytes(83)
        data[77:81] = encode(clock).to_bytes(4, 'little')
        data[-1] = -sum(data[:-1]) % 256
        output.append({'elapsed_ms': f['at'] - origin, 'kind': f['kind'], 'length': len(data),
                       'clock': clock.isoformat(sep=' '), 'hex': data.hex(' ').upper(),
                       'payload_redacted_offsets': [[5, 76], [81, 87]] if f['kind'] == 'RAW RX' else []})
    return {
        'trial': 3, 'layout': 'FAT LE32 (time word first)',
        'notes': 'Synthetic target 2020-01-01 12:00:00; same shift applied to every RX clock. Relative software-log times; RX payload except clock zeroed; checksums recomputed. Not original RAW.',
        'provenance': 'Owner-provided TX text and RX/transaction log attachment in chat aldes gateway 7; manual initialization before trial and manual correction at the end reported by owner.',
        'source_sha256': {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in (tx_path, rx_path)},
        'settings_unchanged_between_available_rx_reports': True,
        'pre_write_rx_available': False,
        'result': 'unconfirmed_no_retry; prior manual IHM initialization did not resolve clock writing on this AIR',
        'manual_correction': 'Owner attributes the final clock jump to manual IHM correction, not the USB write.',
        'incomplete_frames_omitted': [dict(f, elapsed_ms=f['elapsed_ms'] - origin) for f in incomplete],
        'events': [{'elapsed_ms': e['at'] - origin, 'text': e['text']} for e in events],
        'frames': output,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tx', type=Path, required=True)
    parser.add_argument('--rx', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    args = parser.parse_args()
    trial = extract_trial(args.tx, args.rx)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    (args.output_dir / 'third-trial.json').write_text(json.dumps(trial, indent=2) + '\n')
    lines = ['# Sanitized third-trial log: synthetic calendars, relative ms; see third-trial.json.',
             '# Only complete frames and transaction events retained. Originals remain private.']
    records = [(e['elapsed_ms'], e['text']) for e in trial['events']]
    for f in trial['frames']:
        data = bytes.fromhex(f['hex'])
        for offset in range(0, len(data), 32):
            records.append((f['elapsed_ms'], f"{f['kind']} +{offset:03d}: {data[offset:offset+32].hex(' ').upper()}"))
    lines.extend(f'[{at:+07d} ms] {text}' for at, text in sorted(records, key=lambda r: r[0]))
    for frame in trial['incomplete_frames_omitted']:
        lines.append(f"[{frame['elapsed_ms']:+07d} ms] Incomplete final RX omitted: {frame['received_bytes']}/{frame['declared_bytes']} bytes.")
    (args.output_dir / 'third-trial.log').write_text('\n'.join(lines) + '\n')
    print(f"Validated/sanitized {len(trial['frames'])} complete TX/RX frames; {len(trial['incomplete_frames_omitted'])} incomplete RX omitted")


if __name__ == '__main__':
    main()
