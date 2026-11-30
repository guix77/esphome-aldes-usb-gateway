"""Validate against ESPHome 2026.11.0; CLI or container, no device I/O."""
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
for filename in ("full-air.yaml", "developer-air.yaml"):
    cases.append((f"expanded {filename}", True, yaml.load((root / "examples" / filename).read_text(), Loader=Loader)))
def case(name, expected, change):
    config = copy.deepcopy(base)
    change(config)
    cases.append((name, expected, config))

case("vacation timestamp requires time source", False, lambda c: (c["aldes_usb"].pop("time_id"), c["aldes_usb"].pop("pac_clock")))
case("old combined vacation removed", False, lambda c: c["aldes_usb"].update(vacation={"name":"obsolete"}))
case("three-zone AIR", True, lambda c: (c["aldes_usb"].update(model="AIR", zones=c["aldes_usb"]["zones"][:3]), [c["aldes_usb"]["secondary"].pop(k, None) for k in ("dhw_top_temperature", "dhw_bottom_temperature", "gas_temperature", "outside_exchanger_temperature", "compressor_outlet_temperature")], c["aldes_usb"].pop("ecs_mode"), c["aldes_usb"].pop("ecs_level")))
air_probes = ("air_coil_th5_temperature", "air_coil_th6_temperature", "gas_line_th3_temperature", "outdoor_exchanger_thor1_temperature")
def add_air_probes(c):
    c["aldes_usb"]["model"] = "AIR"
    for key in ("dhw_top_temperature", "dhw_bottom_temperature", "gas_temperature", "outside_exchanger_temperature", "compressor_outlet_temperature"):
        c["aldes_usb"]["secondary"].pop(key, None)
    c["aldes_usb"]["secondary"].update({key: {"name": key} for key in air_probes})
case("AIR technical probes", True, add_air_probes)
case("AIR explicit fan disabled override", True, lambda c: (add_air_probes(c), c["aldes_usb"]["secondary"]["indoor_fan_speed"].update(disabled_by_default=True)))
case("AquaAIR explicit fan enabled override", True, lambda c: c["aldes_usb"]["secondary"]["indoor_fan_speed"].update(disabled_by_default=False))
def add_unknown(c):
    add_air_probes(c)
    c["aldes_usb"]["secondary"]["unknown_sensor_55_56"] = {"name": "Unknown Sensor 55-56 (Unconfirmed)"}
case("removed AIR unknown sensor", False, add_unknown)
case("AquaAIR rejects unknown AIR sensor", False, lambda c: c["aldes_usb"]["secondary"].update(unknown_sensor_55_56={"name":"unknown"}))
case("AquaAIR rejects AIR technical probe", False, lambda c: c["aldes_usb"]["secondary"].update(air_coil_th5_temperature={"name":"probe"}))
def enable_polling(c):
    add_air_probes(c)
    c["aldes_usb"].update(allow_writes=True, secondary_polling={"enabled":True, "technical_interval":"15min", "allow_temporary_setpoint_return":True})
case("automatic AIR acquisition", True, enable_polling)
case("technical interval too short", False, lambda c: c["aldes_usb"].update(secondary_polling={"technical_interval":"1min"}))
case("temporary return requires writes", False, lambda c: c["aldes_usb"].update(model="AIR",secondary_polling={"enabled":True,"allow_temporary_setpoint_return":True}))
case("temporary return rejects AquaAIR", False, lambda c: c["aldes_usb"].update(allow_writes=True,secondary_polling={"enabled":True,"allow_temporary_setpoint_return":True}))
def user_acquisition(c):
    c["aldes_usb"]["developer_mode"]=False
    for key in ("refresh_system_information","refresh_tariffs_and_limits","refresh_weekly_schedules","start_technical_monitoring","resume_normal_operation","temperature_limits_source","effective_heating_min","effective_heating_max","effective_cooling_min","effective_cooling_max"):
        c["aldes_usb"][key]={"name":key}
    c["aldes_usb"].update(fallback_temperature_limits={"heating_min":16,"heating_max":24,"cooling_min":22,"cooling_max":31},pac_identity="test-unit")
case("user acquisition buttons and local limits",True,user_acquisition)
case("inverted fallback limits",False,lambda c:c["aldes_usb"].update(fallback_temperature_limits={"heating_min":25,"heating_max":24}))
case("fractional fallback limits",False,lambda c:c["aldes_usb"].update(fallback_temperature_limits={"heating_min":16.1}))
case("empty PAC identity",False,lambda c:c["aldes_usb"].update(pac_identity=""))
case("clock requires time source", False, lambda c: c["aldes_usb"].pop("time_id"))
case("separate setpoint numbers removed", False, lambda c: c["aldes_usb"]["zones"][0].update(setpoint={"name":"obsolete"}))
for developer in (False, True):
    for raw in (False, True):
        case(f"logging developer={developer} raw={raw}", True,
             lambda c, developer=developer, raw=raw: c["aldes_usb"].update(developer_mode=developer, raw_logging=raw))
case("user USB diagnostics", True, lambda c: c["aldes_usb"].update(developer_mode=False,
     diagnostics={key: {"name":key} for key in ("status","active_page","last_command","usb_errors","queue_overflows","bus_resets","recovery_attempts","report26_age")}))
# All operational diagnostics: both modes, including explicit inverse overrides.
OPERATIONAL_DEFAULTS = {
    "usb_mounted": False, "data_available": False, "active_page": False, "status": False,
    "writes_available": True, "last_command": True, "recovery_attempts": True,
    "usb_errors": True, "queue_overflows": True, "frame_errors": True,
    "bus_resets": True, "report26_age": True,
}
for developer in (False, True):
    for override in (False, True):
        def diagnostic_matrix(c, developer=developer, override=override):
            c["aldes_usb"]["developer_mode"] = developer
            c["aldes_usb"]["diagnostics"] = {
                key: {"name": key, **({"disabled_by_default": not (normal and not developer)} if override else {})}
                for key, normal in OPERATIONAL_DEFAULTS.items()
            }
            c["aldes_usb"]["last_message"] = {"name": "Last message", **({"disabled_by_default": True} if override else {})}
        case(f"operational diagnostics developer={developer} override={override}", True, diagnostic_matrix)
for developer in (False, True):
    for override in (False, True):
        def cost_override(c, developer=developer, override=override):
            c["aldes_usb"]["developer_mode"] = developer
            c["aldes_usb"]["secondary"].update({key: {"name": key, "disabled_by_default": override}
                for key in ("cooling_cost", "heating_cost", "total_cost", "dhw_cost")})
            c["aldes_usb"]["pac_clock"]["disabled_by_default"] = override
        case(f"cost and clock overrides developer={developer} value={override}", True, cost_override)
case("complete six-zone diagnostic", True, lambda c: None)
case("explicit settings writes", True, lambda c: c["aldes_usb"].update(allow_writes=True))
case("removed individual off option", False, lambda c: c["aldes_usb"].update(experimental_individual_off=True))
case("developer tools suppressed while writing", True, lambda c: c["aldes_usb"].update(developer_mode=False, allow_writes=True))
case("developer tools with writes", True, lambda c: c["aldes_usb"].update(developer_mode=True, allow_writes=True))
case("passive minimal", True, lambda c: c.update(aldes_usb={}))
for removed in ("navigation_test", "advance_page22", "advance_page23", "rewrite_current_setpoint", "experimental_k6_16", "experimental_k6_zero"):
    case("removed tool " + removed, False, lambda c, key=removed: c["aldes_usb"].update({key: {"name": "Removed"}}))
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
case("zone K10 unsupported", False, lambda c: c["aldes_usb"]["zones"].append({"zone": 10}))
case("removed extra-slot entities", False, lambda c: c["aldes_usb"].update(experimental_report21={"k7_setpoint":{"name":"Removed"}}))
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
            assert validated["last_message"].get("disabled_by_default", False) == config["aldes_usb"].get("last_message", {}).get("disabled_by_default", False)
            for key in [*(f"ack_{p:02x}" for p in range(0x20, 0x29)), "pong_13", "experimental_k1_plus", "experimental_k1_minus", "reconnect_usb", "reset_usb"]:
                if key in validated and "disabled_by_default" not in config["aldes_usb"].get(key, {}):
                    assert not validated[key].get("disabled_by_default", False), key
            for key in ("rx_packets", "valid_frames", "invalid_frames", "get_line_coding", "set_line_coding", "set_control_line_state", "send_break", "device_descriptors", "configuration_descriptors", "string_descriptors", "trace_drops", "report_age", "last_report_age", "recognized_interruptions", "report24_age", "command_pending", "report21_fresh"):
                if key in validated.get("diagnostics", {}) and "disabled_by_default" not in config["aldes_usb"].get("diagnostics", {}).get(key, {}):
                    assert not validated["diagnostics"][key].get("disabled_by_default", False), key
            for key in ("refresh_system_information", "refresh_tariffs_and_limits", "refresh_weekly_schedules", "start_technical_monitoring", "resume_normal_operation"):
                if key in validated:
                    assert validated[key]["entity_category"] == "diagnostic"
                    assert not validated[key].get("disabled_by_default", False)
            secondary = validated.get("secondary", {})
            for key, entity in secondary.items():
                if key.endswith("_cost"): assert entity["state_class"] == "total"
                if key.endswith("_energy"): assert entity["state_class"] == "total_increasing"
            for key in ("program_a", "program_b", "program_c", "program_d"):
                if key in secondary and "disabled_by_default" not in config["aldes_usb"].get("secondary", {}).get(key, {}):
                    assert not secondary[key].get("disabled_by_default", False), key
            for key in ("outside_temperature", "heating_energy", "total_energy"):
                if key in secondary:
                    assert secondary[key].get("entity_category") != "diagnostic"
                    assert not secondary[key].get("disabled_by_default", False)
            for key in ("program_a_schedule", "program_b_schedule", "program_c_schedule", "program_d_schedule"):
                if key in secondary:
                    assert secondary[key]["disabled_by_default"] is False
                    assert secondary[key].get("entity_category") != "diagnostic"
            for key in ("dhw_top_temperature",):
                if key in secondary:
                    assert secondary[key]["entity_category"] == "diagnostic"
                    assert secondary[key]["disabled_by_default"] == (not validated["developer_mode"])
            for key in ("top_version", "bottom_version", "heating_minimum", "heating_maximum", "cooling_minimum", "cooling_maximum", "peak_energy_tariff", "off_peak_energy_tariff"):
                if key in secondary:
                    assert secondary[key]["entity_category"] == "diagnostic" and not secondary[key]["disabled_by_default"]
            if "indoor_fan_speed" in secondary:
                assert secondary["indoor_fan_speed"]["disabled_by_default"] == config["aldes_usb"]["secondary"]["indoor_fan_speed"].get("disabled_by_default", validated["model"] == "AQUAAIR" and not validated["developer_mode"])
            for key in ("heating_cost", "cooling_cost", "total_cost", "dhw_cost"):
                if key in secondary:
                    assert secondary[key]["disabled_by_default"] == config["aldes_usb"]["secondary"][key].get("disabled_by_default", not validated["developer_mode"])
                    assert secondary[key].get("entity_category") != "diagnostic"
            for key in air_probes:
                if key in secondary:
                    probe = secondary[key]
                    assert probe["disabled_by_default"] is False and probe["entity_category"] == "diagnostic"
                    assert probe["device_class"] == "temperature" and probe["state_class"] == "measurement"
            if "indoor_fan_speed" in secondary:
                fan = secondary["indoor_fan_speed"]
                assert fan["accuracy_decimals"] == 1 and fan["unit_of_measurement"] == "rpm"
                assert fan["state_class"] == "measurement" and fan["icon"] == "mdi:fan"
            for key in ("peak_energy_tariff", "off_peak_energy_tariff"):
                if key in secondary:
                    assert secondary[key]["accuracy_decimals"] == 3 and secondary[key]["unit_of_measurement"] == "€/kWh"
            if "active_temperature_setback" in validated:
                entity = validated["active_temperature_setback"]
                assert entity["entity_category"] == "diagnostic" and entity["disabled_by_default"] == (not validated["developer_mode"])
                assert entity["accuracy_decimals"] == 1 and entity["device_class"] == "temperature" and entity["state_class"] == "measurement"
            if "valve_routing" in validated:
                assert validated["valve_routing"]["entity_category"] == "diagnostic"
                assert validated["valve_routing"]["disabled_by_default"] == (not validated["developer_mode"])
            for key, normal_disabled in OPERATIONAL_DEFAULTS.items():
                if key in validated.get("diagnostics", {}):
                    entity = validated["diagnostics"][key]
                    explicit = config["aldes_usb"].get("diagnostics", {}).get(key, {})
                    expected_disabled = explicit.get("disabled_by_default", normal_disabled and not validated["developer_mode"] if key in ("writes_available", "last_command", "usb_mounted", "data_available", "active_page", "status") else False)
                    assert entity["entity_category"] == "diagnostic"
                    assert entity["disabled_by_default"] == expected_disabled, (name, key, entity)
            if "pac_clock" in validated:
                assert validated["pac_clock"]["disabled_by_default"] == config["aldes_usb"].get("pac_clock", {}).get("disabled_by_default", False)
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
