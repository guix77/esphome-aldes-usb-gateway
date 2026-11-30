"""Extract anonymized clock-only evidence from two private ESPHome logs; no I/O to devices."""
import argparse
import datetime as dt
import json
import re
from pathlib import Path

def decode(raw):
    return dt.datetime(1980+(raw>>25), (raw>>21)&15, (raw>>16)&31,
                       (raw>>11)&31, (raw>>5)&63, (raw&31)*2)

def encode(d):
    return ((d.year-1980)<<25)|(d.month<<21)|(d.day<<16)|(d.hour<<11)|(d.minute<<5)|(d.second//2)

def extract(path, date_first):
    frames=[]
    for line in path.read_text().splitlines():
        match=re.search(r'\[([0-9:.]+)\].*?(RAW RX|Settings TX) \+(\d+): ([0-9A-F ]+)',line)
        if not match: continue
        time, kind, offset, chunk=match.groups(); offset=int(offset)
        if offset==0: frames.append({'time':dt.datetime.strptime(time,'%H:%M:%S.%f'), 'kind':kind, 'data':bytearray()})
        if not frames or frames[-1]['kind']!=kind or len(frames[-1]['data'])!=offset:
            raise ValueError('Missing or interleaved RAW chunk')
        frames[-1]['data'].extend(bytes.fromhex(chunk))
    txs=[f for f in frames if f['kind']=='Settings TX']
    assert len(txs)==1, 'Expected exactly one settings write'
    tx=txs[0]; b=tx['data']; assert len(b)==88 and sum(b)%256==0
    raw=int.from_bytes(b[79:81]+b[77:79] if date_first else b[77:81], 'little')
    target=decode(raw); shift=dt.datetime(2020,1,1,12)-target
    reports=[f for f in frames if f['kind']=='RAW RX' and len(f['data'])==90 and f['data'][4]==0x21]
    before=[f for f in reports if f['time']<tx['time']][-1]
    after=[f for f in reports if 0<(f['time']-tx['time']).total_seconds()<=100]
    protected=list(range(5,25))+[81,82]
    assert after and all(all(f['data'][i]==before['data'][i] for i in protected) for f in after)
    selected=[before,tx,after[0],after[-1]]
    output=[]
    for f in selected:
        data=f['data']; assert sum(data)%256==0 and data[-2]==254
        if f['kind']=='RAW RX':
            # Keep only framing and the clock; other payload bytes are redacted.
            clock=int.from_bytes(data[77:81],'little')
            data=bytearray(data); data[5:88]=bytes(83)
            data[77:81]=encode(decode(clock)+shift).to_bytes(4,'little')
            redacted=[[5,76],[81,87]]
        else:
            # Preserve the masked template and word order, replacing only the date/time.
            data=bytearray(data); canonical=encode(target+shift).to_bytes(4,'little')
            data[77:81]=canonical[2:]+canonical[:2] if date_first else canonical
            redacted=[]
        data[-1]=(-sum(data[:-1]))%256
        output.append({'elapsed_ms':round((f['time']-tx['time']).total_seconds()*1000),
                       'kind':f['kind'],'length':len(data),'hex':data.hex(' ').upper(),
                       'payload_redacted_offsets':redacted})
    return {'layout':'date-first LE16' if date_first else 'time-first LE16',
            'calendar':'Synthetic target 2020-01-01 12:00:00; same shift applied to RX clocks',
            'settings_unchanged_in_original_reports':True,'frames':output}

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--time-first',type=Path,required=True)
    parser.add_argument('--date-first',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    result={'notes':'All calendar values synthetic, log times relative; RX payload except clock zeroed; checksums recomputed. Not unmodified RAW or new hardware evidence.',
            'trials':[extract(args.time_first,False),extract(args.date_first,True)]}
    args.output.write_text(json.dumps(result,indent=2)+'\n')
