# Aldes Gateway

An autonomous USB device gateway for Aldes T.One AIR / AquaAIR, implemented as
the `aldes_usb` ESPHome external component on ESP32-S3 with ESP-IDF. The PAC is
the USB **host**. The ESP32 replaces the ConnectBox on its native USB OTG port;
Home Assistant uses ESPHome's encrypted native API. There is no runtime Python
server, MQTT broker, companion container or cloud dependency.

**Status: compiled and tested in software; PAC communication is not yet validated.**
On 26 November the user reported successful ESP32 enumeration on macOS and no
mount on the PAC. See [USB enumeration diagnostics](docs/usb-diagnostics.md).
The example is deliberately passive and refuses settings writes. A successful
build does not establish electrical, USB timing or PAC compatibility.

## Included

- Byte-exact ConnectBox descriptors, a custom TinyUSB class driver and zero
  `GET_LINE_CODING`, independent of the standard CDC-ACM driver.
- Complete-frame validation, both observed RX signatures, additive checksum,
  USB packet boundary handling, freshness and disconnect invalidation.
- Individually configured K1–K6 setpoints, optional zone `climate` entities and
  a global air-mode select: Off, Heating Comfort/Eco/Programs A/B, Cooling
  Comfort/Boost/Programs C/D.
- Optional AquaAIR ECS (DHW) Off/On/Boost and gauge; vacation dates and clear.
- Zone temperatures from report21, exposed as sensors and climate current temperatures.
  A climate can instead use an independent sensor.
- Single commands, masked fields, real report21 readback, no optimistic state,
  no automatic settings retry, bounded recovery with durable reservations.
- Network logs, OTA, USB/protocol diagnostics, and passive decoder functions
  for pages `0x23`–`0x28`. These pages are never polled for extra telemetry.

The initial build targets ESP32-S3 DevKitC-1 / WROOM-1-N16R8: 16 MB flash,
8 MB octal PSRAM, native USB D− GPIO19 / D+ GPIO20. Connect the PAC to the
**native OTG** connector; the board's USB/UART connector is for initial flashing.
See [hardware validation](docs/hardware-validation.md) before connecting a PAC.

## Build and test

The repository is the source of truth. The scripts copy only this component
and example into `/config/aldes-gateway-build` in the existing `esphome`
container. They do not replace its image, mounts or existing configuration.
The host bind path is `~/docker/esphome/config/aldes-gateway-build`.

```sh
./scripts/test.sh             # Native C++ tests, ASan/UBSan, golden vectors
./scripts/check-config.sh     # Installed ESPHome: 17 YAML validation scenarios
./scripts/compile.sh          # Real N16R8 compile, fictional credentials
```

`scripts/test.sh` requires a C++17 compiler and Python 3. It does not require
ESPHome, a device, network access or `.references`. The other scripts use your
existing Docker/Colima container; override `ESPHOME_CONTAINER` if needed.
The compile script downloads ordinary compiler/library dependencies into
ESPHome's cache when necessary. The reference repositories are never needed.

Generated binaries, ELF, resolved dependencies, sdkconfig and SHA256 records are
in `build/artifacts/` (ignored by Git). The default artifacts contain **fictional
credentials** and are compilation evidence, not a configured installation.

For a future hardware build, fill in a local, ignored secrets file, generate
an API key with `openssl rand -base64 32`, then run:

```sh
cp examples/secrets.yaml.example examples/secrets.yaml
# Edit examples/secrets.yaml and the zone names in examples/full.yaml.
./scripts/compile.sh --secrets examples/secrets.yaml
```

The complete [six-zone example](examples/full.yaml) includes Wi-Fi,
encrypted API, OTA and network-only logging. Keep the repository's `components/`
alongside `examples/`; the local external-component path is relative to the
YAML. After manual initial flashing, use ESPHome OTA over the network. Do not
use the PAC-connected USB device as a console or flashing transport.

For a device YAML placed directly in `/config`, the installed local component
is `/config/components/aldes_usb` and its external-component source path is
`components`. The repository example's `../components` path applies only when
the YAML lives in the repository's `examples/` directory.

## Configuration

| Option | Default | Meaning |
|---|---|---|
| `diagnostic_mode` | `true` | Refuse all settings commands (`0x10`) |
| `allow_writes` | `false` | Additional explicit settings enable; incompatible with diagnostic mode |
| `automatic_recovery` | `false` | Permit only the five bounded, observed recovery controls |
| `raw_logging` | `false` | Optional validated frame hex dumps on the network logger |
| `reconnect_usb` | `name: Reconnect USB` | Diagnostic HA button; one-second nonblocking soft detach/attach, only when diagnostic/read-only and idle |
| `reset_usb` | `name: Reset USB stack` | Diagnostic HA button; full esp_tinyusb uninstall/install with at least one second off, sharing the persistent three-per-hour restart budget |
| `zones` | `[]` | Unique `zone: 1` through `zone: 6`, independently configured |
| `air_mode` | absent | Global select; affects every zone |
| `ecs_mode`, `ecs_level` | absent | Optional AquaAIR entities |
| `vacation_departure`, `vacation_return` | absent | Separate timestamp text sensors, normal category; use the PAC timezone from `time_id` |
| `clear_vacation` | absent | Clear both dates with the existing guarded button |
| `diagnostics` | `{}` | Optional entities shown in the example |

Each zone can expose `climate`, `temperature`
(temperature sensor), and/or reference a `temperature_sensor` ID. Entries need
not be consecutive; K6 alone is valid. Climate current temperature uses the
report value by default. An explicitly configured external sensor takes priority.
Zero and FFFF are unavailable; K1/K2 were compared with local Aqara sensors,
while the meaning and availability of other zones still require validation.

The zone climates accept target temperature only. Their reported heat/cool/off
state mirrors the **global** air mode; they advertise no selectable HVAC modes,
presets, heating action or louver state. Use the global select for mode changes.
This avoids offering individual zone OFF without evidence. A reported zero
setpoint is treated as missing, not as proof that a zone is physically off.
The target-only climate design was checked against the current Home Assistant
ESPHome integration source; UI and service behavior still need a live test.

Setpoints accept 16–30 °C in exact 0.5 °C steps, following the upstream guard.
The IHM may impose narrower mode-dependent limits and round half degrees.
Out-of-range or mismatched readback is never shown as successful. K7–K9,
individual OFF, vacation creation, clock setting and schedule writing are not
implemented. Programs A–D use the upstream documented table; their actual
operation requires installation-specific validation.

## Readiness and commands

Valid report21 data stays available for at most 60 seconds and only while
page21 is active, the bus is mounted, and no observed transport/framing fault
has invalidated it. Three complete fresh reports are required before a setting
can be submitted. Reconnection never restores old measurements or requests.

A setting is sent once. `usb_pending` means the host has not completed receipt;
`awaiting_readback` means USB receipt only. A **new**, matching report21 after
USB completion produces `confirmed_by_readback`. This is a matching observed
state, not proof that our command caused it. A nonmatching state remains the
displayed state. There is no fixed 45-second cooldown: commands remain blocked
until confirmation or the bounded transaction ends. USB waits up to 90 seconds,
then readback waits up to 60 seconds. Expiry never retries a setting.

In the example, `automatic_recovery: false` means **no application-level TX at
all**, even if Home Assistant sends a setting request. For the next diagnostic
stage, keep `diagnostic_mode: true`, `allow_writes: false`, and enable only
`automatic_recovery`. This can advance fresh pages20/25/26/27/28, never changes
settings, and stops on page21 or an unsupported page. It never acknowledges21,
polls23/24, sends a speculative pong, or navigates away from21.

## Documentation and provenance

- [Technical analysis and decisions](docs/architecture.md)
- [Protocol offsets and experimental data](docs/protocol.md)
- [Progressive hardware validation and troubleshooting](docs/hardware-validation.md)
- [USB enumeration tracing and Reconnect USB](docs/usb-diagnostics.md)
- [Software validation record](docs/validation.md)
- [Pinned sources, licenses and attribution](docs/references.md)

Research clones live in ignored `.references/`, without Git submodules. Run
`scripts/clone-references.sh` to reproduce the pinned checkouts; existing clones
are left untouched. They contain unmodified upstream sources. Original work
and adaptations are Apache-2.0; retain [NOTICE](NOTICE). ESPHome and linked
dependencies retain their own licenses; see the provenance document for binary
redistribution obligations.

Report21 clock: configure a standard ESPHome `time` platform with the PAC's
local timezone, then set `aldes_usb.time_id` to its ID and optionally add
`pac_clock: {name: PAC clock}`. This diagnostic timestamp is published in UTC
ISO 8601; it does not set either the PAC or ESP clock. The component never
sets the global timezone; standard ESPHome time configuration owns it. The
reference YAML imposes no timezone. When omitted, ESPHome detects the build
environment timezone; configure the standard time platform to match the PAC
before deploying. The personal YAML explicitly uses Europe/Paris. The clock does not require a network time sync to
decode a PAC report. All standard time platforms must share the intended
ESPHome timezone.

`ecs_mode` (Off/On/Boost) and `ecs_level` (% raw gauge, including 24) remain
optional for AquaAIR. AIR configurations omit them. Room `temperature` sensors
remain normal entities and continue to supply the climates. PAC clock invalid,
missing, nonexistent DST local dates and stale reports make that entity
unavailable; a fall-back ambiguous hour follows ESPHome's standard-time choice.
No clock correction or clock-offset entity is implemented. Experimental Advance, ACK and Pong buttons remain available for supervised protocol exploration; bounded periodic energy acquisition is optional and disabled by default.

State publications are suppressed when unchanged, including invalidations.
In diagnostic mode rejected assembled frames are logged with a rejection reason
and bounded hex content, independently of valid-frame `raw_logging`. Partial
frames are logged with the bytes actually captured. Garbage before a recognized
frame header is still discarded for resynchronization. Logging does not change
frame acceptance, recovery reservations or settings-write guards.

The published example is [examples/full.yaml](examples/full.yaml): six zone
climates, six room temperature sensors, all optional ECS entities, air mode,
PAC clock, separate vacation timestamps, clear button and every diagnostic.
For fewer zones, delete entire unused `- zone: N` blocks (not just the names).
For T.One AIR, delete `ecs_mode` and `ecs_level`. No code change is needed.
The personal AIR configuration keeps only K1–K3 and omits both ECS entries.

Replace the old `vacation` block with `vacation_departure` and
`vacation_return`; both use `device_class: timestamp` and the same `time_id`
as PAC clock. A raw zero means no scheduled date and is unavailable, never an
invented Unix epoch or a literal `none`. Invalid and stale dates are unavailable
independently. The clear button and its existing write guards are preserved.
Ambient temperature sensors are normal entities with temperature device class,
°C and `state_class: measurement` for Home Assistant statistics. This metadata
does not change the temperature source used by the climates.

Zone climates advertise no supported standard/custom fan modes. The component
clears unsupported inherited fan state before publishing; no fan mode is
decoded from report21. Global HVAC mode, vent actuator activation/position and
actual heating/cooling demand are distinct; no vent position or climate action
is inferred.

### Write readiness and receive diagnostics

After a confirmed write, a separate aptitude can restore write availability
without waiting for two extra reports following one isolated checksum rejection.
Successive explicit writes are supported; secondary reports and faults revoke
the aptitude. Recovery/energy stabilization and no-replay protections remain.
See [readiness and diagnostic rules](docs/protocol.md#write-readiness-and-diagnostic-refinements-after-the-27-november-trials).

`Invalid frames` retains its existing identity and aggregate meaning for HA
history. `Recognized report interruptions` and `Frame errors` separate benign
packet-boundary transitions from receive errors. Both age sensors publish at
most every10 seconds; internal freshness and other diagnostics keep their
existing cadence. The reference YAML includes the two new optional counters.
