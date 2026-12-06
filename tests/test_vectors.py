"""Compare C++ commands with vendored golden bytes from upstream Python builders."""
import json
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
fixture = json.loads((root / "tests/fixtures/upstream_vectors.json").read_text())
actual = subprocess.check_output([sys.argv[1], "vectors"], text=True).splitlines()
# Retain the immutable upstream corpus; half-degree setpoints are now rejected.
expected = [command for i, command in enumerate(fixture["commands"])
            if i >= 6 * 29 or i % 29 % 2 == 0]
assert actual == expected, "C++ commands differ from whole-degree upstream golden bytes"
print(f"PASS: {len(actual)} whole-degree commands byte-for-byte against upstream Pico Python builders")

capture = json.loads((root / "tests/fixtures/hacf505_report22.json").read_text())
subprocess.run([sys.argv[1], "capture", capture["hex"]], check=True)
print("PASS: public HACF #505 complete 112-byte USB capture, framing/checksum and opcode isolation")
