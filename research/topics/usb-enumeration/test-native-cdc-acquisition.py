"""Run the experiment's host-only test with existing anonymized navigation frames."""
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[3]
TOPIC = Path(__file__).resolve().parent
BUILD = ROOT / "build/native-cdc-acquisition-test"
BUILD.mkdir(parents=True, exist_ok=True)
rows = json.loads((ROOT / "research/captures/navigation-2026-11-30.json").read_text())
fixtures = []
for page in (0x20, 0x25, 0x26, 0x27, 0x28, 0x21):
    row = next(r for r in rows if r["kind"] == "RAW RX" and int(r["page"], 16) == page)
    data = bytes.fromhex(row["hex"])
    assert len(data) == row["length"] == data[2] and sum(data) % 256 == 0
    fixtures.append(f"static const uint8_t rx_{page:02x}[]={{" + ",".join(hex(b) for b in data) + "};")
    if page != 0x21:
        ack = next(r for r in rows if r["kind"] == "Control TX" and int(r["page"], 16) == page)
        data = bytes.fromhex(ack["hex"])
        assert len(data) == 8 and sum(data) % 256 == 0
        fixtures.append(f"static const uint8_t ack_{page:02x}[]={{" + ",".join(hex(b) for b in data) + "};")
(BUILD / "native_acquisition_fixtures.h").write_text("#pragma once\n#include <cstdint>\n" + "\n".join(fixtures) + "\n")
subprocess.run([
    os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror", "-g",
    "-fsanitize=address,undefined", "-I", str(ROOT / "tests/stubs"),
    "-I", str(ROOT / "components/aldes_usb"), "-I", str(BUILD),
    str(ROOT / "components/aldes_usb/protocol.cpp"), str(TOPIC / "test-native-cdc-acquisition.cpp"),
    "-o", str(BUILD / "test"),
], check=True)
subprocess.run([str(BUILD / "test")], check=True)
