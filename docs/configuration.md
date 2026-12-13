# ESPHome configuration

This reference is for a gateway managed with ESPHome Device Builder or your own
YAML. Start with [installation](installation.md) for a new device or to adopt
Web firmware. Changes below take effect after validating, compiling and installing
the configuration; they do not modify the running gateway on their own.

The examples use the `v0.5.2` references and ESPHome 2026.11.0. Use the
same version for all project packages in a device configuration. For
the controls and diagnostics exposed by the component, see the current
[entity catalogue](entities.md). Discovery uses a different, passive profile:
see its [configuration guide](discovery.md).

The experimental `TFLOW` profile supports remote ESPHome packages. Follow the
[T.Flow guide](tflow.md) for installation, model/VMC selection and controls.
Do not combine T.Flow with T.One packages or Discovery.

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
        name: Living room
      temperature:
        name: Living room PAC temperature
    - zone: 3
      climate:
        name: Office
      temperature_sensor: office_temperature
    - zone: 6
      temperature:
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
compatibility. See the [T.Flow setup](tflow.md#telemetry) and the
[entity catalogue](entities.md) for exposure conditions.

For T.One in a local checkout, add
`developer: !include packages/tone-developer.yaml` alongside the existing local
device package.

Add the developer package to the existing personal configuration, alongside its
firmware reference. For example:

```yaml
packages:
  gateway: github://guix77/esphome-aldes-usb-gateway/firmware/tone-air-3.yaml@v0.5.2
  developer: github://guix77/esphome-aldes-usb-gateway/packages/tone-developer.yaml@v0.5.2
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
| `profile` | `TONE`; `TONE`, `DISCOVERY` or experimental `TFLOW` | Selects the adapter; Discovery and T.Flow accept separate restricted schemas. See the T.Flow guide for its package reference. |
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

## USB and timezone constraints

The component requires an ESP32-S3 with ESP-IDF and owns native USB on GPIO19/20.
It cannot share those pins or the native USB controller with ESPHome's USB host,
TinyUSB/CDC/keyboard components or a native USB console. Use the board's separate
USB/UART connector for serial flashing and logging.

Distribution variants receive timezone rules from Home Assistant. Model packages
instead set the Home Assistant time source's timezone explicitly from
`pac_timezone`. In both cases the timezone must match the PAC's local clock; the
gateway does not set that clock. See [installation](installation.md#web-installation)
for the Home Assistant timezone procedure.

## Vacation period

`vacation_departure` and `vacation_return` remain read-only PAC timestamp sensors.
`vacation_departure_draft` and `vacation_return_draft` are editable datetime entities;
`program_vacation` is a Configuration button. Both dates are prepared in RAM and
are sent together only by **Program vacation**. `clear_vacation` remains available.
Use the configured PAC timezone, valid dates in 1980–2107 with seconds set to zero.
A new period requires a future departure and a later return. Ambiguous and
nonexistent DST times are rejected. Only a post-delivery matching report confirms
the write. Historical sensors retain their original identities and behavior. Drafts are separate entities. AIR hardware readback is
validated; AquaAIR still needs hardware validation.
