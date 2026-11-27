# ESPHome Aldes USB Gateway

[Français](README.fr.md) · **[Help validate hardware and USB protocol](docs/community-validation.md)**

An autonomous local replacement for the AldesConnect Box on Aldes equipment
with a native USB host interface, implemented as the `aldes_usb` ESPHome external
component on ESP32-S3 with ESP-IDF. Home Assistant uses ESPHome's encrypted native
API; no cloud service is required. Compatibility must be established per device
and firmware: hardware testing so far has been performed on a T.One AIR.

USB communication, selected settings writes and energy polling have been
validated on the tested T.One AIR; see [hardware validation](docs/validation.md).
The example configuration keeps settings writes disabled by default.

## Included

- Byte-exact ConnectBox descriptors, a custom TinyUSB class driver and zero
  `GET_LINE_CODING`, independent of the standard CDC-ACM driver.
- Complete-frame validation, both observed RX signatures, additive checksum,
  USB packet boundary handling, freshness and disconnect invalidation.
- Individually configured K1–K6 setpoints, optional zone `climate` entities and
  a global air-mode select: Off, Heating comfort/eco/programs A/B, Cooling
  Comfort/Boost/Programs C/D.
- Optional AquaAIR ECS (DHW) Off/On/Boost and gauge; vacation dates and clear.
- Zone temperatures from report21, exposed as sensors and climate current temperatures.
  A climate can instead use an independent sensor.
- Single commands, masked fields, real report21 readback, controlled optimistic display,
  no automatic settings retry, bounded recovery with durable reservations.
- Network logs, OTA, USB/protocol diagnostics, and passive decoder functions
  for pages `0x23`–`0x28`. These pages are never polled for extra telemetry.

The initial build targets ESP32-S3 DevKitC-1 / WROOM-1-N16R8: 16 MB flash,
8 MB octal PSRAM, native USB D− GPIO19 / D+ GPIO20. Connect the PAC to the
**native OTG** connector; the board's USB/UART connector is for initial flashing.
See [hardware validation](docs/hardware-validation.md) before connecting a PAC.

## Build and test

The repository is the source of truth. The scripts copy only this component
and example into `/config/esphome-aldes-usb-gateway-build` in the existing `esphome`
container. They do not replace its image, mounts or existing configuration.
The host bind path is `~/docker/esphome/config/esphome-aldes-usb-gateway-build`.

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
| `developer_mode` | `false` | Create configured developer entities; independent of write protection |
| `allow_writes` | `false` | Enables settings commands independently of developer tools |
| `automatic_recovery` | `false` | Permit only the five bounded, observed recovery controls |
| `raw_logging` | `false` | Detailed USB and raw RX/TX capture, effective only with `developer_mode: true` and DEBUG logging |
| `reconnect_usb` | `name: Debug reconnect USB` | Diagnostic HA button; one-second nonblocking soft detach/attach, only in developer mode and idle |
| `reset_usb` | `name: Debug reset USB stack` | Diagnostic HA button; full esp_tinyusb uninstall/install with at least one second off and a five-second manual cooldown; independent of the automatic restart budget |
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

Zone climates offer individual OFF and reflect the global heating/cooling mode.
OFF writes the special zero setpoint for that zone, without changing global Air
mode or other zones. A reported zero is reflected as OFF, not as proof of the
physical damper position. Use the global select to change the PAC's Air mode.

Each thermostat can be turned off and on independently, restoring its last
temperature setpoint. Heating or cooling is controlled exclusively through
Global air mode, even though both modes appear in the thermostat interface.

Setpoints accept 16–30 °C in exact 0.5 °C steps, following the upstream guard.
The IHM may impose narrower mode-dependent limits and round half degrees.
Out-of-range or mismatched readback is never shown as successful. K7–K9,
vacation creation, clock setting and schedule writing are not implemented.
Programs A–D use the upstream documented table; their actual
operation requires installation-specific validation.

ESPHome preferences retain one confirmed target per Climate; a missing, invalid or
out-of-range target prevents restoration. The normal temperature bounds remain
in force, and changing temperature while individually OFF is refused. Preferences
may be flushed later by ESPHome, so an abrupt power loss can lose recent changes.
An incompatible mode request is refused, even if HA displays it. An individually
OFF zone remains OFF when the global mode changes. Individual USB OFF and restore
were validated locally in heating, including a software restart; other zones,
cooling, abrupt power loss and other devices still require validation. See
[the individual OFF design](docs/individual-zone-off-plan.md).

## Readiness and commands

Valid report21 data stays available for at most 60 seconds and only while
page21 is active, the bus is mounted, and no observed transport/framing fault
has invalidated it. After a clean startup, the first valid fresh report enables
writes. After a genuine transport fault, three fresh reports are required;
after normal navigation on a stabilized connection, one fresh report restores
write readiness. Reconnection never restores old measurements or requests.

The diagnostic **Last message** entity provides user-facing feedback about
connection, recovery and commands. A request reported as not sent can be tried
again when the stated condition is resolved. If delivery is uncertain or a sent
request is not confirmed, check the current settings before trying again. No
request is queued or automatically replayed.

A setting is sent once. `usb_pending` means the host has not completed receipt;
`awaiting_readback` means USB receipt only. A **new**, matching report21 after
USB completion produces `confirmed_by_readback`. This is a matching observed
state, not proof that our command caused it. Accepted zone setpoints and Air/ECS
mode changes are published immediately after USB submission is accepted. Their
requested values remain displayed during both pending phases, including when
observations become temporarily unavailable. Air mode changes are also reflected
in the climates' global heat/cool/off display. Other fields keep following actual
observations; temperatures and diagnostics are never optimistic.

Real report21 values are retained separately and exclusively drive protocol
checks, limits, write readiness and readback confirmation. Nonmatching reports
update those real values without replacing the requested display or confirming
the write. Rejected requests do not change the display of an active transaction.
On failure, cancellation or expiry, the affected controls immediately return to
their latest valid real values, even if a transport fault invalidated availability.
Normal observation/freshness publication resumes afterwards: without a valid
report, the next publication marks those controls unavailable again. No optimistic
value is persisted or replayed. Vacation clear and diagnostic buttons have no
optimistic state.

There is no fixed 45-second cooldown: commands remain blocked
until confirmation or the bounded transaction ends. USB waits up to 90 seconds,
then readback waits up to 60 seconds. Expiry never retries a setting.

In the example, `automatic_recovery: false` means **no application-level TX at
all**, even if Home Assistant sends a setting request. For the next diagnostic
stage, keep `allow_writes: false` and enable only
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
No clock correction or clock-offset entity is implemented. Debug ACK, Pong and K1 ±0.5 °C primitives remain available for supervised protocol exploration; bounded periodic energy acquisition is optional and disabled by default.

State publications are suppressed when unchanged, including invalidations.
With `developer_mode: true`, `raw_logging: true` and DEBUG logger level, rejected assembled frames are logged with a rejection reason
and bounded hex content. Partial
frames are logged with the bytes actually captured. Garbage before a recognized
frame header is still discarded for resynchronization. Logging does not change
frame acceptance, recovery reservations or settings-write guards.

The published example is [examples/full.yaml](examples/full.yaml): six zone
climates, six room temperature sensors, optional ECS entities, air mode,
PAC clock, vacation timestamps and selected diagnostics. The complete developer
configuration is [examples/developer.yaml](examples/developer.yaml).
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
Successive explicit writes are supported. Normal navigation preserves transport
stabilization; genuine faults revoke it. Recovery budgets and no-replay protections remain.
See [readiness and diagnostic rules](docs/protocol.md#write-readiness-and-diagnostic-refinements-after-the-27-november-trials).

`Invalid frames` retains its existing identity and aggregate meaning for HA
history. `Recognized report interruptions` and `Frame errors` separate benign
packet-boundary transitions from receive errors. Both age sensors publish at
most every10 seconds; internal freshness and other diagnostics keep their
existing cadence. The reference YAML includes the two new optional counters.

### Entity visibility and developer tools

Configured zone climates, zone temperatures, Air/ECS modes, ECS level, outside
temperature, energy and vacation entities are user entities. ECS level is a
gauge, not a temperature; vacation exposes dates and a clear action, not a
vacation-mode selector. Technical temperatures, compressor frequencies, costs,
limits, versions, PAC clock and selected operational diagnostics are diagnostic
entities. Confirmed acquisition results are enabled by default; other optional
diagnostics remain disabled by default. Data availability still depends on receiving the
corresponding report; no automatic report 24 acquisition is added.

`developer_mode: true` creates configured experimental buttons, raw program
masks and developer counters. Settings-write permission remains separate; the K1 debug buttons require
`allow_writes: true`, a fresh setting and the applicable mode limits. Keep the developer definitions in the YAML to
restore them later. `developer_mode: false` prevents their creation.

Home Assistant applies disabled-by-default only to newly registered entities;
already enabled diagnostics must be disabled manually. ESPHome entities removed
from firmware can be removed from Home Assistant's entity registry, depending
on the Home Assistant version: names, settings and automations referencing them
may need attention when re-enabled. Historical recorder data is separate from
registry entries but retention is governed by Home Assistant. Keep the same
device name and entity names to preserve stable identities where possible.

### Weekly schedules

Optional `secondary.program_a_schedule` through `program_d_schedule` expose
read-only weekly Comfort periods as native text sensors, enabled by default.
For example: `Mon-Fri 07:00-09:00, 17:00-22:00; Sat-Sun 08:00-23:00`.
Consecutive identical days are grouped; all-day non-Comfort is Eco for A/B
and Off for C/D. Day names use English abbreviations and times use 24-hour
notation. If the range display exceeds 255 characters it switches to a complete
24-character timeline per day: C is Comfort, . is Eco or Off as indicated in
the state; the first character is 00:00-01:00. No hourly data is truncated.

Program words use the low 24 bits, LSB first; the high byte is unknown. Monday
first follows community interpretation and should be checked against a distinct
day on the local IHM. Values appear only after a valid report 23 and retain the
last observation; there is no automatic 23 acquisition or schedule writing.
The existing `program_a` through `program_d` hex-mask entities remain available
with `developer_mode: true`; their new Debug names affect identity as described
in the [migration guide](docs/development.md#home-assistant-migration).

### Migration from diagnostic_mode

Remove `diagnostic_mode` from existing configurations. Set `developer_mode: true`
to expose and permit developer tools; use `allow_writes` independently to allow
settings writes. Manual navigation, automatic energy collection and settings
writes remain serialized. `raw_logging` enables detailed capture only together with developer mode.

### Developer primitives and migration

The three Advance buttons, unchanged-K1 rewrite and experimental K6 writes have
been removed. Debug K1 ±0.5 °C remain as manual, guarded primitives independent
of acquisition. See [developer tools, logging and Home Assistant migration](docs/development.md)
for exact guards, removed YAML keys, name changes and validation commands.

## Support

If this project is useful to you, you can optionally [support its development](https://buymeacoffee.com/guix77).

Daily operation keeps report21 and automatic energy acquisition. Technical reports are [requested on demand](docs/automatic-acquisition.md). See the [entity data policy](docs/data-policy.md) for retention, availability and NVS.
