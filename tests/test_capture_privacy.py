"""Check installation-ID redaction in public captures and captured native fixtures."""
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
# Complete or partial P22 in spaced hex, compact hex, or captured C byte arrays.
PATTERNS = (
    re.compile(r'\b(?:fa|ff)\s+fd\s+70\s+ff\s+22(?:\s+[0-9a-f]{2}){4,107}\b', re.I),
    re.compile(r'(?<![0-9a-f])(?:fa|ff)fd70ff22[0-9a-f]{8,214}(?![0-9a-f])', re.I),
    re.compile(r'0x(?:fa|ff)\s*,\s*0xfd\s*,\s*0x70\s*,\s*0xff\s*,\s*0x22(?:\s*,\s*0x[0-9a-f]{1,2}){4,107}', re.I),
)


def p22_excerpts(text):
    for index, pattern in enumerate(PATTERNS):
        for match in pattern.finditer(text):
            data = (bytes(int(v, 16) for v in re.findall(r'0x([0-9a-f]+)', match[0], re.I))
                    if index == 2 else bytes.fromhex(match[0]))
            yield text.count('\n', 0, match.start()) + 1, data


def validate():
    paths = subprocess.check_output(['git', 'ls-files', 'research', 'tests/fixtures'], cwd=ROOT, text=True).splitlines()
    count = 0
    for name in paths:
        path = ROOT / name
        if path.suffix not in ('.md', '.json', '.jsonl', '.h', '.csv', '.txt', '.log'):
            continue
        for line, data in p22_excerpts(path.read_text()):
            assert not any(data[5:9]), f'{name}:{line}: P22 installation ID is not redacted'
            if len(data) == 112:
                assert data[-2] == 254 and sum(data) % 256 == 0, f'{name}:{line}: invalid normalized P22'
            count += 1
    assert count, 'No public P22 evidence inspected'
    return count


if __name__ == '__main__':
    print(f'PASS installation-ID privacy: {validate()} public P22 excerpts/fixtures')
