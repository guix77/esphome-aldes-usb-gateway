"""Aldes ConnectBox USB device clone for ESP32-S3 (ESP-IDF only)."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import final_validate as fv, pins
from esphome.components import esp32, climate, select, sensor, binary_sensor, text_sensor, button, switch, time
from esphome.const import CONF_ID

DEPENDENCIES = ["esp32"]
AUTO_LOAD = ["climate", "select", "sensor", "binary_sensor", "text_sensor", "button", "switch", "time"]
CONFLICTS_WITH = ["tinyusb", "usb_cdc_acm", "usb_host", "tinyusb_keyboard"]
MULTI_CONF = False
ns = cg.esphome_ns.namespace("aldes_usb")
AldesUSB = ns.class_("AldesUSB", cg.Component)
DiscoveryUSB = ns.class_("DiscoveryUSB", cg.Component)
ZoneClimate = ns.class_("ZoneClimate", climate.Climate)
ModeSelect = ns.class_("ModeSelect", select.Select)
VacationClearButton = ns.class_("VacationClearButton", button.Button)
ReconnectUSBButton = ns.class_("ReconnectUSBButton", button.Button)
DebugK1Button = ns.class_("DebugK1Button", button.Button)
PongButton = ns.class_("PongButton", button.Button)
AckButton = ns.class_("AckButton", button.Button)
ResetUSBButton = ns.class_("ResetUSBButton", button.Button)
RecoverySwitch = ns.class_("RecoverySwitch", switch.Switch)
AcquisitionButton = ns.class_("AcquisitionButton", button.Button)
ObservedSensor = ns.class_("ObservedSensor", sensor.Sensor)
ObservedTextSensor = ns.class_("ObservedTextSensor", text_sensor.TextSensor)

AIR_MODES = ["Off", "Heating comfort", "Heating eco", "Heating program A", "Heating program B",
             "Cooling comfort", "Cooling boost", "Cooling program C", "Cooling program D"]
ECS_MODES = ["Off", "On", "Boost"]

ZONE_SCHEMA = cv.Schema({
    cv.Required("zone"): cv.int_range(min=1, max=6),
    cv.Optional("climate"): climate.climate_schema(ZoneClimate),
    cv.Optional("temperature"): sensor.sensor_schema(ObservedSensor, unit_of_measurement="°C", accuracy_decimals=2,
                                                              device_class="temperature", state_class="measurement"),
    cv.Optional("temperature_sensor"): cv.use_id(sensor.Sensor),
})

DIAGNOSTIC_SENSORS = {
    "report_age": dict(unit_of_measurement="s", accuracy_decimals=1),
    "rx_packets": dict(accuracy_decimals=0),
    "valid_frames": dict(accuracy_decimals=0),
    "invalid_frames": dict(accuracy_decimals=0),
    "usb_errors": dict(accuracy_decimals=0),
    "queue_overflows": dict(accuracy_decimals=0),
    "get_line_coding": dict(accuracy_decimals=0),
    "set_line_coding": dict(accuracy_decimals=0),
    "set_control_line_state": dict(accuracy_decimals=0),
    "send_break": dict(accuracy_decimals=0),
    "recovery_attempts": dict(accuracy_decimals=0),
    "device_descriptors": dict(accuracy_decimals=0),
    "configuration_descriptors": dict(accuracy_decimals=0),
    "string_descriptors": dict(accuracy_decimals=0),
    "trace_drops": dict(accuracy_decimals=0),
    "bus_resets": dict(accuracy_decimals=0),
    "last_report_age": dict(unit_of_measurement="s", accuracy_decimals=1),
    "recognized_interruptions": dict(accuracy_decimals=0),
    "frame_errors": dict(accuracy_decimals=0),
    "report24_age": dict(unit_of_measurement="s", accuracy_decimals=1),
    "report26_age": dict(unit_of_measurement="s", accuracy_decimals=1),
}
DIAGNOSTIC_TEXT = ("status", "active_page", "last_command")
DIAGNOSTIC_BINARY = ("usb_mounted", "data_available", "command_pending", "report21_fresh", "writes_available")

def validate_zones(config):
    zones = [z["zone"] for z in config.get("zones", [])]
    if len(zones) != len(set(zones)):
        raise cv.Invalid("Each zone K1-K6 may be configured only once")
    if any(key in config for key in ("pac_clock", "vacation_departure", "vacation_return")) and "time_id" not in config:
        raise cv.Invalid("Timestamp entities require time_id referencing a standard ESPHome time component with the PAC timezone")
    interval = config.get("energy_poll_interval")
    if interval is not None and 0 < interval.total_milliseconds < 900000:
        raise cv.Invalid("energy_poll_interval must be disabled (0s) or at least 15min")
    secondary = config.get("secondary", {})
    air_only = ("compressor_target_frequency", "compressor_frequency", "air_coil_th5_temperature", "air_coil_th6_temperature", "gas_line_th3_temperature", "outdoor_exchanger_thor1_temperature")
    aqua_only = ("dhw_top_temperature", "dhw_bottom_temperature", "gas_temperature", "outside_exchanger_temperature", "compressor_outlet_temperature")
    if any(k in secondary for k in (aqua_only if config.get("model", "AIR") == "AIR" else air_only)):
        raise cv.Invalid("secondary temperature/frequency fields must match the selected model")
    polling = config.get("secondary_polling", {})
    if polling.get("enabled") and polling.get("allow_temporary_setpoint_return"):
        if config.get("model", "AIR") != "AIR" or not config.get("allow_writes"):
            raise cv.Invalid("Automatic temporary setpoint return requires model AIR and allow_writes: true")
    limits=config.get("fallback_temperature_limits")
    if limits:
        if limits["heating_min"] >= limits["heating_max"] or limits["cooling_min"] >= limits["cooling_max"]:
            raise cv.Invalid("Temperature limit minimum must be below maximum")
        if any(abs(v*2-round(v*2)) > 0.001 for v in limits.values()):
            raise cv.Invalid("Temperature limits must use 0.5 degree steps")
    return config

ACQUISITION_BUTTONS = {"refresh_system_information":0x20,"refresh_tariffs_and_limits":0x22,
 "refresh_weekly_schedules":0x23,"start_technical_monitoring":0x24,"resume_normal_operation":0x21}
LIMIT_KEYS=("heating_min","heating_max","cooling_min","cooling_max")
SECONDARY_SENSORS = {
 "top_version": (0, "", None, None), "bottom_version": (1, "", None, None),
 "heating_minimum": (2,"°C","temperature","measurement"), "heating_maximum": (3,"°C","temperature","measurement"),
 "cooling_minimum": (4,"°C","temperature","measurement"), "cooling_maximum": (5,"°C","temperature","measurement"),
 "peak_energy_tariff": (20,"€/kWh",None,None), "off_peak_energy_tariff": (21,"€/kWh",None,None),
 "outside_temperature": (6,"°C","temperature","measurement"),
 "indoor_fan_speed": (22,"rpm",None,"measurement"),
 "air_coil_th5_temperature": (23,"°C","temperature","measurement"), "air_coil_th6_temperature": (24,"°C","temperature","measurement"),
 "gas_line_th3_temperature": (25,"°C","temperature","measurement"), "outdoor_exchanger_thor1_temperature": (26,"°C","temperature","measurement"),
 "compressor_target_frequency": (7,"Hz","frequency","measurement"), "compressor_frequency": (8,"Hz","frequency","measurement"),
 "dhw_top_temperature": (7,"°C","temperature","measurement"), "dhw_bottom_temperature": (8,"°C","temperature","measurement"),
 "gas_temperature": (9,"°C","temperature","measurement"), "outside_exchanger_temperature": (10,"°C","temperature","measurement"), "compressor_outlet_temperature": (11,"°C","temperature","measurement"),
 **{f"{post}_energy": (12+i,"kWh","energy","total_increasing") for i,post in enumerate(("dhw","cooling","heating","total"))},
 **{f"{post}_cost": (16+i,"EUR","monetary","total") for i,post in enumerate(("dhw","cooling","heating","total"))},
}
COST_SENSORS = {"dhw_cost", "cooling_cost", "heating_cost", "total_cost"}
USER_SECONDARY = {"outside_temperature", "dhw_energy", "cooling_energy", "heating_energy", "total_energy"}
CONFIRMED_SECONDARY = {"top_version", "bottom_version", "heating_minimum", "heating_maximum",
 "cooling_minimum", "cooling_maximum", "peak_energy_tariff", "off_peak_energy_tariff",
 "air_coil_th5_temperature", "air_coil_th6_temperature", "gas_line_th3_temperature", "outdoor_exchanger_thor1_temperature"}
USER_DIAGNOSTIC_SENSORS = set()
USER_DIAGNOSTIC_TEXT = {"status", "active_page", "last_command"}
USER_DIAGNOSTIC_BINARY = {"usb_mounted", "data_available", "writes_available"}

def diagnostic_disabled(schema):
    return schema.extend({cv.Optional("disabled_by_default", default=True): cv.boolean})

def debug_button_schema(cls, **kwargs):
    return button.button_schema(cls, entity_category="diagnostic", **kwargs)

def secondary_schema(key, v):
    args = {"unit_of_measurement": v[1], "accuracy_decimals": 3 if key in ("peak_energy_tariff", "off_peak_energy_tariff") else 1 if key == "indoor_fan_speed" else 2}
    if key == "indoor_fan_speed": args["icon"] = "mdi:fan"
    if key not in USER_SECONDARY and key not in COST_SENSORS:
        args.update(entity_category="diagnostic")
    if v[2]: args["device_class"] = v[2]
    if v[3]: args["state_class"] = v[3]
    schema = sensor.sensor_schema(ObservedSensor, **args)
    return diagnostic_disabled(schema) if key in COST_SENSORS or (key not in USER_SECONDARY and key not in CONFIRMED_SECONDARY) else schema

def default_diagnostics(config):
    # Apply mode-dependent defaults before entity schemas fill in their defaults.
    # An explicit per-entity choice always takes precedence.
    if not isinstance(config, dict):
        return config
    diagnostics = config.get("diagnostics", {})
    if not isinstance(diagnostics, dict):
        return config
    developer = cv.boolean(config.get("developer_mode", False))
    enabled_in_normal = {"usb_mounted", "data_available", "active_page", "status"}
    updated = dict(diagnostics)
    for key in (*DIAGNOSTIC_SENSORS, *DIAGNOSTIC_TEXT, *DIAGNOSTIC_BINARY):
        entity = diagnostics.get(key)
        if isinstance(entity, dict) and "disabled_by_default" not in entity:
            if developer or key in (*USER_DIAGNOSTIC_SENSORS, *USER_DIAGNOSTIC_TEXT, *USER_DIAGNOSTIC_BINARY):
                updated[key] = {**entity, "disabled_by_default": not (developer or key in enabled_in_normal)}
    result = {**config, "diagnostics": updated}
    secondary = config.get("secondary", {})
    if isinstance(secondary, dict):
        result["secondary"] = {key: ({**entity, "disabled_by_default": not developer}
            if (developer or key in COST_SENSORS) and isinstance(entity, dict) and "disabled_by_default" not in entity else entity)
            for key, entity in secondary.items()}
    if developer:
        for key in ("active_temperature_setback", "valve_routing", "temperature_limits_source", *("effective_" + k for k in LIMIT_KEYS)):
            entity = config.get(key)
            if isinstance(entity, dict) and "disabled_by_default" not in entity:
                result[key] = {**entity, "disabled_by_default": False}
    return result

def default_air_confirmed(config):
    # These mappings were confirmed on AIR; honor explicit overrides.
    if isinstance(config, dict) and str(config.get("model", "AIR")).upper() == "AIR":
        secondary = config.get("secondary", {})
        if isinstance(secondary, dict):
            confirmed = ("indoor_fan_speed",)
            updated = dict(secondary)
            changed = False
            for key in confirmed:
                entity = secondary.get(key)
                if isinstance(entity, dict) and "disabled_by_default" not in entity:
                    updated[key] = {**entity, "disabled_by_default": False}
                    changed = True
            if changed:
                config = dict(config)
                config["secondary"] = updated
    return config

TONE_SCHEMA = cv.All(default_diagnostics, default_air_confirmed, cv.Schema({
    cv.GenerateID(): cv.declare_id(AldesUSB),
    cv.Optional("profile", default="TONE"): cv.one_of("TONE", upper=True),
    cv.Optional("developer_mode", default=False): cv.boolean,
    cv.Optional("allow_writes", default=False): cv.boolean,
    cv.Optional("automatic_recovery", default=True): cv.boolean,
    cv.Optional("model", default="AIR"): cv.one_of("AIR", "AQUAAIR", upper=True),
    cv.Optional("pac_identity"): cv.All(cv.string_strict, cv.Length(min=1,max=63)),
    cv.Optional("fallback_temperature_limits"): cv.Schema({
        cv.Optional("heating_min",default=16): cv.float_range(min=5,max=35),
        cv.Optional("heating_max",default=24): cv.float_range(min=5,max=35),
        cv.Optional("cooling_min",default=22): cv.float_range(min=5,max=35),
        cv.Optional("cooling_max",default=31): cv.float_range(min=5,max=35),
    }),
    cv.Optional("technical_monitoring_duration",default="10min"): cv.All(cv.positive_time_period_milliseconds,cv.Range(min=cv.TimePeriod(milliseconds=60000),max=cv.TimePeriod(milliseconds=3600000))),
    **{cv.Optional(k): button.button_schema(AcquisitionButton, entity_category="diagnostic") for k in ACQUISITION_BUTTONS},
    **{cv.Optional("effective_"+k): diagnostic_disabled(sensor.sensor_schema(ObservedSensor,unit_of_measurement="°C",device_class="temperature",accuracy_decimals=1,entity_category="diagnostic")) for k in LIMIT_KEYS},
    cv.Optional("temperature_limits_source"): diagnostic_disabled(text_sensor.text_sensor_schema(ObservedTextSensor,entity_category="diagnostic")),
    cv.Optional("secondary_polling", default={}): cv.Schema({
        cv.Optional("enabled", default=False): cv.boolean,
        cv.Optional("technical_interval", default="15min"): cv.All(cv.positive_time_period_milliseconds, cv.Range(min=cv.TimePeriod(milliseconds=300000))),
        cv.Optional("configuration_interval", default="6h"): cv.All(cv.positive_time_period_milliseconds, cv.Range(min=cv.TimePeriod(milliseconds=900000))),
        cv.Optional("allow_temporary_setpoint_return", default=False): cv.boolean,
    }),
    cv.Optional("energy_poll_interval", default="0s"): cv.positive_time_period_milliseconds,
    cv.Optional("secondary", default={}): cv.Schema({**{cv.Optional(k): secondary_schema(k, v) for k,v in SECONDARY_SENSORS.items()}, **{cv.Optional("program_"+p): text_sensor.text_sensor_schema(ObservedTextSensor, entity_category="diagnostic") for p in "abcd"}, **{cv.Optional("program_"+p+"_schedule"): text_sensor.text_sensor_schema(ObservedTextSensor) for p in "abcd"}}),
    cv.Optional("recovery_switch"): switch.switch_schema(RecoverySwitch, entity_category="diagnostic"),
    cv.Optional("raw_logging", default=False): cv.boolean,
    cv.Optional("last_message", default={"name": "Last message"}): text_sensor.text_sensor_schema(entity_category="diagnostic"),
    cv.Optional("zones", default=[]): cv.ensure_list(ZONE_SCHEMA),
    cv.Optional("air_mode"): select.select_schema(ModeSelect),
    cv.Optional("ecs_mode"): select.select_schema(ModeSelect),
    cv.Optional("ecs_level"): sensor.sensor_schema(ObservedSensor, unit_of_measurement="%", accuracy_decimals=0),
    cv.Optional("active_temperature_setback"): diagnostic_disabled(sensor.sensor_schema(ObservedSensor, unit_of_measurement="°C", device_class="temperature", state_class="measurement", accuracy_decimals=1, entity_category="diagnostic")),
    cv.Optional("valve_routing"): diagnostic_disabled(text_sensor.text_sensor_schema(ObservedTextSensor, entity_category="diagnostic")),
    cv.Optional("time_id"): cv.use_id(time.RealTimeClock),
    cv.Optional("pac_clock"): text_sensor.text_sensor_schema(ObservedTextSensor, device_class="timestamp", entity_category="diagnostic"),
    cv.Optional("vacation_departure"): text_sensor.text_sensor_schema(ObservedTextSensor, device_class="timestamp"),
    cv.Optional("vacation_return"): text_sensor.text_sensor_schema(ObservedTextSensor, device_class="timestamp"),
    **{cv.Optional(f"ack_{p:02x}"): debug_button_schema(AckButton, icon="mdi:flask") for p in range(0x20, 0x29)},
    cv.Optional("experimental_k1_plus"): debug_button_schema(DebugK1Button, icon="mdi:flask"),
    cv.Optional("experimental_k1_minus"): debug_button_schema(DebugK1Button, icon="mdi:flask"),
    cv.Optional("pong_13"): debug_button_schema(PongButton, icon="mdi:flask"),
    cv.Optional("clear_vacation"): button.button_schema(VacationClearButton),
    cv.Optional("reconnect_usb", default={"name": "Debug reconnect USB"}): debug_button_schema(
        ReconnectUSBButton, icon="mdi:usb"),
    cv.Optional("reset_usb", default={"name": "Debug reset USB stack"}): debug_button_schema(
        ResetUSBButton, icon="mdi:usb"),
    cv.Optional("diagnostics", default={}): cv.Schema({
        **{cv.Optional(k): (diagnostic_disabled(sensor.sensor_schema(entity_category="diagnostic", **v)) if k in USER_DIAGNOSTIC_SENSORS else sensor.sensor_schema(entity_category="diagnostic", **v)) for k,v in DIAGNOSTIC_SENSORS.items()},
        **{cv.Optional(k): diagnostic_disabled(text_sensor.text_sensor_schema(entity_category="diagnostic")) for k in DIAGNOSTIC_TEXT},
        **{cv.Optional(k): (diagnostic_disabled(binary_sensor.binary_sensor_schema(entity_category="diagnostic")) if k in USER_DIAGNOSTIC_BINARY else binary_sensor.binary_sensor_schema(entity_category="diagnostic")) for k in DIAGNOSTIC_BINARY},
    }),
}).extend(cv.COMPONENT_SCHEMA), cv.only_on_esp32, cv.only_with_framework("esp-idf"),
    esp32.only_on_variant(supported=[esp32.VARIANT_ESP32S3]), validate_zones)


DISCOVERY_SENSORS = ("rx_packets", "usb_errors", "queue_overflows", "trace_drops", "bus_resets",
                     "device_descriptors", "configuration_descriptors", "string_descriptors",
                     "get_line_coding", "set_line_coding", "set_control_line_state", "send_break")
DISCOVERY_SCHEMA = cv.All(cv.Schema({
    cv.GenerateID(): cv.declare_id(DiscoveryUSB),
    cv.Required("profile"): cv.one_of("DISCOVERY", upper=True),
    cv.Optional("capture_status"): text_sensor.text_sensor_schema(entity_category="diagnostic"),
    cv.Optional("usb_mounted"): binary_sensor.binary_sensor_schema(entity_category="diagnostic"),
    **{cv.Optional(k): sensor.sensor_schema(accuracy_decimals=0, entity_category="diagnostic")
       for k in DISCOVERY_SENSORS},
}).extend(cv.COMPONENT_SCHEMA), cv.only_on_esp32, cv.only_with_framework("esp-idf"),
    esp32.only_on_variant(supported=[esp32.VARIANT_ESP32S3]))

def CONFIG_SCHEMA(config):
    profile = cv.one_of("TONE", "DISCOVERY", upper=True)(config.get("profile", "TONE"))
    config = dict(config, profile=profile)
    return (DISCOVERY_SCHEMA if profile == "DISCOVERY" else TONE_SCHEMA)(config)

async def discovery_to_code(config):
    cg.add_define("USE_ALDES_USB_DISCOVERY")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    for index, key in enumerate(DISCOVERY_SENSORS):
        if key in config:
            cg.add(var.set_counter(index, await sensor.new_sensor(config[key])))
    if "capture_status" in config:
        cg.add(var.set_status(await text_sensor.new_text_sensor(config["capture_status"])))
    if "usb_mounted" in config:
        cg.add(var.set_mounted(await binary_sensor.new_binary_sensor(config["usb_mounted"])))
    configure_usb_stack()

def final_validate(config):
    logger = fv.full_config.get().get("logger", {})
    if logger.get("hardware_uart") in ("USB_CDC", "USB_SERIAL_JTAG"):
        raise cv.Invalid("aldes_usb owns the native USB PHY: use logger.hardware_uart: UART0 (baud_rate: 0 for network-only logs)")
    if config["profile"] == "DISCOVERY":
        verbose = {"DEBUG", "VERBOSE", "VERY_VERBOSE"}
        if logger.get("level", "DEBUG") not in verbose or logger.get("initial_level", logger.get("level", "DEBUG")) not in verbose:
            raise cv.Invalid("Discovery requires DEBUG or more verbose logging")
        if logger.get("logs", {}).get("aldes_usb", "DEBUG") not in verbose:
            raise cv.Invalid("Discovery requires DEBUG aldes_usb logs")
    for pin in (19, 20):
        if pins.PIN_SCHEMA_REGISTRY.get_count("esp32", "esp32", pin):
            raise cv.Invalid(f"GPIO{pin} is reserved for aldes_usb native USB D-/D+")

FINAL_VALIDATE_SCHEMA = final_validate

async def to_code(config):
    if config["profile"] == "DISCOVERY":
        await discovery_to_code(config)
        return
    cg.add_define("USE_ALDES_USB_APPLICATION_TX")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    for key in ("developer_mode", "allow_writes", "automatic_recovery", "raw_logging"):
        cg.add(getattr(var, "set_" + key)(config[key]))
    if config["developer_mode"] and "recovery_switch" in config:
        ent = await switch.new_switch(config["recovery_switch"])
        cg.add(ent.set_parent(var))
        cg.add(var.set_recovery_switch(ent))
    cg.add(var.set_last_message(await text_sensor.new_text_sensor(config["last_message"])))
    for z in config["zones"]:
        i = z["zone"] - 1
        cg.add(var.enable_zone(i))
        if "climate" in z:
            ent = await climate.new_climate(z["climate"])
            cg.add(ent.set_parent(var, i))
            cg.add(var.set_zone_climate(i, ent))
        if "temperature" in z:
            ent = await sensor.new_sensor(z["temperature"])
            cg.add(var.set_zone_report_temperature(i, ent))
        if "temperature_sensor" in z:
            ent = await cg.get_variable(z["temperature_sensor"])
            cg.add(var.set_zone_temperature_sensor(i, ent))
    for key, options, ecs in (("air_mode", AIR_MODES, False), ("ecs_mode", ECS_MODES, True)):
        if key in config:
            ent = await select.new_select(config[key], options=options)
            cg.add(ent.set_parent(var, ecs))
            cg.add(getattr(var, "set_" + key)(ent))
    if "ecs_level" in config:
        cg.add(var.set_ecs_level(await sensor.new_sensor(config["ecs_level"])))
    if "active_temperature_setback" in config:
        cg.add(var.set_active_temperature_setback(await sensor.new_sensor(config["active_temperature_setback"])))
    if "valve_routing" in config:
        cg.add(var.set_valve_routing(await text_sensor.new_text_sensor(config["valve_routing"])))
    if "time_id" in config:
        cg.add(var.set_time_source(await cg.get_variable(config["time_id"])))
    for key in ("pac_clock", "vacation_departure", "vacation_return"):
        if key in config:
            cg.add(getattr(var, "set_" + key)(await text_sensor.new_text_sensor(config[key])))
    if "clear_vacation" in config:
        ent = await button.new_button(config["clear_vacation"])
        cg.add(ent.set_parent(var))
    for key in ("reconnect_usb", "reset_usb", "pong_13"):
        if not config["developer_mode"] or key not in config:
            continue
        ent = await button.new_button(config[key])
        cg.add(ent.set_parent(var))
    for page in range(0x20, 0x29):
        key = f"ack_{page:02x}"
        if config["developer_mode"] and key in config:
            ent = await button.new_button(config[key])
            cg.add(ent.set_parent(var))
            cg.add(ent.set_page(page))
    for key in ("experimental_k1_plus", "experimental_k1_minus"):
        if config["developer_mode"] and key in config:
            ent = await button.new_button(config[key])
            cg.add(ent.set_parent(var))
            cg.add(ent.set_increase(key == "experimental_k1_plus"))
    for key,action in ACQUISITION_BUTTONS.items():
        if key in config:
            ent=await button.new_button(config[key]); cg.add(ent.set_parent(var)); cg.add(ent.set_action(action))
    cg.add(var.set_monitoring_duration(config["technical_monitoring_duration"].total_milliseconds))
    if "pac_identity" in config: cg.add(var.set_pac_identity(config["pac_identity"]))
    if "fallback_temperature_limits" in config:
        cg.add(var.set_fallback_limits(*[config["fallback_temperature_limits"][k] for k in LIMIT_KEYS]))
    for i,k in enumerate(LIMIT_KEYS):
        if "effective_"+k in config: cg.add(var.set_effective_limit(i,await sensor.new_sensor(config["effective_"+k])))
    if "temperature_limits_source" in config: cg.add(var.set_limits_source(await text_sensor.new_text_sensor(config["temperature_limits_source"])))
    cg.add(var.set_model_aqua(config["model"] == "AQUAAIR"))
    polling = config["secondary_polling"]
    cg.add(var.set_secondary_polling(polling["enabled"], polling["technical_interval"].total_milliseconds,
                                    polling["configuration_interval"].total_milliseconds, polling["allow_temporary_setpoint_return"]))
    cg.add(var.set_energy_poll_interval(config["energy_poll_interval"].total_milliseconds))
    for key, spec in SECONDARY_SENSORS.items():
        if key in config["secondary"]:
            cg.add(var.set_secondary_sensor(spec[0], await sensor.new_sensor(config["secondary"][key])))
    for i, p in enumerate("abcd"):
        key = "program_" + p + "_schedule"
        if key in config["secondary"]:
            cg.add(var.set_program_schedule(i, await text_sensor.new_text_sensor(config["secondary"][key])))
        if config["developer_mode"] and "program_"+p in config["secondary"]:
            cg.add(var.set_secondary_text(i, await text_sensor.new_text_sensor(config["secondary"]["program_"+p])))
    d = config["diagnostics"]
    for index, key in enumerate(DIAGNOSTIC_SENSORS):
        if key in d and (config["developer_mode"] or key in USER_DIAGNOSTIC_SENSORS):
            cg.add(var.set_diagnostic_sensor(index, await sensor.new_sensor(d[key])))
    for index, key in enumerate(DIAGNOSTIC_TEXT):
        if key in d and (config["developer_mode"] or key in USER_DIAGNOSTIC_TEXT):
            cg.add(var.set_diagnostic_text(index, await text_sensor.new_text_sensor(d[key])))
    for index, key in enumerate(DIAGNOSTIC_BINARY):
        if key in d and (config["developer_mode"] or key in USER_DIAGNOSTIC_BINARY):
            cg.add(var.set_diagnostic_binary(index, await binary_sensor.new_binary_sensor(d[key])))
    configure_usb_stack()

def configure_usb_stack():
    esp32.add_idf_component(name="espressif/esp_tinyusb", ref="2.2.1")
    esp32.add_idf_component(name="espressif/tinyusb", ref="0.21.0~6")
    for option in ("CDC", "MSC", "HID", "MIDI", "VENDOR", "DFU", "NCM"):
        esp32.add_idf_sdkconfig_option(f"CONFIG_TINYUSB_{option}_ENABLED", False)
    esp32.add_idf_sdkconfig_option("CONFIG_ESP_CONSOLE_USB_CDC", False)
    esp32.add_idf_sdkconfig_option("CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG", False)
    esp32.add_idf_sdkconfig_option("CONFIG_TINYUSB_MODE_DMA", False)
    esp32.add_idf_sdkconfig_option("CONFIG_TINYUSB_MODE_SLAVE", True)
    esp32.add_idf_sdkconfig_option("CONFIG_TINYUSB_SUSPEND_CALLBACK", True)
    esp32.add_idf_sdkconfig_option("CONFIG_TINYUSB_RESUME_CALLBACK", True)
    # Espressif owns the descriptor callbacks. Trace actual DCD SETUP events,
    # then forward them unchanged, rather than overriding those strong symbols.
    cg.add_build_flag("-Wl,--wrap=dcd_event_handler")
    cg.add_build_flag("-Wl,--wrap=esp_intr_alloc")
