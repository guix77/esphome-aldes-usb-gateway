"""Compile the logging matrix and examples with fictional credentials; never upload.

Run in the existing ESPHome container after staging this repository. An optional
--personal YAML is also compiled with credentials replaced and a local component.
All variants use one isolated build directory and run sequentially.
"""
import argparse
import copy
from pathlib import Path
import subprocess

import yaml

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--personal", type=Path)
args = parser.parse_args()

class Loader(yaml.SafeLoader):
    pass

Loader.add_constructor("!secret", lambda loader, node: "build-only-placeholder")
Loader.add_constructor("!lambda", lambda loader, node: loader.construct_scalar(node))

def load(path):
    config = yaml.load(path.read_text(), Loader=Loader)
    config["wifi"] = {"ssid": "ALDES_BUILD_ONLY", "password": "not-a-real-wifi-password"}
    config["api"] = {"encryption": {"key": "AQIDBAUGBwgJCgsMDQ4PEBESExQVFhcYGRobHB0eHyA="}}
    config["ota"] = [{"platform": "esphome", "password": "not-a-real-ota-password"}]
    config["external_components"] = [{"source": {"type": "local", "path": "../../components"}, "components": ["aldes_usb"]}]
    # Every case shares this build cache, separate from normal device builds.
    config["esphome"]["name"] = "aldes-cleanup-validation"
    config["esphome"]["build_path"] = str(root / "build/compile-validation")
    return config

cases = [("user", load(root / "examples/full.yaml"))]
developer_config = load(root / "examples/developer.yaml")
for developer in (False, True):
    for raw in (False, True):
        config = copy.deepcopy(developer_config)
        config["aldes_usb"].update(developer_mode=developer, raw_logging=raw)
        cases.append((f"developer-{int(developer)}-raw-{int(raw)}", config))
if args.personal:
    cases.append(("personal-AIR", load(args.personal)))

output = root / "build/validation-configs"
output.mkdir(parents=True, exist_ok=True)
for label, config in cases:
    path = output / f"{label}.yaml"
    path.write_text(yaml.safe_dump(config, allow_unicode=True))
    log = output / f"{label}.log"
    print(f"Compiling {label} (fictional credentials, no upload)", flush=True)
    with log.open("w") as stream:
        result = subprocess.run(["esphome", "compile", str(path)], stdout=stream, stderr=subprocess.STDOUT)
    if result.returncode:
        print("\n".join(log.read_text().splitlines()[-80:]), flush=True)
        raise SystemExit(result.returncode)
    generated = (root / "build/compile-validation/src/main.cpp").read_text()
    for retired in ("NavigationTestButton", "Page22Button", "Page23Button", "RewriteSetpointButton", "ExperimentalK6Button"):
        assert retired not in generated, (label, retired)
    assert ("DebugK1Button" in generated) == config["aldes_usb"]["developer_mode"]
    for flag in ("developer_mode", "raw_logging"):
        assert f"set_{flag}({str(config['aldes_usb'][flag]).lower()})" in generated
    # Nominal diagnostics must be generated even when developer mode is off.
    if label == "developer-0-raw-0":
        for index in (4, 5, 10, 15):
            assert f"set_diagnostic_sensor({index}," in generated
        for index in (0, 1, 2):
            assert f"set_diagnostic_text({index}," in generated
    for line in log.read_text().splitlines():
        if any(marker in line for marker in ("RAM:", "Flash:", "SUCCESS", "Successfully compiled")):
            print(line, flush=True)
    print(f"PASS compile/codegen: {label}", flush=True)
print(f"PASS: {len(cases)} ESP32-S3 configurations compiled; no upload", flush=True)
