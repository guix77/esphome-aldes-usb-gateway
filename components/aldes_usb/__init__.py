"""Aldes ConnectBox USB device clone for ESP32-S3 (ESP-IDF only)."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import final_validate as fv, pins
from esphome.components import esp32, climate, select, sensor, binary_sensor, text_sensor, button, time
from esphome.const import CONF_ID

DEPENDENCIES = ["esp32"]
AUTO_LOAD = ["climate", "select", "sensor", "binary_sensor", "text_sensor", "button", "time"]
CONFLICTS_WITH = ["tinyusb", "usb_cdc_acm", "usb_host", "tinyusb_keyboard"]
MULTI_CONF = False
ns = cg.esphome_ns.namespace("aldes_usb")
AldesUSB = ns.class_("AldesUSB", cg.Component)
ZoneClimate = ns.class_("ZoneClimate", climate.Climate)
ModeSelect = ns.class_("ModeSelect", select.Select)
VacationClearButton = ns.class_("VacationClearButton", button.Button)
ReconnectUSBButton = ns.class_("ReconnectUSBButton", button.Button)
ResetUSBButton = ns.class_("ResetUSBButton", button.Button)
ObservedSensor = ns.class_("ObservedSensor", sensor.Sensor)
ObservedTextSensor = ns.class_("ObservedTextSensor", text_sensor.TextSensor)

AIR_MODES = ["Off", "Heating Comfort", "Heating Eco", "Heating Program A", "Heating Program B",
             "Cooling Comfort", "Cooling Boost", "Cooling Program C", "Cooling Program D"]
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
}
DIAGNOSTIC_TEXT = ("status", "active_page", "last_command")
DIAGNOSTIC_BINARY = ("usb_mounted", "data_available", "command_pending")

def validate_zones(config):
    zones = [z["zone"] for z in config.get("zones", [])]
    if len(zones) != len(set(zones)):
        raise cv.Invalid("Each zone K1-K6 may be configured only once")
    if config["diagnostic_mode"] and config["allow_writes"]:
        raise cv.Invalid("Set diagnostic_mode: false before enabling allow_writes")
    if any(key in config for key in ("pac_clock", "vacation_departure", "vacation_return")) and "time_id" not in config:
        raise cv.Invalid("Timestamp entities require time_id referencing a standard ESPHome time component with the PAC timezone")
    return config

CONFIG_SCHEMA = cv.All(cv.Schema({
    cv.GenerateID(): cv.declare_id(AldesUSB),
    cv.Optional("diagnostic_mode", default=True): cv.boolean,
    cv.Optional("allow_writes", default=False): cv.boolean,
    cv.Optional("automatic_recovery", default=False): cv.boolean,
    cv.Optional("raw_logging", default=False): cv.boolean,
    cv.Optional("zones", default=[]): cv.ensure_list(ZONE_SCHEMA),
    cv.Optional("air_mode"): select.select_schema(ModeSelect),
    cv.Optional("ecs_mode"): select.select_schema(ModeSelect),
    cv.Optional("ecs_level"): sensor.sensor_schema(ObservedSensor, unit_of_measurement="%", accuracy_decimals=0),
    cv.Optional("time_id"): cv.use_id(time.RealTimeClock),
    cv.Optional("pac_clock"): text_sensor.text_sensor_schema(ObservedTextSensor, device_class="timestamp", entity_category="diagnostic"),
    cv.Optional("vacation_departure"): text_sensor.text_sensor_schema(ObservedTextSensor, device_class="timestamp"),
    cv.Optional("vacation_return"): text_sensor.text_sensor_schema(ObservedTextSensor, device_class="timestamp"),
    cv.Optional("clear_vacation"): button.button_schema(VacationClearButton),
    cv.Optional("reconnect_usb", default={"name": "Reconnect USB"}): button.button_schema(
        ReconnectUSBButton, entity_category="diagnostic", icon="mdi:usb"),
    cv.Optional("reset_usb", default={"name": "Reset USB stack"}): button.button_schema(
        ResetUSBButton, entity_category="diagnostic", icon="mdi:usb"),
    cv.Optional("diagnostics", default={}): cv.Schema({
        **{cv.Optional(k): sensor.sensor_schema(entity_category="diagnostic", **v) for k,v in DIAGNOSTIC_SENSORS.items()},
        **{cv.Optional(k): text_sensor.text_sensor_schema(entity_category="diagnostic") for k in DIAGNOSTIC_TEXT},
        **{cv.Optional(k): binary_sensor.binary_sensor_schema(entity_category="diagnostic") for k in DIAGNOSTIC_BINARY},
    }),
}).extend(cv.COMPONENT_SCHEMA), cv.only_on_esp32, cv.only_with_framework("esp-idf"),
    esp32.only_on_variant(supported=[esp32.VARIANT_ESP32S3]), validate_zones)

def final_validate(config):
    logger = fv.full_config.get().get("logger", {})
    if logger.get("hardware_uart") in ("USB_CDC", "USB_SERIAL_JTAG"):
        raise cv.Invalid("aldes_usb owns the native USB PHY: use logger.hardware_uart: UART0 (baud_rate: 0 for network-only logs)")
    for pin in (19, 20):
        if pins.PIN_SCHEMA_REGISTRY.get_count("esp32", "esp32", pin):
            raise cv.Invalid(f"GPIO{pin} is reserved for aldes_usb native USB D-/D+")

FINAL_VALIDATE_SCHEMA = final_validate

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    for key in ("diagnostic_mode", "allow_writes", "automatic_recovery", "raw_logging"):
        cg.add(getattr(var, "set_" + key)(config[key]))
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
    if "time_id" in config:
        cg.add(var.set_time_source(await cg.get_variable(config["time_id"])))
    for key in ("pac_clock", "vacation_departure", "vacation_return"):
        if key in config:
            cg.add(getattr(var, "set_" + key)(await text_sensor.new_text_sensor(config[key])))
    if "clear_vacation" in config:
        ent = await button.new_button(config["clear_vacation"])
        cg.add(ent.set_parent(var))
    for key in ("reconnect_usb", "reset_usb"):
        ent = await button.new_button(config[key])
        cg.add(ent.set_parent(var))
    d = config["diagnostics"]
    for index, key in enumerate(DIAGNOSTIC_SENSORS):
        if key in d:
            cg.add(var.set_diagnostic_sensor(index, await sensor.new_sensor(d[key])))
    for index, key in enumerate(DIAGNOSTIC_TEXT):
        if key in d:
            cg.add(var.set_diagnostic_text(index, await text_sensor.new_text_sensor(d[key])))
    for index, key in enumerate(DIAGNOSTIC_BINARY):
        if key in d:
            cg.add(var.set_diagnostic_binary(index, await binary_sensor.new_binary_sensor(d[key])))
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
