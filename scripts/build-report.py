"""Record local source and firmware hashes after a successful isolated build."""
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
artifacts = root / "build/artifacts"
paths = sorted(p for p in (root / "components/aldes_usb").glob("*") if p.is_file())
paths += [root / "examples/three-zones.yaml"]
hashes = {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
binary_hashes = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in artifacts.glob("*") if p.is_file() and p.name != "build-report.json"}
report = {"built_at_utc": datetime.now(timezone.utc).isoformat(), "target": "ESP32-S3 N16R8 / ESP-IDF",
          "credentials": "user-supplied secrets" if "--configured" in sys.argv else "fictional build-only credentials; recompile before flashing",
          "hardware_validated": False, "source_sha256": hashes, "artifact_sha256": binary_hashes}
(artifacts / "build-report.json").write_text(json.dumps(report, indent=2) + "\n")
print(f"Firmware and source hashes saved in {artifacts}")
