"""Run against installed ESPHome in the existing Docker container; no device I/O."""
import copy
from pathlib import Path
import subprocess
import tempfile
import yaml

root = Path(__file__).resolve().parents[1]
secret_values = {
    "wifi_ssid": "ALDES_BUILD_ONLY", "wifi_password": "not-a-real-wifi-password",
    "api_encryption_key": "AQIDBAUGBwgJCgsMDQ4PEBESExQVFhcYGRobHB0eHyA=", "ota_password": "not-a-real-ota-password",
}
class Loader(yaml.SafeLoader):
    pass
Loader.add_constructor("!secret", lambda loader, node: secret_values[loader.construct_scalar(node)])
base = yaml.load((root / "examples/full.yaml").read_text(), Loader=Loader)

cases = []
def case(name, expected, change):
    config = copy.deepcopy(base)
    change(config)
    cases.append((name, expected, config))

case("vacation timestamp requires time source", False, lambda c: (c["aldes_usb"].pop("time_id"), c["aldes_usb"].pop("pac_clock")))
case("old combined vacation removed", False, lambda c: c["aldes_usb"].update(vacation={"name":"obsolete"}))
case("three-zone AIR", True, lambda c: (c["aldes_usb"].update(zones=c["aldes_usb"]["zones"][:3]), c["aldes_usb"].pop("ecs_mode"), c["aldes_usb"].pop("ecs_level")))
case("clock requires time source", False, lambda c: c["aldes_usb"].pop("time_id"))
case("separate setpoint numbers removed", False, lambda c: c["aldes_usb"]["zones"][0].update(setpoint={"name":"obsolete"}))
case("complete six-zone diagnostic", True, lambda c: None)
case("explicit settings writes", True, lambda c: c["aldes_usb"].update(diagnostic_mode=False, allow_writes=True))
case("passive minimal", True, lambda c: c.update(aldes_usb={}))
case("diagnostic navigation button", True, lambda c: c["aldes_usb"].update(navigation_test={"name":"Test USB navigation"}))
case("custom diagnostic reconnect button", True, lambda c: c["aldes_usb"].update(reconnect_usb={"name":"Reconnect USB manually"}))
case("custom diagnostic full reset button", True, lambda c: c["aldes_usb"].update(reset_usb={"name":"Reset USB stack manually"}))
def all_entities(c):
    c["sensor"] = [{"platform": "template", "id": "room_temperature", "name": "Independent temperature", "lambda": "return 20.0f;"}]
    c["aldes_usb"]["zones"] = [{"zone": i, "climate": {"name": f"K{i}"},
        "temperature": {"name": f"K{i} temperature"}, "temperature_sensor": "room_temperature"} for i in range(1,7)]
    c["aldes_usb"].update(ecs_mode={"name": "DHW mode"}, ecs_level={"name": "DHW gauge"}, automatic_recovery=True)
    for key in ("device_descriptors", "configuration_descriptors", "string_descriptors", "trace_drops", "bus_resets"):
        c["aldes_usb"]["diagnostics"][key] = {"name": key.replace("_", " ")}
case("six zones with AquaAIR and external temperatures", True, all_entities)
case("duplicate zone", False, lambda c: c["aldes_usb"]["zones"].append({"zone": 1}))
case("zone K7 unsupported", False, lambda c: c["aldes_usb"]["zones"].append({"zone": 7}))
case("zero zone", False, lambda c: c["aldes_usb"]["zones"].append({"zone": 0}))
case("diagnostic settings conflict", False, lambda c: c["aldes_usb"].update(allow_writes=True))
case("native tinyusb conflict", False, lambda c: c.update(tinyusb={}))
case("native CDC conflict", False, lambda c: c.update(usb_cdc_acm={}))
case("USB host conflict", False, lambda c: c.update(usb_host={}))
case("CDC console conflict", False, lambda c: c["logger"].update(hardware_uart="USB_CDC"))
case("JTAG PHY conflict", False, lambda c: c["logger"].update(hardware_uart="USB_SERIAL_JTAG"))
case("D- pin conflict", False, lambda c: c.update(binary_sensor=[{"platform":"gpio", "name":"Conflicting pin", "pin":19}]))
case("D+ pin conflict", False, lambda c: c.update(output=[{"platform":"gpio", "id":"conflicting_pin", "pin":20}]))
case("S2 unsupported", False, lambda c: c["esp32"].update(board="esp32-s2-saola-1", variant="esp32s2"))
case("Arduino unsupported", False, lambda c: c["esp32"].update(framework={"type":"arduino"}))

for name, expected, config in cases:
    with tempfile.NamedTemporaryFile(mode="w", prefix="validation-", suffix=".yaml", dir=root / "examples", delete=False) as out:
        yaml.safe_dump(config, out, allow_unicode=True)
        path = Path(out.name)
    try:
        result = subprocess.run(["esphome", "config", str(path)], capture_output=True, text=True)
        if expected and result.returncode == 0:
            if any("temperature" in z for z in config["aldes_usb"].get("zones", [])):
                assert "state_class: measurement" in result.stdout
            if any(k in config["aldes_usb"] for k in ("pac_clock", "vacation_departure", "vacation_return")):
                assert "device_class: timestamp" in result.stdout
        if (result.returncode == 0) != expected:
            raise AssertionError(f"{name}: expected valid={expected}\n{result.stdout}\n{result.stderr}")
    finally:
        path.unlink()
    print(f"PASS YAML: {name}")

# Compile the all-features configuration separately through the normal toolchain.
full = copy.deepcopy(base)
all_entities(full)
full["esphome"]["name"] = "aldes-gateway-all-features"
(root / "examples/all-features-test.yaml").write_text(yaml.safe_dump(full, allow_unicode=True))
print(f"PASS: {len(cases)} YAML validation cases; all-features-test.yaml prepared")
