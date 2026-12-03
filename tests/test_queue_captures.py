"""Validate the public hardware corpus and its byte-exact native replay fixture."""
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
CORPUS = ROOT / 'research/captures/queue-2026-12-03.json'
HEADER = ROOT / 'tests/fixtures/queue_captures.h'


def millis(value):
    h, m, s = value.split(':')
    sec, ms = s.split('.')
    return ((int(h) * 60 + int(m)) * 60 + int(sec)) * 1000 + int(ms)


def validate():
    corpus = json.loads(CORPUS.read_text())
    assert corpus['schema'] == 1
    frames = corpus['frames']
    for key, frame in frames.items():
        data = bytes.fromhex(frame['hex'])
        assert len(data) == frame['length'], key
        h = 2166136261
        for byte in data:
            h = ((h ^ byte) * 16777619) & 0xFFFFFFFF
        assert f'{h:08x}' == frame['fnv1a32'], key
        if frame['complete']:
            assert len(data) == data[2] and data[-2] == 254, key
            assert sum(data) % 256 == frame['original_sum_mod256'], key
            if frame['kind'] == 'Rejected RX':
                assert frame['original_sum_mod256'] == 206 and data[4] == 0x21, key
            else:
                assert frame['original_sum_mod256'] == 0, key
        else:
            assert len(data) == 64 < data[2] and frame['original_sum_mod256'] is None, key
        if data[4] == 0x21:
            assert not any(data[5:13]) and not any(data[77:81]), key
    for sequence in corpus['sequences']:
        steps = sequence.get('steps', [])
        times = [millis(step['time']) for step in steps]
        assert times == sorted(times), sequence['id']
        for step in steps:
            if 'frame' in step:
                assert step['frame'] in frames
                frame = frames[step['frame']]
                if step['op'] == 'prefix':
                    assert not frame['complete']
                else:
                    assert frame['complete']
        if sequence['replay']:
            assert steps[0]['op'] == 'rx' and steps[-1]['op'] == 'rx'
    mode = next(s for s in corpus['sequences'] if s['id'] == 'air_then_three_zones')
    assert millis(mode['confirmations'][-1]) - millis(mode['confirmations'][0]) == 153
    energy = next(s for s in corpus['sequences'] if s['id'] == 'energy_three_zones')['steps']
    pages = [(s['time'], bytes.fromhex(frames[s['frame']]['hex'])[4]) for s in energy if s['op'] == 'rx']
    entry = next(millis(t) for t, page in pages if page == 0x26)
    returned = next(millis(t) for t, page in pages if page == 0x21 and millis(t) > entry)
    assert returned - entry == 20063
    assert all(entry < millis(s['time']) < returned for s in energy if s['op'] == 'target')
    assert min(millis(s['time']) for s in energy if s['op'] == 'tx' and frames[s['frame']]['kind'] == 'Settings TX') >= returned
    return corpus


def render_header(corpus):
    lines = ['// Generated from research/captures/queue-2026-12-03.json.',
             '// Regenerate explicitly with: python3 -B tests/test_queue_captures.py --write-header',
             '// Redacted observed bytes; invalid checksums and partial prefixes preserved.',
             '#pragma once', 'namespace queue_hardware {',
             'enum class Op { RX, TX, PREFIX, TARGET, AIR, DONE };',
             'struct CapturedFrame { const uint8_t *data; size_t size; bool complete; bool valid; };',
             'struct Step { uint32_t at; Op op; uint16_t argument; uint16_t value; };',
             'struct Sequence { const char *name; bool energy; const Step *steps; size_t size; };']
    keys = list(corpus['frames'])
    for key, frame in corpus['frames'].items():
        data = bytes.fromhex(frame['hex'])
        lines.append(f'static const uint8_t {key}[]={{' + ','.join(f'0x{x:02X}' for x in data) + '};')
    lines.append('static const CapturedFrame frames[]={')
    for key, frame in corpus['frames'].items():
        lines.append(f'  {{{key},sizeof({key}),{str(frame["complete"]).lower()},{str(frame["original_sum_mod256"] == 0).lower()}}},')
    lines.append('};')
    sequences = [s for s in corpus['sequences'] if s['replay']]
    for sequence in sequences:
        lines.append(f'static const Step {sequence["id"]}[]={{')
        origin = millis(sequence['steps'][0]['time'])
        for step in sequence['steps']:
            argument = keys.index(step['frame']) if 'frame' in step else step.get('zone', step.get('length', step.get('value', 0)))
            value = step.get('value', 0)
            lines.append(f'  {{{millis(step["time"])-origin},Op::{step["op"].upper()},{argument},{value}}},')
        lines.append('};')
    lines.append('static const Sequence sequences[]={')
    for sequence in sequences:
        name = sequence['id']
        lines.append(f'  {{"{name}",{str(sequence.get("energy",False)).lower()},{name},sizeof({name})/sizeof(Step)}},')
    lines.extend(['};', '}  // namespace queue_hardware', ''])
    return '\n'.join(lines)


if __name__ == '__main__':
    corpus = validate()
    generated = render_header(corpus)
    if sys.argv[1:] == ['--write-header']:
        HEADER.write_text(generated)
    assert HEADER.read_text() == generated, 'Regenerate the native fixture from the validated corpus'
    print(f'PASS queue hardware corpus: {len(corpus["frames"])} captures, redaction, original syndromes, timelines and native fixture provenance')
