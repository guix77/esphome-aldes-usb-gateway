# Configuration reference

This reference describes ESPHome 2026.11.0 and component v0.1.0. Entity-specific
schemas, visibility and behaviour are exhaustively listed in the
[entity catalogue](entities.md). Standard ESPHome entity fields such as `name`,
`id`, `icon`, `disabled_by_default`, filters and internal visibility remain usable.

## Package structure and overrides

- `packages/base.yaml`: N16R8/ESP-IDF, USB-safe logger, Wi-Fi/API/OTA and the version-pinned external component.
- `packages/common.yaml`: T.One time, native OTA, standard report 0x21/0x26 entities and operational diagnostics.
- `packages/aldes-discovery.yaml`: independent passive USB adapter, DEBUG instrumentation and bounded boot-log replay.
- `packages/zones.yaml`: typed zone list, three thermostats by default.
- `packages/aldes-tone-air.yaml` / `aldes-tone-aquaair.yaml`: include common/zones; only AquaAIR adds ECS controls and DHW energy/cost.
- `packages/developer.yaml`: optional complete developer entity set, model-specific technical probes and DEBUG/raw logging.
- `packages/distribution.yaml`: provisioning, adoption and published updates, using the same common/zones entities.
- `firmware/aldes-tone-air-0.yaml` through `-6.yaml` and AquaAIR equivalents:
  public firmware variants used for installation and adoption.
- `firmware/aldes-discovery.yaml`: public Discovery configuration, not distributed by the Web installer.
- Root YAML files: tracked six-zone models; ignored `*.local.yaml` files hold personal device overrides.

| Substitution | Package default | Purpose |
|---|---|---|
| `device_name` | `aldes-gateway` | Stable ESPHome network identity |
| `pac_timezone` | `Europe/Paris` | Set explicitly to the PAC's local timezone |
| `zone_count` | `"3"` | Integer 0–6; creates K1 through the selected count; zero creates no zones |
| `zone_1_name` … `zone_6_name` | `K1` … `K6` | Climate name; separate sensor appends ` temperature` |
| `configured_zones` | Typed slice of `default_zones` | Complete replacement list for advanced zone configuration |

Local dictionaries override package fields. For example:

```yaml
aldes_usb:
  air_mode:
    name: Air operating mode
  secondary:
    cooling_cost:
      disabled_by_default: true
```

ESPHome normally concatenates lists. **Do not append `aldes_usb.zones` to a model
package**: that can duplicate zone numbers. Replace the typed substitution instead:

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
```

Here `office_temperature` must be the `id` of a separately declared ESPHome sensor.
This preserves nonconsecutive zones, optional climate/sensor creation and external
current-temperature sources. It does not validate K6 on hardware.

To add developer tools, add a second package at the **same tag**:

```yaml
packages:
  gateway: github://guix77/esphome-aldes-usb-gateway/packages/aldes-tone-air.yaml@v0.1.0
  developer: github://guix77/esphome-aldes-usb-gateway/packages/developer.yaml@v0.1.0
```

This turns on detailed instrumentation; manual acquisition may require a guarded
temporary K1 return. Existing HA entity registry choices are retained across updates.

## Complete component options

Defaults below are **component defaults**, not necessarily package choices.

| Key | Default / accepted values | Meaning |
|---|---|---|
| `profile` | `TONE`; `TONE` or `DISCOVERY`, case-insensitive | Compilation-time adapter selection; Discovery rejects T.One fields |
| `id` | Generated | Component ID; packages use `gateway` |
| `model` | `TONE_AIR`; `TONE_AIR` or `TONE_AQUAAIR`, case-insensitive | Static decoder/model selection, no autodetection |
| `developer_mode` | `false` | Permit developer entities and advanced acquisitions; the developer package supplies their declarations |
| `raw_logging` | `false` | Detailed traces only together with developer mode; DEBUG logging needed |
| `automatic_recovery` | `true` | Bounded automatic ACK recovery on 20/25/26/27/28; not a master TX switch |
| `energy_poll_interval` | `0s`; zero or ≥15 min | Periodic energy navigation; packages use `15min` |
| `secondary_polling.enabled` | `false` | Developer-only experimental periodic secondary acquisition |
| `secondary_polling.technical_interval` | `15min`, ≥5 min | Technical refresh interval when periodic acquisition is enabled |
| `secondary_polling.configuration_interval` | `6h`, ≥15 min | Configuration refresh interval when enabled |
| `technical_monitoring_duration` | `10min`, 1–60 min | Monitoring measured from first valid 0x24, then attempts a guarded exit |
| `pac_identity` | Absent; nonempty 1–63 characters | Installer-declared binding for persistent PAC limits; change on PAC replacement |
| `fallback_temperature_limits.heating_min` | `16`, range 5–35 °C | Local validation fallback |
| `fallback_temperature_limits.heating_max` | `24`, range 5–35 °C | Local validation fallback |
| `fallback_temperature_limits.cooling_min` | `22`, range 5–35 °C | Local validation fallback |
| `fallback_temperature_limits.cooling_max` | `31`, range 5–35 °C | Local validation fallback |
| `time_id` | Absent | Standard ESPHome time source, required for any clock/vacation timestamp entity |
| `zones` | `[]` | Unique zone dictionaries, `zone` required in 1–6 |
| `zones[].climate` | Absent | Native climate schema |
| `zones[].temperature` | Absent | Read-only PAC zone temperature sensor schema |
| `zones[].temperature_sensor` | Absent | ID of external sensor for climate current temperature; not a new entity |
| `secondary` | `{}` | Energy/cost in standard mode; other reports require developer mode; probes must match model |
| `diagnostics` | `{}` | Operational state in standard mode; counters/research diagnostics require developer mode |
| Entity keys | Mostly absent | Every root, secondary and diagnostic key is listed in the catalogue |
| Standard component options | ESPHome defaults | Schema extends `cv.COMPONENT_SCHEMA` |

Each pair of fallback limits must be strictly increasing and all values use
0.5 °C steps. Effective priority: coherent observed 0x22 → identity/model-bound
persistent PAC limits → YAML fallback → built-in 16–24 heating / 22–31 cooling.
Neither fallback nor the cache writes limits to the PAC. Both current and requested
K1 must pass the applicable limits during a temporary return.

`last_message` is created by default. All other entities require declarations.
The model packages declare the standard set; the developer package declares the
additional set and enables `developer_mode`. Declaring developer entities,
raw logging or periodic technical acquisition without developer mode is rejected.
No developer entities are silently ignored. Standard entity overrides remain usable.
The [catalogue](entities.md) lists presence, category and initial HA activation.

Native USB is exclusively owned: ESP32-S3, ESP-IDF only; rejects `tinyusb`,
`usb_cdc_acm`, `usb_host`, `tinyusb_keyboard`, native USB console and other use of
GPIO19/20. Use `logger.hardware_uart: UART0`; `baud_rate: 0` leaves network logs.
The periodic polling configuration does not change at runtime.

See official [packages](https://esphome.io/components/packages/),
[substitutions](https://esphome.io/components/substitutions/) and
[external components](https://esphome.io/components/external_components/).

Discovery configuration uses only `profile`, `id`, `capture_status`, `usb_mounted`, its USB counter keys and standard component options. See the [complete entity list](entities.md#discovery-only-usb-diagnostics) and [profile guide](discovery.md). It cannot be combined with an AIR/AquaAIR or developer package.

## Distributed firmware

`distribution.yaml` adds provisioning, adoption and published HTTP updates to the
same standard Aldes entities used by model packages. Its timezone comes from
Home Assistant; custom YAML retains `pac_timezone`. Distribution is an installation
mechanism, not a separate entity profile. See [Web installation](web-installation.md).

## Device clock

`pac_clock` exposes **Device clock**, a read-only timestamp from report 0x21.
There is no supported clock-setting action or drift sensor. The
[clock-write investigation](../research/topics/clock-write/README.md) records failed trials
and preserves the research code separately.
