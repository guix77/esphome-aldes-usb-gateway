"""Extract Discovery records from private ESPHome logs into reviewable JSONL.

No inferred protocol fields, checksum repair or automatic payload redaction.
Replay duplicates are deliberately preserved, as are all recorded bytes.
"""
import argparse
import json
import re
import sys

ANSI = re.compile(r'\x1b\[[0-?]*[ -/]*[@-~]')
PACKET = re.compile(r'^CAPTURE seq=(\d+) t_ms=(\d+) generation=(\d+) kind=(\d+) length=(\d+) hex=([0-9A-Fa-f]*)$')

STREAM = re.compile(r"^STREAM seq=(\d+) t_ms=(\d+) length=(\d+) hex=([0-9A-Fa-f]*)$")

def extract(lines):
    for number, line in enumerate(lines, 1):
        line = ANSI.sub('', line).strip()
        tag = re.search(r'\[aldes_usb(?::\d+)?\]:?\s*(.*)', line)
        if tag:
            message = tag[1]
        elif line.startswith(('STREAM ', 'CAPTURE ', 'CAPTURE_LOSS ')):
            message = line
        elif 'Replaying boot logs (' in line:
            yield {'type': 'boot_replay', 'source_line': number, 'text': line[line.index('Replaying boot logs ('):]}
            continue
        else:
            continue
        record = {'source_line': number, 'replayed': bool(re.search(r'@\d+ms \[', line))}
        if message.startswith('STREAM '):
            match = STREAM.fullmatch(message)
            if not match:
                raise ValueError(f'line {number}: truncated or malformed stream record')
            seq, at, length = map(int, match.groups()[:3])
            data = bytes.fromhex(match[4])
            if length != len(data) or length > 32:
                raise ValueError(f'line {number}: stream length mismatch')
            record.update(type='byte_stream', sequence=seq, t_ms=at,
                          length=length, hex=data.hex().upper())
        elif message.startswith('CAPTURE '):
            match = PACKET.fullmatch(message)
            if not match:
                raise ValueError(f'line {number}: truncated or malformed capture record')
            seq, at, generation, kind, length = map(int, match.groups()[:5])
            data = bytes.fromhex(match[6])
            if length != len(data) or length > 64:
                raise ValueError(f'line {number}: packet length mismatch')
            record.update(type='usb_event', sequence=seq, t_ms=at, generation=generation,
                          kind=kind, length=length, hex=data.hex().upper())
        elif message.startswith('CAPTURE_LOSS '):
            record.update(type='capture_loss', text=message)
        elif message.startswith(('ENUM ', 'CTRL ', 'BUS ', 'EP0 ', 'FIFO ', 'Discovery ')):
            record.update(type='usb_trace', text=message)
        else:
            continue
        yield record

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', help='Private log path, or - for stdin')
    args = parser.parse_args()
    try:
        if args.log == '-':
            records = list(extract(sys.stdin))
        else:
            with open(args.log, encoding='utf-8') as stream:
                records = list(extract(stream))
        if not records:
            raise ValueError('No Discovery records found; use DEBUG logs from the Discovery profile')
        # Validate the entire input before emitting anything, avoiding silent partial exports.
        for record in records:
            print(json.dumps(record, separators=(',', ':')))
    except (ValueError, OSError) as error:
        parser.error(str(error))

if __name__ == '__main__':
    main()
