# TODO

Open work only. Evidence and procedures belong in the linked records and guides.

## Open protocol research

### USB host initialization

- Find a reliable alternative to the preliminary five-minute electrical shutdown
  of T.One AIR/AquaAIR and validate a connection procedure. See the
  [USB investigation](research/topics/usb-enumeration/README.md).

### Report acquisition

- Find deterministic sequences to request T.One reports and return to `0x21`
  without changing PAC settings, including a neutral return from `0x24`. See
  [report transitions](research/topics/report-transitions/README.md), including AIR
  validation of the periodic-return hypothesis.

### Unknown fields and proprietary protocols

- Resume outlet-state investigation only when new discriminating evidence is
  available, prioritizing independently observed **AquaAIR K2-only** P24. See the
  [outlet-state topic and capture plan](research/topics/outlet-states/README.md#next-discriminating-observation).
- Validate **Active heating setback** across AquaAIR Eco/Comfort transitions and characterize its behavior in
  programmed modes and cooling, where applicable. See the
  [field analysis](research/reports/0x21.md#heating-setback-at-7576).
- Extend AquaAIR P24 hardware coverage across installations and operating regimes,
  test the composite DHW heating diagnostic across natural transitions, and
  distinguish calculated saturation temperature from other Temp_HP interpretations.
  See the [latest evidence and limits](research/reports/0x24.md#aquaair-research-handoff-15-december-2026).
- Extend hardware validation of the [P22 configuration](research/reports/0x22.md),
  especially physical outlet-slot order and unqualified code, area and time meanings.
- Explore writing AquaAIR household composition; see the
  [validated read mapping](research/reports/0x21.md#household-composition-at-83).
- Distinguish runtime, wall-clock and event triggers for byte 86 across further
  natural increments/resets with tighter counter brackets. See the
  [counter comparison](research/reports/0x21.md#byte-86-and-countrelanceprio-15-december-2026).
- Confirm the five-level ECS gauge/LED correspondence, especially blinking code 24
  versus steady code 25, and independently qualify `DhwV40` units/scale. See the
  [gauge hypothesis](research/reports/0x21.md#synchronized-gauge-comparison-and-led-level-hypothesis).
- Decode unknown fields through independent observations. See the
  [report analyses](research/reports/README.md), especially
  [0x20](research/reports/0x20.md), [0x21](research/reports/0x21.md) and
  [0x24](research/reports/0x24.md).
- Explore proprietary protocols of other Aldes equipment using passive captures.
  See [T.Flow research](research/topics/tflow/README.md) and
  [equipment observations](research/validation/community-validation.md).

### Device clock

- Implement clock synchronization once a working USB clock-write command is
  established. See the [clock-write investigation](research/topics/clock-write/README.md).
- Once writing is validated, study **Clock drift** detection and optional automatic
  correction in ESPHome or Home Assistant.

### Energy history

- Observe the annual block shift at the transition to 2027 and establish
  month/year rollover rules; explain historical-versus-cumulative differences,
  zero older annual costs and historical tariff recalculation. Extend the AquaAIR
  mapping with independently dated AIR evidence. See the
  [remaining energy-history questions](research/topics/energy-history/README.md#open-questions-and-future-evidence).

## User command reliability

- Investigate the underlying cause of delayed K1 reversion in
  [AquaAIR issue #6](https://github.com/guix77/esphome-aldes-usb-gateway/issues/6)
  and extend coverage to other scenarios, including the warning-on-reversion path. See the
  [AquaAIR validation scope](research/validation/validation.md#aquaair-v040-validation-sample--78-december-2026).

Hardware-validate the following cases across the remaining T.One equipment and
modes listed under [Hardware validation](#hardware-validation):

- Cancellation of unsent intentions on external setting/mode conflicts, USB
  loss/reset and unsafe context; preservation of independent waiting requests.
- The 90-second waiting expiry and observed-state rollback while displays remain held.
- Uncertain delivery or application, and optimistic display rollback after
  failure, cancellation or expiry.
- Zone reactivation without a remembered target, and combined mode + temperature
  requests.

## Hardware validation

Use the [community validation guide](research/validation/community-validation.md)
for equipment-specific procedures and reporting.

### Web installation and adoption

- Qualify browser flashing, Wi-Fi/API provisioning and ESPHome adoption of the
  distributed configurations on hardware, including credential preservation.
  See the [installation workflow](docs/installation.md).

### T.One AIR and AquaAIR

- Extend integrated native CDC hardware qualification to repeated cold starts, remaining commands,
  further K1 return conditions on AIR/AquaAIR, disconnect/backpressure
  and the other profiles. Qualify remaining
  expiry-recovery cases and revised retry-budget charging/exhaustion/renewal on
  AIR; see [native CDC feedback and scope](research/topics/usb-enumeration/README.md#integrated-native-cdc-air-feedback--14-december-2026).

- Extend hardware coverage using the [community validation guide](research/validation/community-validation.md#shared-tone-observations),
  including vacation programming and queued DHW/vacation actions.
- Validate remaining developer acquisitions on both models and extend `0x24`
  coverage across operating conditions and installations; see the
  [AquaAIR procedure](research/validation/community-validation.md#tone-aquaair).
- Identify USB fields for unexposed AquaAIR DHW settings: temperature setpoint,
  anti-legionella, all-electric mode and anode maintenance/reset.

### T.Flow Hygro+ and Nano

- Observe natural Boost return; see
  [command provenance](research/topics/tflow/README.md#native-command-provenance).
- Extend USB and control feedback to other installations and VMC variants;
  explore Nano and unknown formats with Discovery first. Other T.Flow variants
  remain outside Web distribution pending hardware evidence. See
  [T.Flow observations](research/validation/community-validation.md#tflow-hygro-and-nano).

### InspirAIR Top and Side

- Explore each model's appropriate USB interface, enumeration and spontaneous
  traffic with Discovery; document positive and negative outcomes. See
  [InspirAIR observations](research/validation/community-validation.md#inspirair-top-and-side).

### Other Aldes equipment

- Investigate suitable ConnectBox USB interfaces after hardware verification;
  use passive Discovery without assuming protocol compatibility. See
  [other equipment](research/validation/community-validation.md#other-aldes-equipment).
