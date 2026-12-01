"""Keep the native fixture bytes tied to the single provenance-bearing corpus."""
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
rows = json.loads((root / 'research/topics/tflow/fixtures.json').read_text())
header = (root / 'tests/fixtures/tflow_reports.h').read_text()
arrays = re.findall(r'= \{([^}]+)\}', header)
assert len(rows) == len(arrays) == 2
for row, array in zip(rows, arrays):
    data = bytes.fromhex(row['hex'])
    assert bytes(int(x, 16) for x in re.findall(r'0x([0-9A-F]{2})', array)) == data
    assert row['source'].startswith('https://') and row['context']
    assert len(data) == 77 and data[:4] == bytes.fromhex('33FF4C33') and data[75] == 0x32 and sum(data) % 256 == 0
print('PASS T.Flow fixture provenance and native bytes')
