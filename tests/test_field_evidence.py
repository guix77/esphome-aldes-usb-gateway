"""Check selected December field evidence without private logs or hardware."""
import collections
import datetime as dt
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
PATH = ROOT / 'research/captures/tone-field-evidence-2026-12.json'


def validate():
    corpus = json.loads(PATH.read_text())
    payloads = corpus['payloads']
    seen = set()
    for key, row in payloads.items():
        data = bytes.fromhex(row['hex'])
        assert len(data) == row['length'] and row['opcode'] == f'0x{data[4]:02X}'
        assert (row['kind'], data) not in seen, 'Duplicate normalized payload'
        seen.add((row['kind'], data))
        assert row['complete'] == (len(data) == data[2])
        if row['complete']:
            signatures = (b'\xfd\xfa',) if row['kind'] in ('Control TX','Settings TX') else (b'\xfa\xfd',b'\xff\xfd')
            assert data[:2] in signatures and data[3] == 255
            assert data[-2] == 254 and sum(data) % 256 == row['original_sum_mod256'] == 0
        else:
            assert row['kind'] == 'Rejected RX' and len(data) == 64
        if data[4] == 0x22:
            assert not any(data[5:9]), "Installation ID must be anonymized"
        if data[4] == 0x21:
            assert not any(data[5:13]) and not any(data[77:81])
    for source, events in corpus['sequences'].items():
        assert re.fullmatch('[0-9a-f]{64}', corpus['sources'][source]['input_sha256'])
        times = [dt.datetime.fromisoformat(e.get('time_utc', e.get('time_local'))) for e in events]
        assert times == sorted(times)
        for event in events:
            if 'payload' in event:
                assert event['payload'] in payloads
                if payloads[event['payload']]['kind'] == 'Rejected RX':
                    assert event['reason'] in ('interrupted report before valid frame at packet boundary', 'incomplete frame timeout')
                assert event['input_lines'][0] <= event['input_lines'][1]
                if 'received_at_utc' in event:
                    assert dt.datetime.fromisoformat(event['received_at_utc']) <= dt.datetime.fromisoformat(event['time_utc'])
    def frames(source, opcode):
        return [(e, bytes.fromhex(payloads[e['payload']]['hex'])) for e in corpus['sequences'][source]
                if 'payload' in e and payloads[e['payload']]['kind'] == 'RAW RX'
                and payloads[e['payload']]['opcode'] == opcode]
    def value(data, offset, width=2):
        return int.from_bytes(data[offset:offset+width], 'little')
    def time(event):
        return dt.datetime.fromisoformat(event.get('received_at_utc', event['time_utc']))
    aqua = frames('aquaair_restoration', '0x21')
    assert [value(b, 13) for _, b in aqua] == [2000, 2100, 2100, 2000]
    assert 39 < (time(aqua[-1][0])-time(aqua[1][0])).total_seconds() < 41
    probes = frames('aquaair_restoration', '0x24')[0][1]
    assert [value(probes, o) for o in (45, 47, 49)] == [450, 4980, 4781]
    air = frames('air_restoration', '0x21')
    assert [value(b, 13) for _, b in air] == [1700]*5 + [1600]*6
    assert 79 < (time(air[4][0])-time(air[0][0])).total_seconds() < 81
    assert 99 < (time(air[-1][0])-time(air[5][0])).total_seconds() < 101
    assert all(b[86] == 12 for _, b in air)
    night = frames('aquaair_overnight', '0x21')
    assert [b[86] for _, b in night] == [9]+[10]*11
    assert all(b[83] == 2 and not any(b[33:53]) for _, b in night)
    recharge = [(e, b) for e, b in night if '2026-12-07T01:' in e['time_utc']]
    assert [b[73] for _, b in recharge] == [24, 24, 25, 50, 25, 50, 75, 100]
    assert value(frames('aquaair_overnight', '0x22')[0][1], 39) == 200
    energy = [b for _, b in frames('aquaair_overnight', '0x26')]
    assert [value(b,149,4) for b in energy] == [870,871,872]
    assert [value(b,161,4) for b in energy] == [130500,130650,130800]
    assert all((value(b,153,4),value(b,157,4)) == (462,2553) for b in energy)
    def messages(source, prefix):
        return [e for e in corpus['sequences'][source] if e.get('message','').startswith(prefix)]
    returned = messages('air_restoration', 'Automatic return K1=1600')[0]
    assert 79 < (time(returned)-time(air[0][0])).total_seconds() < 81
    entries = messages('aquaair_overnight','ACK 0x25 submitted')
    returns = messages('aquaair_overnight','ACK 0x26 submitted')
    assert 5 < (time(returns[0])-time(entries[0])).total_seconds() < 5.1
    assert 19.8 < (time(returns[-1])-time(entries[-1])).total_seconds() < 20.1
    for prefix, expected in [('ACK 0x25 USB delivery confirmed',[4,3,19842]),
                             ('ACK 0x26 USB delivery confirmed',[14919,5])]:
        assert [int(re.search(r'after (\d+) ms',e['message'])[1]) for e in messages('aquaair_overnight',prefix)] == expected
    research21 = frames('aquaair_research','0x21')
    assert len(research21)==2 and all(b[74]==0 and value(b,84)==0 and b[87]==0 for _,b in research21)
    technical = [b for _,b in frames('aquaair_research','0x24')]
    assert len(technical)==9
    assert [value(b,55) for b in technical] == [1552,1557,1562,1567,1571,1576,1582,1586,1591]
    assert {value(b,71)-value(b,69) for b in technical} == {13,14}
    assert {value(b,73)-value(b,69) for b in technical} == {4,5}
    assert {(value(b,61),value(b,63)) for b in technical} == {(846,955),(839,953),(842,954)}
    assert all(value(b,65)==61536 for b in technical)
    assert len({b[79:83] for b in technical})>1
    history = frames('aquaair_research','0x26')
    assert len(history)==24
    blocks = [[b[5+24*i:29+24*i] for _,b in history] for i in range(7)]
    assert [len(set(v)) for v in blocks]==[1,1,1,1,1,4,17]
    updates = [e['time_utc'] for i,(e,_) in enumerate(history) if i and blocks[5][i]!=blocks[5][i-1]]
    assert updates == ['2026-12-06T14:59:50.348Z','2026-12-06T21:00:50.026Z','2026-12-07T03:01:29.744Z']
    # Earlier sources overlap this sequence; each identical normalized payload
    # must reuse its ID, rather than become a new independent measurement.
    current = frames('aquaair_v040', '0x21')
    assert len(current) == 32
    assert all(b[74] == 0 and b[83] == 2 and value(b,84) == 0 and b[87] == 0 for _,b in current)
    assert [(e['time_utc'],b[86]) for e,b in current if e['original_log_line'] in (3555,3570)] == [
        ('2026-12-07T12:16:29.295Z',10), ('2026-12-07T12:16:49.309Z',11)]
    held = [(e,b) for e,b in current if 20441 <= e['original_log_line'] <= 20535]
    assert len(held) == 5 and all(value(b,13) == 2000 for _,b in held)
    assert 60 < (time(held[-1][0])-time(held[0][0])).total_seconds() < 80
    # The fourth matching report is just short of 60 seconds.
    assert (time(held[3][0])-time(held[0][0])).total_seconds() < 60
    restored = [(e,b) for e,b in current if e['original_log_line'] >= 20542]
    assert all(value(b,13) == 2100 and all(value(b,o) == 2100 for o in (15,17,19,21)) for _,b in restored)
    watch_end = next(e for e,_ in restored if e['original_log_line'] == 20602)
    assert 99 < (time(watch_end)-time(restored[0][0])).total_seconds() < 101
    assert 36399 < (time(restored[-1][0])-time(restored[0][0])).total_seconds() < 36400
    active = frames('aquaair_v040','0x24')[0][1]
    assert [value(active,o) for o in (39,41,43,51,53,59,67)] == [4422,538,402,3538,3483,3575,65466]
    assert int.from_bytes(active[67:69],'little',signed=True) == -70
    assert value(active,27) == 1
    assert value(active,83) == value(active,43) % 256 == 146
    energy40 = frames('aquaair_v040','0x26')
    assert len(energy40) == 22
    blocks40 = [[b[5+24*i:29+24*i] for _,b in energy40] for i in range(7)]
    assert [len(set(v)) for v in blocks40] == [1,1,1,1,1,4,19]
    assert [e['time_utc'] for i,(e,_) in enumerate(energy40) if i and blocks40[5][i] != blocks40[5][i-1]] == [
        '2026-12-07T14:21:49.221Z','2026-12-07T20:22:28.988Z','2026-12-08T02:22:49.748Z']
    before = next(e for e,_ in current if e['original_log_line'] == 7298)
    after = next(e for e,_ in current if e['original_log_line'] == 7341)
    assert 40 < (time(after)-time(before)).total_seconds() < 40.1
    latest = frames('aquaair_v041', '0x21')
    energy41 = frames('aquaair_v041', '0x26')
    assert len(latest) == 77 and len(energy41) == 25
    assert all(b[83] == 2 for _, b in latest)
    pair = [(e,b) for e,b in latest if e['received_at_utc'] in
            ('2026-12-08T11:52:49.187Z','2026-12-08T11:53:09.192Z')]
    assert [b[86] for _,b in pair] == [11,12]
    assert [i for i in range(90) if pair[0][1][i] != pair[1][1][i]] == [86,89]
    blocks41 = [[b[5+24*i:29+24*i] for _,b in energy41] for i in range(7)]
    assert [len(set(v)) for v in blocks41] == [1,1,1,1,1,4,18]
    updates41 = [(e['received_at_utc'], [value(b,125+4*i,4) for i in range(6)])
                 for n,(e,b) in enumerate(energy41) if n==0 or blocks41[5][n] != blocks41[5][n-1]]
    assert updates41 == [
        ('2026-12-08T08:23:09.492Z',[16,0,90,2400,0,13500]),
        ('2026-12-08T14:23:09.415Z',[16,0,96,2400,0,14400]),
        ('2026-12-08T21:02:58.844Z',[16,0,100,2400,0,15000]),
        ('2026-12-09T03:03:38.474Z',[17,0,103,2550,0,15450])]
    assert [[value(b,149+4*i,4) for i in range(6)] for _,b in (energy41[0],energy41[-1])] == [
        [875,462,2582,131250,69300,387300],[877,462,2598,131550,69300,389700]]
    for _,b in energy41:
        for start in (125,149):
            assert all(value(b,start+12+4*i,4)==150*value(b,start+4*i,4) for i in range(3))
    transitions41 = {
        '2026-12-08T07:55:09.379Z':100, '2026-12-08T09:01:49.322Z':75,
        '2026-12-08T17:06:28.929Z':50, '2026-12-08T19:14:58.829Z':25,
        '2026-12-08T20:44:38.766Z':24, '2026-12-09T01:28:38.542Z':24,
        '2026-12-09T01:28:58.535Z':50, '2026-12-09T01:30:58.536Z':75,
        '2026-12-09T01:42:18.516Z':100}
    for stamp,gauge in transitions41.items():
        assert next(b[73] for e,b in latest if e['received_at_utc']==stamp)==gauge
    # The endpoints occupy 853 report positions; omitted byte values are not
    # inferred to prove whole-population constancy or uninterrupted HA display.
    held41 = [(e,b) for e,b in latest if '2026-12-08T20:44:38.766Z' <= e['received_at_utc'] <= '2026-12-09T01:28:38.542Z']
    assert all(b[73]==24 for _,b in held41)
    assert held41[-1][0]['report_sequence']-held41[0][0]['report_sequence']+1==853
    entry41 = messages('aquaair_v041','ACK 0x25 submitted from report 0x21')
    exit41 = messages('aquaair_v041','ACK 0x26 submitted from report 0x26')
    back41 = messages('aquaair_v041','ACK 0x26 observed report 0x21')
    to26 = messages('aquaair_v041','ACK 0x25 observed report 0x26')
    assert len(entry41)==len(exit41)==len(back41)==len(to26)==25
    ota41 = messages('aquaair_v041','Update complete')[0]
    assert ota41['time_utc']=='2026-12-08T15:02:04.261Z'
    assert sum(time(e)<time(ota41) for e in entry41)==7
    observation_ms=[]; rx_ms=[]
    for a,b,received26,back,raw26 in zip(entry41,exit41,to26,back41,energy41):
        assert time(a)<time(received26)<=time(raw26[0])<time(b)<time(back)
        # Every cycle retains its complete before/after P21 and P26 bytes.
        before=max((e for e,_ in latest if e['original_log_line']<a['original_log_line']),key=lambda e:e['original_log_line'])
        assert 0<=(time(a)-time(before)).total_seconds()<60
        returned = next(e for e,_ in latest if e['original_log_line']>back['original_log_line'])
        observation_ms.append(round((time(back)-time(a)).total_seconds()*1000))
        rx_ms.append(round((time(returned)-time(a)).total_seconds()*1000))
    assert (min(observation_ms),max(observation_ms))==(9867,39977)
    assert (min(rx_ms),max(rx_ms))==(9871,39986)
    for ack,expected in (('25',(3,19966)),('26',(3,19965))):
        delivered=messages('aquaair_v041',f'ACK 0x{ack} USB delivery confirmed')
        durations=[int(re.search(r'after (\d+) ms',e['message'])[1]) for e in delivered]
        assert len(durations)==25 and (min(durations),max(durations))==expected
    current_events=corpus['sequences']['aquaair_v041']
    rejected=[e for e in current_events if e.get('reason')]
    assert collections.Counter(e['reason'] for e in rejected)=={
        'interrupted report before valid frame at packet boundary':28,'incomplete frame timeout':1}
    timeout=next(e for e in rejected if e['reason']=='incomplete frame timeout')
    assert timeout['time_utc']=='2026-12-08T18:12:50.386Z'
    assert messages('aquaair_v041','Rejected RX: incomplete frame timeout')[0]['time_utc']=='2026-12-08T18:12:50.377Z'
    incident=[e for e in current_events if 17998<=e['original_log_line']<=18106]
    assert not any(e.get('message','').startswith(('ACK ','Settings request')) or
                   (e.get('payload') and payloads[e['payload']]['kind'] in ('Control TX','Settings TX')) for e in incident)
    recovered=[(e,b) for e,b in latest if '2026-12-08T18:13:18'<=e['received_at_utc']<'2026-12-08T18:14:00']
    assert [e['received_at_utc'] for e,_ in recovered]==[
        '2026-12-08T18:13:18.883Z','2026-12-08T18:13:38.868Z','2026-12-08T18:13:58.869Z']
    assert any(e.get('message')=="'Protocol status' >> 'ready'" and
               e['time_utc']=='2026-12-08T18:13:58.975Z' for e in incident)
    writes41=[(e,bytes.fromhex(payloads[e['payload']]['hex'])) for e in current_events
              if e.get('payload') and payloads[e['payload']]['kind']=='Settings TX']
    assert [b[81] for _,b in writes41]==[0,1]
    assert [e['time_utc'] for e,_ in writes41]==['2026-12-08T13:41:25.105Z','2026-12-08T13:41:29.259Z']
    assert all(time(e)<time(ota41) for e,_ in writes41) # v0.4.0, before the OTA.
    confirms=messages('aquaair_v041','Settings confirmed by new matching report 0x21')
    assert [e['time_utc'] for e in confirms]==['2026-12-08T13:41:29.245Z','2026-12-08T13:41:49.249Z']
    queued=next(e for e in current_events if 'Queued for up to 90 seconds' in e.get('message',''))
    assert time(writes41[0][0])<time(queued)<time(confirms[0])<time(writes41[1][0])<time(confirms[1])
    assert [b[81] for e,b in latest if e['received_at_utc'] in
            ('2026-12-08T13:41:29.248Z','2026-12-08T13:41:49.253Z')]==[0,1]
    ecs = [bytes.fromhex(payloads[e['payload']]['hex']) for e in corpus['sequences']['aquaair_ecs_20261210']]
    assert [int.from_bytes(b[63:65], 'little', signed=True) for b in ecs] == [-76,-22,28,158,966,1002]
    assert [[value(b,o) for o in (29,31,33,35)] for b in ecs] == [
        [90,45,90,45], [90,45,90,45], [90,45,90,45], [90,90,90,53], [0,0,69,69], [0,0,0,0]]
    assert len(payloads)==192
    return corpus


HEADER = ROOT / 'tests/fixtures/aquaair_ecs_captures.h'


def render_header(corpus):
    events=corpus['sequences']['aquaair_ecs_20261210']
    rows=['// Generated from research/captures/tone-field-evidence-2026-12.json.',
          '// AquaAIR ECS, 10 December 2026; verbatim P24 from the supplied handoff. Local clock.',
          'static const uint8_t aquaair_ecs_captures[][87]={']
    for event in events:
        data=bytes.fromhex(corpus['payloads'][event['payload']]['hex'])
        rows.append(' {'+','.join(f'0x{v:02x}' for v in data)+'}, // '+event['time_local'])
    return '\n'.join(rows+['};',''])


if __name__ == '__main__':
    corpus=validate()
    assert HEADER.read_text()==render_header(corpus), 'AquaAIR native fixture differs from corpus'
    print('PASS December field evidence: redaction, checksums, deduplication, provenance and observed sequences')
