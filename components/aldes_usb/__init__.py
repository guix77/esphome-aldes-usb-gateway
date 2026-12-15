"""Aldes USB gateway with ESPHome USB identity for ESP32-S3 (ESP-IDF only)."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import final_validate as fv, pins
from esphome.components import esp32, uart, tinyusb, climate, select, number, sensor, binary_sensor, text_sensor, button, switch, time, datetime
from esphome.const import CONF_ID
from esphome.core import CORE, CoroPriority, Lambda, coroutine_with_priority

DEPENDENCIES = ["esp32"]
def AUTO_LOAD(config):
    components = ["uart", "climate", "select", "sensor", "binary_sensor", "text_sensor", "button", "switch", "time"]
    if config["profile"] == "TONE":
        components.append("datetime")
    if config["profile"] == "TFLOW":
        components.append("number")
    return components

MULTI_CONF = False
ns = cg.esphome_ns.namespace("aldes_usb")
AldesUSB = ns.class_("AldesUSB", cg.Component, uart.UARTDevice)
DiscoveryUSB = ns.class_("DiscoveryUSB", cg.Component, uart.UARTDevice)
InspirAIRUSB = ns.class_("InspirAIRUSB", cg.Component, uart.UARTDevice)
TFlowUSB = ns.class_("TFlowUSB", cg.Component, uart.UARTDevice)
NativeUSBLink = cg.global_ns.namespace("aldes_usb_config").class_("LinkMonitor", cg.Component)
TRANSPORT_SCHEMA = uart.UART_DEVICE_SCHEMA.extend({
    cv.Optional("tinyusb_id"): cv.use_id(tinyusb.TinyUSB),
    cv.Optional("usb_link_id"): cv.declare_id(NativeUSBLink),
})
TFlowNumber = ns.class_("TFlowNumber", number.Number)
TFlowModeSelect = ns.class_("TFlowModeSelect", select.Select)
TFLOW_MODELS = ns.namespace("tflow").enum("Model", is_class=True)
ZoneClimate = ns.class_("ZoneClimate", climate.Climate)
ModeSelect = ns.class_("ModeSelect", select.Select)
VacationClearButton = ns.class_("VacationClearButton", button.Button)
VacationProgramButton = ns.class_("VacationProgramButton", button.Button)
PongButton = ns.class_("PongButton", button.Button)
AckButton = ns.class_("AckButton", button.Button)
RecoverySwitch = ns.class_("RecoverySwitch", switch.Switch)
ContinuousMonitoringSwitch = ns.class_("ContinuousMonitoringSwitch", switch.Switch)
AcquisitionButton = ns.class_("AcquisitionButton", button.Button)
VacationDateTime = ns.class_("VacationDateTime", datetime.DateTimeEntity)
ObservedTextSensor = ns.class_("ObservedTextSensor", text_sensor.TextSensor)

AIR_MODES = ["Off", "Heating comfort", "Heating eco", "Heating program A", "Heating program B",
             "Cooling comfort", "Cooling boost", "Cooling program C", "Cooling program D"]
ECS_MODES = ["Off", "On", "Boost"]

ZONE_SCHEMA = cv.Schema({
    cv.Required("zone"): cv.int_range(min=1, max=6),
    cv.Optional("climate"): climate.climate_schema(ZoneClimate),
    cv.Optional("temperature"): sensor.sensor_schema(sensor.Sensor, unit_of_measurement="°C", accuracy_decimals=2,
                                                              device_class="temperature", state_class="measurement"),
    cv.Optional("temperature_sensor"): cv.use_id(sensor.Sensor),
})

DIAGNOSTIC_SENSORS = {
    "valid_frames": dict(accuracy_decimals=0),
    "last_report_age": dict(unit_of_measurement="s", accuracy_decimals=1),
    "recognized_interruptions": dict(accuracy_decimals=0),
    "frame_errors": dict(accuracy_decimals=0),
}
DIAGNOSTIC_TEXT = ("status", "active_page", "last_command", "recovery")
DIAGNOSTIC_BINARY = ("usb_mounted", "data_available", "writes_available")

def validate_zones(config):
    zones = [z["zone"] for z in config.get("zones", [])]
    if len(zones) != len(set(zones)):
        raise cv.Invalid("Each zone K1-K6 may be configured only once")
    if any(key in config for key in ("pac_clock", "vacation_departure", "vacation_return", "vacation_departure_draft", "vacation_return_draft")) and "time_id" not in config:
        raise cv.Invalid("Timestamp entities require time_id referencing a standard ESPHome time component with the PAC timezone")
    interval = config.get("energy_poll_interval")
    if interval is not None and 0 < interval.total_milliseconds < 900000:
        raise cv.Invalid("energy_poll_interval must be disabled (0s) or at least 15min")
    for key, _, _, _, model in RAW_FIELDS:
        if key in config and model != "both" and config.get("model", "TONE_AIR") != model:
            raise cv.Invalid(f"{key} is only available on {model}")
    if any(k in config for k in ("household_composition", "dhw_heating")) and config.get("model", "TONE_AIR") != "TONE_AQUAAIR":
        raise cv.Invalid("household_composition and dhw_heating are only available on TONE_AQUAAIR")
    secondary = config.get("secondary", {})
    aqua_only = ("dhw_top_temperature", "dhw_bottom_temperature", "dhw_liquid_line_th4_temperature", "hp_temperature", "dhw_exchanger_pressure",
                 "valve_12_target_angle", "valve_14_target_angle", "valve_12_actual_angle", "valve_14_actual_angle")
    if config.get("model", "TONE_AIR") == "TONE_AIR" and any(k in secondary for k in aqua_only):
        raise cv.Invalid("secondary fields must match the selected model")
    limits=config.get("fallback_temperature_limits")
    if limits:
        if limits["heating_min"] >= limits["heating_max"] or limits["cooling_min"] >= limits["cooling_max"]:
            raise cv.Invalid("Temperature limit minimum must be below maximum")
        if any(abs(v*2-round(v*2)) > 0.001 for v in limits.values()):
            raise cv.Invalid("Temperature limits must use 0.5 degree steps")
    return config

ACQUISITION_BUTTONS = {"report_system_information":0x20,"report_tariffs_and_limits":0x22,
 "report_weekly_schedules":0x23,"report_switch_to_technical_monitoring":0x24,"report_switch_to_normal_monitoring":0x21}
LIMIT_KEYS=("heating_min","heating_max","cooling_min","cooling_max")
P22_FIELDS = (
    ('nominal_outlet_air_speed', 'm/s', None),
    ('high_outlet_air_speed', 'm/s', None),
    ('defrost_airflow', 'm³/h', None),
    ('k_off_airflow', 'm³/h', None),
    ('k_off_static_pressure', 'Pa', 'pressure'),
    ('plenum_leakage_airflow', 'm³/h', None),
    ('minimum_compressor_on_airflow', 'm³/h', None),
    ('low_noise_airflow', 'm³/h', None),
    ('maximum_airflow', 'm³/h', None),
    ('nominal_airflow', 'm³/h', None),
    ('nominal_static_pressure', 'Pa', 'pressure'),
    ('intermediate_airflow', 'm³/h', None),
    ('intermediate_static_pressure', 'Pa', 'pressure'),
    ('outlet_opening_time', '', None),
    ('outlet_closing_time', '', None),
    ('outlet_open_area_1', '', None),
    ('outlet_open_area_2', '', None),
    ('outlet_open_area_3', '', None),
    ('outlet_open_area_4', '', None),
    ('outlet_open_area_5', '', None),
    ('outlet_open_area_6', '', None),
    ('outlet_open_area_7', '', None),
    ('outlet_open_area_8', '', None),
    ('outlet_open_area_9', '', None),
    ('outlet_open_area_10', '', None),
    ('outlet_closed_area_1', '', None),
    ('outlet_closed_area_2', '', None),
    ('outlet_closed_area_3', '', None),
    ('outlet_closed_area_4', '', None),
    ('outlet_closed_area_5', '', None),
    ('outlet_closed_area_6', '', None),
    ('outlet_closed_area_7', '', None),
    ('outlet_closed_area_8', '', None),
    ('outlet_closed_area_9', '', None),
    ('outlet_closed_area_10', '', None),
    ('outlet_size_1', '', None),
    ('outlet_size_2', '', None),
    ('outlet_size_3', '', None),
    ('outlet_size_4', '', None),
    ('outlet_size_5', '', None),
    ('outlet_size_6', '', None),
    ('outlet_size_7', '', None),
    ('outlet_size_8', '', None),
    ('outlet_size_9', '', None),
    ('outlet_size_10', '', None),
    ('diff_high', '', None),
    ('diff_low', '', None),
    ('installation_type', '', None),
    ('machine_type', '', None),
    ('configured_outlet_count', '', None),
)
P22_KEYS = {key for key, _, _ in P22_FIELDS}
SECONDARY_SENSORS = {
 **{key: (31+i, unit, device_class, None) for i, (key, unit, device_class) in enumerate(P22_FIELDS)},
 "top_version": (0, "", None, None), "bottom_version": (1, "", None, None),
 "heating_minimum": (2,"°C","temperature","measurement"), "heating_maximum": (3,"°C","temperature","measurement"),
 "cooling_minimum": (4,"°C","temperature","measurement"), "cooling_maximum": (5,"°C","temperature","measurement"),
 "peak_energy_tariff": (20,"€/kWh",None,None), "off_peak_energy_tariff": (21,"€/kWh",None,None),
 "outside_temperature": (6,"°C","temperature","measurement"),
 "indoor_fan_speed": (22,"rpm",None,"measurement"),
 "air_coil_th5_temperature": (23,"°C","temperature","measurement"), "air_coil_th6_temperature": (24,"°C","temperature","measurement"),
 "gas_line_th3_temperature": (25,"°C","temperature","measurement"), "outdoor_exchanger_thor1_temperature": (26,"°C","temperature","measurement"),
 "compressor_target_frequency": (27,"Hz","frequency","measurement"), "compressor_frequency": (28,"Hz","frequency","measurement"),
 "dhw_top_temperature": (7,"°C","temperature","measurement"), "dhw_bottom_temperature": (8,"°C","temperature","measurement"),
 "dhw_liquid_line_th4_temperature": (29,"°C","temperature","measurement"),
 "hp_temperature": (11,"°C","temperature","measurement"), "dhw_exchanger_pressure": (30,"bar","pressure","measurement"),
 "valve_12_target_angle": (81,"°",None,"measurement"),
 "valve_14_target_angle": (82,"°",None,"measurement"),
 "valve_12_actual_angle": (83,"°",None,"measurement"),
 "valve_14_actual_angle": (84,"°",None,"measurement"),
 **{f"{post}_energy": (12+i,"kWh","energy","total_increasing") for i,post in enumerate(("dhw","cooling","heating","total"))},
 **{f"{post}_cost": (16+i,"EUR","monetary","total") for i,post in enumerate(("dhw","cooling","heating","total"))},
}
ENERGY_SENSORS = {f"{post}_{kind}" for post in ("dhw", "cooling", "heating", "total") for kind in ("energy", "cost")}
USER_DIAGNOSTIC_SENSORS = set()
USER_DIAGNOSTIC_TEXT = {"status", "active_page", "last_command", "recovery"}
USER_DIAGNOSTIC_BINARY = {"usb_mounted", "data_available", "writes_available"}
UNKNOWN_WORDS = ['unknown_21_25_26', 'unknown_21_27_28', 'unknown_21_29_30', 'unknown_21_31_32', 'unknown_21_65_66', 'unknown_21_67_68', 'unknown_21_69_70', 'unknown_21_71_72']
# Neutral views of selected report bytes, not physical field declarations.
RAW_FIELDS = [
    ('unknown_20_7_8', 0x20, 7, 2, 'both'),
    ('unknown_20_11_12', 0x20, 11, 2, 'both'),
    ('unknown_20_21', 0x20, 21, 1, 'both'),
    ('unknown_20_25', 0x20, 25, 1, 'both'),
    ('unknown_20_26_27', 0x20, 26, 2, 'both'),
    ('unknown_20_28_29', 0x20, 28, 2, 'both'),
    ('unknown_20_30', 0x20, 30, 1, 'both'),
    ('unknown_20_31', 0x20, 31, 1, 'both'),
    ('unknown_21_74', 0x21, 74, 1, 'both'),
    ('unknown_21_84_85', 0x21, 84, 2, 'both'),
    ('unknown_21_87', 0x21, 87, 1, 'both'),
    ('unknown_24_25_26', 0x24, 25, 2, 'both'),
    ('unknown_24_27_28', 0x24, 27, 2, 'both'),
    ('unknown_24_29_30', 0x24, 29, 2, 'TONE_AIR'),
    ('unknown_24_31_32', 0x24, 31, 2, 'TONE_AIR'),
    ('unknown_24_33_34', 0x24, 33, 2, 'TONE_AIR'),
    ('unknown_24_35_36', 0x24, 35, 2, 'TONE_AIR'),
    ('unknown_24_37_38', 0x24, 37, 2, 'both'),
    ('unknown_24_55_56', 0x24, 55, 2, 'both'),
    ('unknown_24_63_64', 0x24, 63, 2, 'TONE_AIR'),
    ('unknown_24_65_66', 0x24, 65, 2, 'both'),
    ('unknown_24_69_70', 0x24, 69, 2, 'both'),
    ('unknown_24_71_72', 0x24, 71, 2, 'both'),
    ('unknown_24_73_74', 0x24, 73, 2, 'both'),
    ('unknown_24_77_78', 0x24, 77, 2, 'both'),
    ('unknown_24_61_62', 0x24, 61, 2, 'TONE_AIR'),
    ('unknown_24_75_76', 0x24, 75, 2, 'both'),
]
RAW_KEYS = {field[0] for field in RAW_FIELDS}
DEVELOPER_ROOT = {*RAW_KEYS, *UNKNOWN_WORDS, *ACQUISITION_BUTTONS, "unknown_21_86",
    "temperature_limits_source", *("effective_" + k for k in LIMIT_KEYS),
    "recovery_switch", "continuous_technical_monitoring", "dhw_heating", "pong_13",
    *(f"ack_{p:02x}" for p in range(0x20, 0x29))}

def validate_continuous_monitoring(config):
    if config["restore_mode"] != "ALWAYS_OFF":
        raise cv.Invalid("Continuous technical monitoring must use restore_mode: ALWAYS_OFF")
    return config

def diagnostic_disabled(schema):
    return schema.extend({cv.Optional("disabled_by_default", default=True): cv.boolean})

def debug_button_schema(cls, **kwargs):
    return button.button_schema(cls, entity_category="diagnostic", **kwargs)

def secondary_schema(key, v):
    args = {"unit_of_measurement": v[1], "accuracy_decimals": 3 if key in ("peak_energy_tariff", "off_peak_energy_tariff") else 1 if key == "indoor_fan_speed" else 2}
    if key in P22_KEYS:
        args["accuracy_decimals"] = 1 if key in ("nominal_outlet_air_speed", "high_outlet_air_speed") else 0
    if key.startswith("valve_"): args["accuracy_decimals"] = 0
    if key == "indoor_fan_speed": args["icon"] = "mdi:fan"
    if key not in ENERGY_SENSORS: args["entity_category"] = "diagnostic"
    if v[2]: args["device_class"] = v[2]
    if v[3]: args["state_class"] = v[3]
    return sensor.sensor_schema(sensor.Sensor, **args)

def default_diagnostics(config):
    if not isinstance(config, dict): return config
    developer = cv.boolean(config.get("developer_mode", False))
    if not developer:
        forbidden = set(config) & DEVELOPER_ROOT
        forbidden.update("secondary." + key for key in config.get("secondary", {}) if key not in ENERGY_SENSORS)
        forbidden.update("diagnostics." + key for key in config.get("diagnostics", {})
                         if key not in USER_DIAGNOSTIC_TEXT | USER_DIAGNOSTIC_BINARY)
        if config.get("raw_logging"):
            forbidden.add("raw_logging")
        if forbidden:
            raise cv.Invalid("Requires developer_mode: true (add packages/tone-developer.yaml): " + ", ".join(sorted(forbidden)))
    config = dict(config)
    config["diagnostics"] = {key: {"disabled_by_default": not developer and key in ("writes_available", "last_command"), **entity}
        for key, entity in config.get("diagnostics", {}).items()}
    if developer:
        for key in ("installation_id", "heating_setback", "household_composition", "temperature_limits_source", *("effective_" + k for k in LIMIT_KEYS)):
            if key in config: config[key] = {"disabled_by_default": False, **config[key]}
    return config

TONE_SCHEMA = cv.All(default_diagnostics, cv.Schema({
    cv.GenerateID(): cv.declare_id(AldesUSB),
    cv.Optional("profile", default="TONE"): cv.one_of("TONE", upper=True),
    cv.Optional("developer_mode", default=False): cv.boolean,
    cv.Optional("automatic_recovery", default=True): cv.boolean,
    cv.Optional("model", default="TONE_AIR"): cv.one_of("TONE_AIR", "TONE_AQUAAIR", upper=True),
    cv.Optional("fallback_temperature_limits"): cv.Schema({
        cv.Optional("heating_min",default=16): cv.float_range(min=5,max=35),
        cv.Optional("heating_max",default=24): cv.float_range(min=5,max=35),
        cv.Optional("cooling_min",default=22): cv.float_range(min=5,max=35),
        cv.Optional("cooling_max",default=31): cv.float_range(min=5,max=35),
    }),
    **{cv.Optional(k): button.button_schema(AcquisitionButton, entity_category="diagnostic") for k in ACQUISITION_BUTTONS},
    **{cv.Optional("effective_"+k): diagnostic_disabled(sensor.sensor_schema(sensor.Sensor,unit_of_measurement="°C",device_class="temperature",accuracy_decimals=1,entity_category="diagnostic")) for k in LIMIT_KEYS},
    cv.Optional("temperature_limits_source"): diagnostic_disabled(text_sensor.text_sensor_schema(ObservedTextSensor,entity_category="diagnostic")),
    cv.Optional("energy_poll_interval", default="0s"): cv.positive_time_period_milliseconds,
    cv.Optional("secondary", default={}): cv.Schema({**{cv.Optional(k): secondary_schema(k, v) for k,v in SECONDARY_SENSORS.items()}, **{cv.Optional("program_"+p+"_schedule"): text_sensor.text_sensor_schema(ObservedTextSensor, entity_category="diagnostic") for p in "abcd"}}),
    cv.Optional("recovery_switch"): switch.switch_schema(RecoverySwitch, entity_category="diagnostic"),
    cv.Optional("continuous_technical_monitoring"): cv.All(
        switch.switch_schema(ContinuousMonitoringSwitch, block_inverted=True,
                            default_restore_mode="ALWAYS_OFF", entity_category="diagnostic"),
        validate_continuous_monitoring),
    cv.Optional("raw_logging", default=False): cv.boolean,
    cv.Optional("last_message", default={"name": "Last message"}): text_sensor.text_sensor_schema(entity_category="diagnostic"),
    cv.Optional("zones", default=[]): cv.ensure_list(ZONE_SCHEMA),
    cv.Optional("air_mode"): select.select_schema(ModeSelect),
    cv.Optional("ecs_mode"): select.select_schema(ModeSelect),
    cv.Optional("dhw_heating"): binary_sensor.binary_sensor_schema(entity_category="diagnostic"),
    cv.Optional("ecs_level"): sensor.sensor_schema(sensor.Sensor, unit_of_measurement="/5", accuracy_decimals=0),
    cv.Optional("installation_id"): diagnostic_disabled(text_sensor.text_sensor_schema(text_sensor.TextSensor, entity_category="diagnostic")),
    **{cv.Optional(key): sensor.sensor_schema(sensor.Sensor, accuracy_decimals=0, entity_category="diagnostic") for key in RAW_KEYS},
    cv.Optional("unknown_21_25_26"): sensor.sensor_schema(sensor.Sensor, accuracy_decimals=0, entity_category="diagnostic"),
    cv.Optional("unknown_21_27_28"): sensor.sensor_schema(sensor.Sensor, accuracy_decimals=0, entity_category="diagnostic"),
    cv.Optional("unknown_21_29_30"): sensor.sensor_schema(sensor.Sensor, accuracy_decimals=0, entity_category="diagnostic"),
    cv.Optional("unknown_21_31_32"): sensor.sensor_schema(sensor.Sensor, accuracy_decimals=0, entity_category="diagnostic"),
    cv.Optional("unknown_21_65_66"): sensor.sensor_schema(sensor.Sensor, accuracy_decimals=0, entity_category="diagnostic"),
    cv.Optional("unknown_21_67_68"): sensor.sensor_schema(sensor.Sensor, accuracy_decimals=0, entity_category="diagnostic"),
    cv.Optional("unknown_21_69_70"): sensor.sensor_schema(sensor.Sensor, accuracy_decimals=0, entity_category="diagnostic"),
    cv.Optional("unknown_21_71_72"): sensor.sensor_schema(sensor.Sensor, accuracy_decimals=0, entity_category="diagnostic"),
    cv.Optional("heating_setback"): diagnostic_disabled(sensor.sensor_schema(sensor.Sensor, unit_of_measurement="°C", icon="mdi:thermometer", accuracy_decimals=1, state_class="measurement", entity_category="diagnostic")),
    cv.Optional("household_composition"): diagnostic_disabled(text_sensor.text_sensor_schema(text_sensor.TextSensor, entity_category="diagnostic")),
    cv.Optional("unknown_21_86"): sensor.sensor_schema(sensor.Sensor, accuracy_decimals=0, entity_category="diagnostic"),
    cv.Optional("time_id"): cv.use_id(time.RealTimeClock),
    cv.Optional("pac_clock"): text_sensor.text_sensor_schema(ObservedTextSensor, device_class="timestamp", entity_category="diagnostic"),
    cv.Optional("vacation_departure"): text_sensor.text_sensor_schema(ObservedTextSensor, device_class="timestamp"),
    cv.Optional("vacation_departure_draft"): datetime.datetime_schema(VacationDateTime).extend({cv.Optional("entity_category", default="config"): cv.entity_category}),
    cv.Optional("vacation_return"): text_sensor.text_sensor_schema(ObservedTextSensor, device_class="timestamp"),
    cv.Optional("vacation_return_draft"): datetime.datetime_schema(VacationDateTime).extend({cv.Optional("entity_category", default="config"): cv.entity_category}),
    **{cv.Optional(f"ack_{p:02x}"): debug_button_schema(AckButton, icon="mdi:flask") for p in range(0x20, 0x29)},
    cv.Optional("program_vacation"): button.button_schema(VacationProgramButton, entity_category="config"),
    cv.Optional("pong_13"): debug_button_schema(PongButton, icon="mdi:flask"),
    cv.Optional("clear_vacation"): button.button_schema(VacationClearButton, entity_category="config"),
    cv.Optional("diagnostics", default={}): cv.Schema({
        **{cv.Optional(k): (diagnostic_disabled(sensor.sensor_schema(entity_category="diagnostic", **v)) if k in USER_DIAGNOSTIC_SENSORS else sensor.sensor_schema(entity_category="diagnostic", **v)) for k,v in DIAGNOSTIC_SENSORS.items()},
        **{cv.Optional(k): diagnostic_disabled(text_sensor.text_sensor_schema(entity_category="diagnostic")) for k in DIAGNOSTIC_TEXT},
        **{cv.Optional(k): (diagnostic_disabled(binary_sensor.binary_sensor_schema(entity_category="diagnostic")) if k in USER_DIAGNOSTIC_BINARY else binary_sensor.binary_sensor_schema(entity_category="diagnostic")) for k in DIAGNOSTIC_BINARY},
    }),
}).extend(cv.COMPONENT_SCHEMA).extend(TRANSPORT_SCHEMA), cv.only_on_esp32, cv.only_with_framework("esp-idf"),
    validate_zones)


DISCOVERY_SENSORS = ("rx_bytes",)
DISCOVERY_SCHEMA = cv.All(cv.Schema({
    cv.GenerateID(): cv.declare_id(DiscoveryUSB),
    cv.Required("profile"): cv.one_of("DISCOVERY", upper=True),
    cv.Optional("capture_status"): text_sensor.text_sensor_schema(entity_category="diagnostic"),
    cv.Optional("usb_mounted"): binary_sensor.binary_sensor_schema(entity_category="diagnostic"),
    **{cv.Optional(k): sensor.sensor_schema(accuracy_decimals=0, entity_category="diagnostic")
       for k in DISCOVERY_SENSORS},
}).extend(cv.COMPONENT_SCHEMA).extend(TRANSPORT_SCHEMA), cv.only_on_esp32, cv.only_with_framework("esp-idf"))

# Order matches tflow::Field; units and classifications only where supported.
TFLOW_SENSORS = {
    "dhw_setpoint": ("°C", 1, "temperature", "measurement", False),
    "hp_temperature": ("°C", 1, "temperature", "measurement", False),
    "vmc_temperature": ("°C", 1, "temperature", "measurement", True),
    "evaporator_temperature": ("°C", 1, "temperature", "measurement", False),
    "dhw_top_temperature": ("°C", 1, "temperature", "measurement", False),
    "dhw_bottom_temperature": ("°C", 1, "temperature", "measurement", False),
    "hp_power": ("W", 0, "power", "measurement", False),
    "state_raw": (None, 0, None, None, True),
    "heating_mode_code": (None, 0, None, None, True),
    "dhw_level_raw": (None, 0, None, None, True),
    "counter_1_raw": (None, 0, None, None, True),
    "counter_2_raw": (None, 0, None, None, True),
    "off_peak_input_raw": (None, 0, None, None, True),
    "comp_c": (None, 1, None, None, True),
    "comp_r": (None, 1, None, None, True),
    "dp_raw": (None, 0, None, None, True),
    "ventilation_flow": (None, 0, None, None, True),
    "ventilation_speed": ("rpm", 0, None, "measurement", True),
    "vmc_energy": ("kWh", 3, "energy", None, True),
    "hp_energy": ("kWh", 3, "energy", None, False),
    "resistance_energy": ("kWh", 3, "energy", None, False),
    "total_energy": ("kWh", 3, "energy", None, False),
    "dhw_energy": ("kWh", 3, "energy", None, False),
    "filter_wear": ("%", 0, None, "measurement", True),
    "hp_active_raw": (None, 0, None, None, True),
}
TFLOW_FLAGS = ("resistance_request", "hp_request", "resistance_active", "hp_active")
TFLOW_COUNTERS = (*DISCOVERY_SENSORS, "valid_frames", "invalid_frames", "truncated_frames", "report_age")

def tflow_sensor_schema(spec):
    unit, decimals, device_class, state_class, diagnostic = spec
    args = {"accuracy_decimals": decimals}
    if unit: args["unit_of_measurement"] = unit
    if device_class: args["device_class"] = device_class
    if state_class: args["state_class"] = state_class
    if diagnostic: args["entity_category"] = "diagnostic"
    return sensor.sensor_schema(sensor.Sensor, **args)

TFLOW_VMC_FIELDS = ("vmc_temperature", "ventilation_speed", "ventilation_flow", "vmc_energy", "filter_wear")

def validate_tflow(config):
    if not config["integrated_vmc"] and any(k in config for k in TFLOW_VMC_FIELDS):
        raise cv.Invalid("T.Flow ventilation entities require integrated_vmc: true")
    return config

TFLOW_SCHEMA = cv.All(cv.Schema({
    cv.GenerateID(): cv.declare_id(TFlowUSB),
    cv.Required("profile"): cv.one_of("TFLOW", upper=True),
    cv.Optional("model", default="HYGRO_PLUS"): cv.enum({"HYGRO_PLUS": TFLOW_MODELS.HYGRO_PLUS, "NANO": TFLOW_MODELS.NANO}, upper=True),
    cv.Optional("integrated_vmc", default=True): cv.boolean,
    cv.Optional("target_temperature"): number.number_schema(TFlowNumber, unit_of_measurement="°C", device_class="temperature"),
    cv.Optional("operating_mode"): select.select_schema(TFlowModeSelect),
    cv.Optional("comfort_days"): number.number_schema(TFlowNumber, unit_of_measurement="d", entity_category="config"),
    cv.Optional("vacation_days"): number.number_schema(TFlowNumber, unit_of_measurement="d", entity_category="config"),
    **{cv.Optional(k): tflow_sensor_schema(v) for k, v in TFLOW_SENSORS.items()},
    **{cv.Optional(k): binary_sensor.binary_sensor_schema(entity_category="diagnostic") for k in TFLOW_FLAGS},
    cv.Optional("software"): text_sensor.text_sensor_schema(text_sensor.TextSensor, entity_category="diagnostic"),
    cv.Optional("diagnostics", default={}): cv.Schema({
        **{cv.Optional(k): sensor.sensor_schema(accuracy_decimals=1 if k == "report_age" else 0,
              **({"unit_of_measurement": "s"} if k == "report_age" else {}), entity_category="diagnostic")
           for k in TFLOW_COUNTERS},
        **{cv.Optional(k): text_sensor.text_sensor_schema(entity_category="diagnostic")
           for k in ("status", "capture_status", "last_command")},
        **{cv.Optional(k): binary_sensor.binary_sensor_schema(entity_category="diagnostic")
           for k in ("usb_mounted", "data_available")},
    }),
}).extend(cv.COMPONENT_SCHEMA).extend(TRANSPORT_SCHEMA), validate_tflow, cv.only_on_esp32, cv.only_with_framework("esp-idf"))

# Slots match inspirair::REGISTERS; identity remains two words in wire order.
INSPIRAIR_FIELDS = ("operating_level", "product_sap", "board_sap", "software_version",
                   "inlet_temperature", "extract_air_temperature", "bypass", "error_code")
INSPIRAIR_SCHEMA = cv.All(cv.Schema({
    cv.GenerateID(): cv.declare_id(InspirAIRUSB),
    cv.Required("profile"): cv.one_of("INSPIRAIR", upper=True),
    cv.Required("model"): cv.one_of("TOP", upper=True),
    cv.Optional("slave_address", default=2): cv.int_range(min=1, max=247),
    **{cv.Optional(k): (text_sensor.text_sensor_schema(text_sensor.TextSensor, entity_category="diagnostic")
       if k in ("product_sap", "board_sap") else sensor.sensor_schema(sensor.Sensor,
       **({"unit_of_measurement":"°C", "accuracy_decimals":2, "device_class":"temperature", "state_class":"measurement"}
          if k in ("inlet_temperature", "extract_air_temperature") else {"accuracy_decimals":0})))
       for k in INSPIRAIR_FIELDS},
    cv.Optional("diagnostics", default={}): cv.Schema({
        **{cv.Optional(k): sensor.sensor_schema(accuracy_decimals=1 if k == "report_age" else 0,
           **({"unit_of_measurement":"s"} if k == "report_age" else {}), entity_category="diagnostic") for k in TFLOW_COUNTERS},
        cv.Optional("status"): text_sensor.text_sensor_schema(entity_category="diagnostic"),
        **{cv.Optional(k): binary_sensor.binary_sensor_schema(entity_category="diagnostic") for k in ("usb_mounted", "data_available")},
    }),
}).extend(cv.COMPONENT_SCHEMA).extend(TRANSPORT_SCHEMA), cv.only_on_esp32, cv.only_with_framework("esp-idf"))

async def inspirair_to_code(config):
    cg.add_define("USE_ALDES_USB_INSPIRAIR")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_slave_address(config["slave_address"]))
    for index, key in enumerate(INSPIRAIR_FIELDS):
        if key in config:
            if key in ("product_sap", "board_sap"):
                cg.add(var.set_identity(index - 1, await text_sensor.new_text_sensor(config[key])))
            else:
                cg.add(var.set_sensor(index, await sensor.new_sensor(config[key])))
    d = config["diagnostics"]
    for index, key in enumerate(TFLOW_COUNTERS):
        if key in d:
            cg.add(var.set_counter(index, await sensor.new_sensor(d[key])))
    if "status" in d:
        cg.add(var.set_status(await text_sensor.new_text_sensor(d["status"])))
    for key, setter in (("usb_mounted", "set_mounted"), ("data_available", "set_available")):
        if key in d:
            cg.add(getattr(var, setter)(await binary_sensor.new_binary_sensor(d[key])))
    await register_transport(var, config)

async def tflow_to_code(config):
    cg.add_define("USE_ALDES_USB_TFLOW")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_model(config["model"]))
    for kind, key, setter in ((0, "target_temperature", "set_setpoint"), (1, "comfort_days", "set_comfort_days"), (2, "vacation_days", "set_vacation_days")):
        if key in config:
            minimum = 50 if kind == 0 else 1
            entity = await number.new_number(config[key], min_value=minimum, max_value=65 if kind == 0 else 254, step=0.5 if kind == 0 else 1)
            cg.add(entity.set_parent(var))
            cg.add(entity.set_kind(kind))
            cg.add(getattr(var, setter)(entity))
    if "operating_mode" in config:
        entity = await select.new_select(config["operating_mode"], options=["Auto", "Boost", "Comfort", "Vacation"])
        cg.add(entity.set_parent(var))
        cg.add(var.set_mode(entity))
    for index, key in enumerate(TFLOW_SENSORS):
        if key in config:
            cg.add(var.set_sensor(index, await sensor.new_sensor(config[key])))
    for index, key in enumerate(TFLOW_FLAGS):
        if key in config:
            cg.add(var.set_flag(index, await binary_sensor.new_binary_sensor(config[key])))
    if "software" in config:
        cg.add(var.set_software(await text_sensor.new_text_sensor(config["software"])))
    d = config["diagnostics"]
    for index, key in enumerate(TFLOW_COUNTERS):
        if key in d:
            cg.add(var.set_counter(index, await sensor.new_sensor(d[key])))
    for key in ("status", "capture_status", "last_command"):
        if key in d:
            cg.add(getattr(var, "set_" + key)(await text_sensor.new_text_sensor(d[key])))
    for key, setter in (("usb_mounted", "set_mounted"), ("data_available", "set_available")):
        if key in d:
            cg.add(getattr(var, setter)(await binary_sensor.new_binary_sensor(d[key])))
    await register_transport(var, config)

def CONFIG_SCHEMA(config):
    profile = cv.one_of("TONE", "DISCOVERY", "TFLOW", "INSPIRAIR", upper=True)(config.get("profile", "TONE"))
    config = dict(config, profile=profile)
    config = {"DISCOVERY": DISCOVERY_SCHEMA, "TFLOW": TFLOW_SCHEMA, "INSPIRAIR": INSPIRAIR_SCHEMA, "TONE": TONE_SCHEMA}[profile](config)
    if "tinyusb_id" in config:
        config.setdefault("usb_link_id", cv.declare_id(NativeUSBLink)(None))
    return config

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
    await register_transport(var, config)

def final_validate(config):
    uart.final_validate_device_schema("aldes_usb", require_rx=True,
                                      require_tx=config["profile"] != "DISCOVERY")(config)
    full = fv.full_config.get()
    buses = list(full.get("uart", []))
    for component in full.get("usb_cdc_acm", {}).get("interfaces", []):
        buses.append(component)
    for bus in buses:
        if bus.get(CONF_ID) == config["uart_id"] and bus.get("debug", {}).get("dummy_receiver", False):
            raise cv.Invalid("aldes_usb must be the sole stream reader: disable dummy_receiver")
    if "tinyusb_id" in config and len(full.get("usb_cdc_acm", {}).get("interfaces", [])) != 1:
        raise cv.Invalid("Aldes native USB configuration requires exactly one CDC interface")
    logger = fv.full_config.get().get("logger", {})
    if "tinyusb_id" in config and logger.get("hardware_uart") in ("USB_CDC", "USB_SERIAL_JTAG"):
        raise cv.Invalid("aldes_usb owns the native USB PHY: use logger.hardware_uart: UART0 (baud_rate: 0 for network-only logs)")
    if config["profile"] in ("DISCOVERY", "TFLOW", "INSPIRAIR"):
        verbose = {"DEBUG", "VERBOSE", "VERY_VERBOSE"}
        if logger.get("level", "DEBUG") not in verbose or logger.get("initial_level", logger.get("level", "DEBUG")) not in verbose:
            raise cv.Invalid(f"{config['profile']} requires DEBUG or more verbose logging")
        if logger.get("logs", {}).get("aldes_usb", "DEBUG") not in verbose:
            raise cv.Invalid(f"{config['profile']} requires DEBUG aldes_usb logs")

    if "tinyusb_id" in config:
        for pin in (19, 20):
            if pins.PIN_SCHEMA_REGISTRY.get_count("esp32", "esp32", pin):
                raise cv.Invalid(f"GPIO{pin} is reserved for native USB D-/D+")

FINAL_VALIDATE_SCHEMA = final_validate

@coroutine_with_priority(CoroPriority.FINAL)
async def ensure_datetime_count():
    # The shared adapter uses DateTimeEntity even for profiles without dates.
    # ESPHome only generates this count when at least one entity is registered.
    if CORE.platform_counts.get("datetime", 0) == 0:
        cg.add_define("ESPHOME_ENTITY_DATETIME_COUNT", 0)

async def to_code(config):
    if config["profile"] == "INSPIRAIR":
        await inspirair_to_code(config)
        return
    if config["profile"] == "TFLOW":
        await tflow_to_code(config)
        return
    if config["profile"] == "DISCOVERY":
        await discovery_to_code(config)
        return
    # T.One adapters are compiled even in custom T.One YAML without drafts.
    cg.add_define("USE_DATETIME_DATETIME")
    CORE.add_job(ensure_datetime_count)
    cg.add_define("USE_ALDES_USB_APPLICATION_TX")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    for key in ("developer_mode", "automatic_recovery", "raw_logging"):
        cg.add(getattr(var, "set_" + key)(config[key]))
    if config["developer_mode"] and "recovery_switch" in config:
        ent = await switch.new_switch(config["recovery_switch"])
        cg.add(ent.set_parent(var))
        cg.add(var.set_recovery_switch(ent))
    if "continuous_technical_monitoring" in config:
        ent = await switch.new_switch(config["continuous_technical_monitoring"])
        cg.add(ent.set_parent(var))
        cg.add(var.set_continuous_monitoring_switch(ent))
    cg.add(var.set_last_message(await text_sensor.new_text_sensor(config["last_message"])))
    if "installation_id" in config:
        cg.add(var.set_installation_id(await text_sensor.new_text_sensor(config["installation_id"])))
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
    for index, (key, page, offset, width, _) in enumerate(RAW_FIELDS):
        if key in config:
            cg.add(var.set_raw_sensor(index, page, offset, width, await sensor.new_sensor(config[key])))
    for index, key in enumerate(UNKNOWN_WORDS):
        if key in config:
            cg.add(var.set_unknown_word(index, await sensor.new_sensor(config[key])))
    if "heating_setback" in config:
        cg.add(var.set_heating_setback(await sensor.new_sensor(config["heating_setback"])))
    if "household_composition" in config:
        cg.add(var.set_household_composition(await text_sensor.new_text_sensor(config["household_composition"])))
    if "unknown_21_86" in config:
        cg.add(var.set_unknown_86(await sensor.new_sensor(config["unknown_21_86"])))
    if "time_id" in config:
        cg.add(var.set_time_source(await cg.get_variable(config["time_id"])))
    for key in ("pac_clock", "vacation_departure", "vacation_return"):
        if key in config:
            cg.add(getattr(var, "set_" + key)(await text_sensor.new_text_sensor(config[key])))
    for key in ("vacation_departure_draft", "vacation_return_draft"):
        if key in config:
            ent = await datetime.new_datetime(config[key]); cg.add(ent.set_parent(var)); cg.add(getattr(var,"set_"+key)(ent))
    if "program_vacation" in config:
        ent = await button.new_button(config["program_vacation"]); cg.add(ent.set_parent(var))
    if "clear_vacation" in config:
        ent = await button.new_button(config["clear_vacation"])
        cg.add(ent.set_parent(var))
    for key in ("pong_13",):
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
    for key,action in ACQUISITION_BUTTONS.items():
        if key in config:
            ent=await button.new_button(config[key]); cg.add(ent.set_parent(var)); cg.add(ent.set_action(action))
    if "fallback_temperature_limits" in config:
        cg.add(var.set_fallback_limits(*[config["fallback_temperature_limits"][k] for k in LIMIT_KEYS]))
    for i,k in enumerate(LIMIT_KEYS):
        if "effective_"+k in config: cg.add(var.set_effective_limit(i,await sensor.new_sensor(config["effective_"+k])))
    if "temperature_limits_source" in config: cg.add(var.set_limits_source(await text_sensor.new_text_sensor(config["temperature_limits_source"])))
    if "dhw_heating" in config:
        cg.add(var.set_dhw_heating(await binary_sensor.new_binary_sensor(config["dhw_heating"])))
    cg.add(var.set_model_aqua(config["model"] == "TONE_AQUAAIR"))
    cg.add(var.set_energy_poll_interval(config["energy_poll_interval"].total_milliseconds))
    for key, spec in SECONDARY_SENSORS.items():
        if key in config["secondary"]:
            cg.add(var.set_secondary_sensor(spec[0], await sensor.new_sensor(config["secondary"][key])))
    for i, p in enumerate("abcd"):
        key = "program_" + p + "_schedule"
        if key in config["secondary"]:
            cg.add(var.set_program_schedule(i, await text_sensor.new_text_sensor(config["secondary"][key])))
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
    await register_transport(var, config)


async def register_transport(var, config):
    await uart.register_uart_device(var, config)
    if "tinyusb_id" in config:
        cg.add_define("USE_ALDES_USB_NATIVE_CDC")
        usb = await cg.get_variable(config["tinyusb_id"])
        cg.add_global(cg.RawStatement('#include "esphome/components/aldes_usb/native_usb.h"'))
        cg.add(cg.RawExpression(f"aldes_usb_config::configure({usb})"))
        update = await cg.process_lambda(
            Lambda(f"id({config[CONF_ID]}).set_link_available(available);"),
            [(cg.bool_, "available")], return_type=cg.void)
        link = cg.new_Pvariable(config["usb_link_id"], usb, update)
        await cg.register_component(link, {})
