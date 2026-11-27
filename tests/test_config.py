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
Loader.add_constructor("!lambda", lambda loader, node: loader.construct_scalar(node))
base = yaml.load((root / "examples/developer.yaml").read_text(), Loader=Loader)

user_example = yaml.load((root / "examples/full.yaml").read_text(), Loader=Loader)
cases = [("user example", True, user_example)]
def case(name, expected, change):
    config = copy.deepcopy(base)
    change(config)
    cases.append((name, expected, config))

case("vacation timestamp requires time source", False, lambda c: (c["aldes_usb"].pop("time_id"), c["aldes_usb"].pop("pac_clock")))
case("old combined vacation removed", False, lambda c: c["aldes_usb"].update(vacation={"name":"obsolete"}))
case("three-zone AIR", True, lambda c: (c["aldes_usb"].update(zones=c["aldes_usb"]["zones"][:3]), c["aldes_usb"].pop("ecs_mode"), c["aldes_usb"].pop("ecs_level")))
air_probes = ("air_coil_th5_temperature", "air_coil_th6_temperature", "gas_line_th3_temperature", "outdoor_exchanger_thor1_temperature")
def add_air_probes(c):
    c["aldes_usb"]["model"] = "AIR"
    for key in ("dhw_top_temperature", "dhw_bottom_temperature", "gas_temperature", "outside_exchanger_temperature", "compressor_outlet_temperature"):
        c["aldes_usb"]["secondary"].pop(key, None)
    c["aldes_usb"]["secondary"].update({key: {"name": key} for key in air_probes})
case("AIR technical probes", True, add_air_probes)
def add_unknown(c):
    add_air_probes(c)
    c["aldes_usb"]["secondary"]["unknown_sensor_55_56"] = {"name": "Unknown Sensor 55-56 (Unconfirmed)"}
case("AIR unknown sensor", True, add_unknown)
case("AquaAIR rejects unknown AIR sensor", False, lambda c: c["aldes_usb"]["secondary"].update(unknown_sensor_55_56={"name":"unknown"}))
case("AquaAIR rejects AIR technical probe", False, lambda c: c["aldes_usb"]["secondary"].update(air_coil_th5_temperature={"name":"probe"}))
case("clock requires time source", False, lambda c: c["aldes_usb"].pop("time_id"))
case("separate setpoint numbers removed", False, lambda c: c["aldes_usb"]["zones"][0].update(setpoint={"name":"obsolete"}))
case("complete six-zone diagnostic", True, lambda c: None)
case("explicit settings writes", True, lambda c: c["aldes_usb"].update(allow_writes=True))
case("removed individual off option", False, lambda c: c["aldes_usb"].update(experimental_individual_off=True))
case("developer tools suppressed while writing", True, lambda c: c["aldes_usb"].update(developer_mode=False, allow_writes=True))
case("developer tools with writes", True, lambda c: c["aldes_usb"].update(developer_mode=True, allow_writes=True))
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
case("removed diagnostic mode", False, lambda c: c["aldes_usb"].update(diagnostic_mode=True))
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
            validated = yaml.load(result.stdout, Loader=Loader)["aldes_usb"]
            assert validated["developer_mode"] == config["aldes_usb"].get("developer_mode", False)
            assert validated["last_message"]["entity_category"] == "diagnostic"
            assert not validated["last_message"].get("disabled_by_default", False)
            secondary = validated.get("secondary", {})
            for key in ("outside_temperature", "heating_energy", "total_energy"):
                if key in secondary:
                    assert secondary[key].get("entity_category") != "diagnostic"
                    assert not secondary[key].get("disabled_by_default", False)
            for key in ("program_a_schedule", "program_b_schedule", "program_c_schedule", "program_d_schedule"):
                if key in secondary:
                    assert secondary[key]["disabled_by_default"] is True
                    assert secondary[key].get("entity_category") != "diagnostic"
            for key in ("top_version", "heating_minimum", "dhw_top_temperature", "heating_cost", "peak_energy_tariff", "off_peak_energy_tariff", "indoor_fan_speed"):
                if key in secondary:
                    assert secondary[key]["entity_category"] == "diagnostic"
                    assert secondary[key]["disabled_by_default"] is True
            for key in air_probes:
                if key in secondary:
                    probe = secondary[key]
                    assert probe["disabled_by_default"] is True and probe["entity_category"] == "diagnostic"
                    assert probe["device_class"] == "temperature" and probe["state_class"] == "measurement"
            if "unknown_sensor_55_56" in secondary:
                unknown = secondary["unknown_sensor_55_56"]
                assert unknown["entity_category"] == "diagnostic" and unknown["disabled_by_default"] is True
                assert unknown["accuracy_decimals"] == 2 and not unknown.get("unit_of_measurement") and not unknown.get("device_class")
            if "indoor_fan_speed" in secondary:
                fan = secondary["indoor_fan_speed"]
                assert fan["accuracy_decimals"] == 1 and fan["unit_of_measurement"] == "rpm"
                assert fan["state_class"] == "measurement" and fan["icon"] == "mdi:fan"
            for key in ("peak_energy_tariff", "off_peak_energy_tariff"):
                if key in secondary:
                    assert secondary[key]["accuracy_decimals"] == 3 and secondary[key]["unit_of_measurement"] == "€/kWh"
            if "active_temperature_setback" in validated:
                entity = validated["active_temperature_setback"]
                assert entity["entity_category"] == "diagnostic" and entity["disabled_by_default"] is True
                assert entity["accuracy_decimals"] == 1 and entity["device_class"] == "temperature" and entity["state_class"] == "measurement"
            if "valve_routing" in validated:
                assert validated["valve_routing"]["entity_category"] == "diagnostic"
                assert validated["valve_routing"]["disabled_by_default"] is True
            for key in ("usb_mounted", "data_available", "writes_available", "last_command", "frame_errors"):
                if key in validated.get("diagnostics", {}):
                    entity = validated["diagnostics"][key]
                    assert entity["entity_category"] == "diagnostic" and entity["disabled_by_default"] is True
            if "pac_clock" in validated:
                assert validated["pac_clock"]["disabled_by_default"] is True
            if any("temperature" in z for z in config["aldes_usb"].get("zones", [])):
                assert "state_class: measurement" in result.stdout
            if any(k in config["aldes_usb"] for k in ("pac_clock", "vacation_departure", "vacation_return")):
                assert "device_class: timestamp" in result.stdout
        if (result.returncode == 0) != expected:
            raise AssertionError(f"{name}: expected valid={expected}\n{result.stdout}\n{result.stderr}")
    finally:
        path.unlink()
    print(f"PASS YAML: {name}")

print(f"PASS: {len(cases)} YAML validation cases")
