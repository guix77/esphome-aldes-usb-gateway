"""Recreate sanitized evidence from ignored originals; run from repository root."""
import json, re
from pathlib import Path
FILES = [
 ('from24', 'trame-9-octets-20261202-102421.log'),
 ('from4a', 'trame-9-octets-ping-20261202-103845.log'),
 ('after-pong', 'trame-9-octets-apres-pong-20261202-104436.log'),
]
def ms(t):
 h,m,s=t.split(':');return round((int(h)*3600+int(m)*60+float(s))*1000)
result=[]
for name,filename in FILES:
 events=[]; raw=None; origin=None
 def finish():
  global raw
  if raw is None:return
  t,b=raw
  assert len(b)==b[2] and b[-2]==254 and sum(b)%256==0
  page=b[4]
  if page!=0x4a:
   b[5:-2]=bytes(len(b)-7);b[-1]=(-sum(b[:-1]))%256
  events.append(dict(t_ms=t,kind='RX',page=f'{page:02X}',hex=b.hex(' ').upper()))
  raw=None
 for line in Path('captures',filename).read_text().splitlines():
  match=re.match(r'\[(\d\d:\d\d:\d\d\.\d+)\]',line)
  if not match:continue
  at=ms(match[1]);origin=at if origin is None else origin;t=at-origin
  m=re.search(r'RAW RX \+(\d+): ([0-9A-F ]+)',line)
  if m:
   off=int(m[1]);data=bytes.fromhex(m[2])
   if off==0:finish();raw=(t,bytearray())
   assert raw is not None and off==len(raw[1]);raw[1].extend(data)
   continue
  m=re.search(r'(Experimental TX|Control TX) \+000: ([0-9A-F ]+)',line)
  if m:
   finish();events.append(dict(t_ms=t,kind='TX',hex=bytes.fromhex(m[2]).hex(' ').upper()))
  elif any(x in line for x in ('Experimental frame submitted from','USB delivery confirmed after','Experimental observation finished')):
   finish();events.append(dict(t_ms=t,kind='event',text=line.split(']: ',1)[1]))
 finish()
 result.append(dict(trial=name,events=events))
Path('research/topics/frame-9/captures.json').write_text(json.dumps(result,indent=2)+'\n')
print('Validated and sanitized',len(result),'trials')
