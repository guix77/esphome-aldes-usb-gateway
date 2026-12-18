# ESPHome configuration

This reference is for a gateway managed with ESPHome Device Builder or your own
YAML. Start with [installation](installation.md) for a new device or to adopt
Web firmware. Changes below take effect after validating, compiling and installing
the configuration; they do not modify the running gateway on their own.

The examples use the `v0.8.0` references and ESPHome 2026.11.0. Use the
same version for all project packages in a device configuration. For
the controls and diagnostics exposed by the component, see the current
[entity catalogue](entities.md).

The `TFLOW` profile supports remote ESPHome packages; variants other than Hygro+
with integrated VMC remain experimental. Follow the
[T.Flow guide](tflow.md) for installation, model/VMC selection and controls.
Do not combine T.Flow with T.One or InspirAIR packages.

Package composition and checkout validation are described in
[development](development.md#profile-packages).

## Choose a reference and identify the device

The [firmware references](../firmware/) include AIR and AquaAIR variants for zero
through six configured thermostats. For example, `tone-air-3.yaml` selects
AIR and zones K1–K3. The distribution variant also defines provisioning, adoption
and the stock update channel; an adopted or personal configuration uses its own
builds instead. The reference itself does not establish hardware qualification:
consult [compatibility](../README.md#hardware-and-compatibility).

Keep the model-and-zone reference aligned with your equipment. When a personal
configuration uses a different number of zones, choose the corresponding reference
and check its resulting configuration before installing. Changing a substitution
alone does not change the variant's advertised adoption and stock update channel.
Customizing or replacing zone definitions does not detect connected thermostats.

| Substitution | Purpose |
|---|---|
| `name` | Device Builder uses the adopted device name. In distribution configurations, a non-empty value suppresses stock **Firmware update** offers. It is not the network-name setting. |
| `device_name` | Base ESPHome network name; choose a different one for each gateway. Firmware references provide a model-and-zone default and enable a MAC suffix. |
| `zone_1_name` … `zone_6_name` | Zone climate name; the default PAC temperature sensor appends ` temperature`. |
| `configured_zones` | Replaces the complete list of configured zone definitions. |
| `component_source` | External component source. The published packages pin it to their release tag; update an explicit override when changing versions. |

The underlying `packages/tone-air.yaml` and `packages/tone-aquaair.yaml`
are also available for custom configurations. Their `zone_count` defaults to three
and accepts `0`–`6`; their `pac_timezone` defaults to `Europe/Paris`. Unlike those
model packages, the `firmware/` distribution variants receive timezone rules from
Home Assistant and do not use `pac_timezone`. See [installation and updates](installation.md)
before switching between configuration types.

`installation_id` is an optional T.One AIR/AquaAIR diagnostic text sensor:

```yaml
aldes_usb:
  installation_id:
    name: Installation ID
    disabled_by_default: true
```

The standard package and Web variants declare it with this default. Developer
mode enables `installation_id` and `heating_setback` by default. Existing
Home Assistant registry choices and explicit `disabled_by_default` overrides apply.
See the [entity catalogue](entities.md) for its source and state behavior, and
[public-capture privacy](../research/captures/README.md#installation-id-redaction)
before sharing its value.

## Names and entity options

T.One AIR/AquaAIR, T.Flow and InspirAIR packages expose the physical Aldes
equipment as a separate ESPHome sub-device with `relation: via`. The main device
is the gateway: Restart, firmware updates, connectivity and protocol diagnostics
belong there. Thermostats, modes, temperatures, energy readings and equipment
technical data belong to `aldes_equipment`.
The gateway inherits `friendly_name: Aldes Gateway` from `base.yaml`; its machine
name is unchanged. `equipment_name` customizes the separate equipment's display
name.

Package entity overrides retain their device assignment. For new equipment
entities or replacement `configured_zones` entries, add
`device_id: aldes_equipment` to each entity declaration. Entities without a
`device_id` belong to the gateway. Equipment diagnostics can still have
`entity_category: diagnostic`; this category does not select their device.

Add substitutions to your personal or adopted YAML. This example changes the
network base name and two room names:

```yaml
substitutions:
  device_name: aldes-upstairs
  zone_1_name: Living room
  zone_2_name: Bedroom
```

Local dictionaries can override individual package entity settings. For example:

```yaml
aldes_usb:
  air_mode:
    name: Air operating mode
  secondary:
    cooling_cost:
      disabled_by_default: true
```

ESPHome entity options such as `name`, `id`, `icon`, `disabled_by_default` and
supported filters apply to the corresponding entity schema. `disabled_by_default`
controls the initial Home Assistant registry state; changing it does not override
an existing registry choice. Renaming a climate can affect its remembered target
used to restore an individually stopped zone; check the target after a rename.

## Select zones and an external temperature sensor

By default, the variant creates consecutive zones from K1. For a nonconsecutive
installation or an external current-temperature source, replace `configured_zones`
in your personal YAML. Do not append `aldes_usb.zones`: ESPHome merges lists and
duplicate zone numbers are rejected.

```yaml
substitutions:
  configured_zones:
    - zone: 1
      climate:
        device_id: aldes_equipment
        name: Living room
      temperature:
        device_id: aldes_equipment
        name: Living room PAC temperature
    - zone: 3
      climate:
        device_id: aldes_equipment
        name: Office
      temperature_sensor: office_temperature
    - zone: 6
      temperature:
        device_id: aldes_equipment
        name: K6 PAC temperature

sensor:
  - platform: homeassistant
    id: office_temperature
    entity_id: sensor.office_temperature
```

Every zone number must be unique and between 1 and 6. A zone can declare a
`climate`, a PAC `temperature` sensor, or both. `temperature_sensor` references
an existing ESPHome sensor ID for that zone's climate display; it does not create
the external sensor. In this example, K3 uses a Home Assistant sensor, and K6
exposes only the PAC reading.

## Developer package

Developer packages extend the matching main package:
`tone-developer.yaml` is for T.One AIR/AquaAIR tools and raw logging;
`tflow-developer.yaml` adds raw T.Flow diagnostics without T.One
`developer_mode` or `raw_logging` options. Neither selects hardware or establishes
compatibility. All entities supplied by these packages are enabled by default;
Home Assistant registry choices and explicit overrides still take precedence.
Both developer packages add on-demand [startup log replay](troubleshooting.md#retrieve-startup-logs).
See the [T.Flow setup](tflow.md#telemetry) and the
[entity catalogue](entities.md) for exposure conditions.

For T.One in a local checkout, add
`developer: !include packages/tone-developer.yaml` alongside the existing local
device package.

Add the developer package to the existing personal configuration, alongside its
firmware reference. For example:

```yaml
packages:
  gateway: github://guix77/esphome-aldes-usb-gateway/firmware/tone-air-3.yaml@v0.8.0
  developer: github://guix77/esphome-aldes-usb-gateway/packages/tone-developer.yaml@v0.8.0
```

It enables developer mode and DEBUG/raw logging and adds technical entities and
manual acquisition tools. Energy is the only periodic acquisition. A manual
acquisition can require a guarded temporary K1 change of 1 °C and restoration,
using the same mechanism on AIR and AquaAIR.
See [acquisition behavior](architecture.md#acquisition-and-return-to-normal-operation) and [developer tools](development.md)
before using these actions. Raw logs can contain sensitive data; review them before
sharing.

## Component options

These are **component defaults**, which may differ from the selected package.
For example, the component defaults to no periodic energy acquisition, whereas
the T.One packages set it to one hour. The energy interval and fallback limits can be
overridden under `aldes_usb:` in your personal YAML.

| Option | Component default / accepted values | Purpose |
|---|---|---|
| `profile` | `TONE`; `TONE`, `TFLOW` or `INSPIRAIR` | Selects the adapter; T.Flow and InspirAIR accept separate restricted schemas. See their model guides for package references. |
| `id` | Generated | Component ID; project packages use `gateway`. |
| `model` | `TONE_AIR`; `TONE_AIR` or `TONE_AQUAAIR` | Selects model-specific behavior; no model detection. |
| `developer_mode` | `false` | Permits developer entities and advanced acquisitions. |
| `raw_logging` | `false` | Enables raw traces with developer mode and DEBUG logging. |
| `automatic_recovery` | `true` | Enables bounded application recovery; it is not a master transmission switch. |
| `energy_poll_interval` | `0s`; zero or at least `15min` | Periodic energy acquisition; T.One packages use `1h`. |
| `fallback_temperature_limits.heating_min` / `heating_max` | `16` / `24` °C | Local heating limits used when higher-priority limits are unavailable. |
| `fallback_temperature_limits.cooling_min` / `cooling_max` | `22` / `31` °C | Local cooling limits used when higher-priority limits are unavailable. |
| `time_id` | Absent | ESPHome time source and PAC timezone required by the clock and editable vacation datetime entities. |
| `zones` | `[]` | Zone definitions; project variants supply them through `configured_zones`. |
| `secondary` | `{}` | Optional energy, cost and developer measurements. |
| `diagnostics` | `{}` | Optional operational and developer diagnostics. |

Each fallback value must be in the range 5–35 °C, in 0.5 °C steps, and each
minimum must be lower than its maximum. The gateway uses coherent PAC limits when
available, then a model-bound persistent cache, then YAML fallback
limits, then the built-in values. Limits may have half-degree boundaries, but sent targets must be whole degrees.
A fallback changes local command validation; it
does not change the PAC's settings. The cache is not tied to an individual PAC.
Before moving the gateway to another PAC of the same model, erase its flash and
reinstall the firmware; this also clears other stored settings and Wi-Fi credentials.

`last_message` is created by default. Other entities require declarations; the
model and developer packages supply their respective sets. Developer-only entities
and raw logging are rejected without developer mode. AquaAIR developer acquisition
remains experimental. See the
[entity catalogue](entities.md) for the available entity keys and defaults.

## Migration from the custom USB driver

When upgrading from v0.5.2 or earlier to v0.6.0, remove these retired
keys from any personal YAML overrides: `rx_packets`, `usb_errors`,
`queue_overflows`, `trace_drops` and `bus_resets`. They were under
`aldes_usb.diagnostics` for T.One, T.Flow and InspirAIR. Updated project packages
already omit them; no change is needed if your personal YAML does not declare them. Update affected Home
Assistant dashboards and automations as well.

These custom-driver counters have no equivalent in native CDC. The `rx_bytes`
counter in T.Flow and InspirAIR counts consumed bytes, not USB packets.
Keep all project packages and any explicit `component_source` override on the
same revision so the matching transport package is included.

## USB and timezone constraints

The supplied packages target the ESP32-S3 reference board with ESP-IDF and
native CDC on GPIO19/20. Do not share that controller or those pins with a USB
host, another USB function or a USB console. Use the separate COM/USB-UART port
for initial flashing. The optional `tinyusb_id` is for the supported single-CDC
configuration; it is not required for a hardware UART.

Hardware UART composition is **experimental**. Operation over a hardware UART
or MCP2221/PAC path is untested on equipment. See the
[transport evidence and limits](../research/topics/usb-enumeration/README.md).

For a custom board or an integration such as TOUG, use the external `aldes_usb`
component with ESP-IDF and an ordinary UART, without the reference-board packages:

```yaml
uart:
  id: aldes_serial
  tx_pin: GPIO1
  rx_pin: GPIO3
  baud_rate: 115200
  data_bits: 8
  parity: NONE
  stop_bits: 1
  rx_buffer_size: 1024

aldes_usb:
  id: gateway
  uart_id: aldes_serial
  profile: TONE
  model: TONE_AIR
```

Pin assignments are examples and must match the board. Disable any other reader,
including a UART debug `dummy_receiver`. The component does not configure or
emulate an external USB bridge. Keep an existing integration’s peripherals and
UART settings; use `uart_id` to select its stream.

Keep the ESPHome timezone aligned with the PAC for timestamps and vacation dates.
A hardware UART provides no USB mount indication; protocol freshness remains the
authority for communication and command admission. See the
[transport contract](architecture.md#usb-transport-and-ownership).
