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
  [report transitions](research/topics/report-transitions/README.md).
- Extend hardware coverage of P21 energy-display retention to source/cycle expiry
  and fault cancellation; see the [validation scope](research/validation/validation.md#p21-energy-display-retention-validated-behavior-and-capture-scope).

### Unknown fields and proprietary protocols

- Prioritize an independently observed **AquaAIR K2-only** state with complete P24
  reports, then compare the other stable channel combinations. See the
  [outlet-state topic and capture plan](research/topics/outlet-states/README.md#next-discriminating-observation).
- Validate **Active heating setback** across AquaAIR Eco/Comfort transitions and characterize its behavior in
  programmed modes and cooling, where applicable. See the
  [field analysis](research/reports/0x21.md#heating-setback-at-7576).
- Extend AquaAIR P24 hardware coverage across installations and operating regimes,
  independently qualify nonzero indoor fan speed and the Temp_HP identity, and
  verify the current decoder on hardware. See the [ECS evidence and limits](research/reports/0x24.md#aquaair-ecs-comparison-10-december-2026).
- Extend hardware validation of the [P22 configuration](research/reports/0x22.md),
  especially physical outlet-slot order and unqualified code, area and time meanings.
- Identify `0x21` fields `unknown_21_83` and `unknown_21_86` through natural variations,
  using independent routing/operating-state readings alongside complete frames;
  do not infer direct Air/ECS routing from either byte.
  See the [field analysis](research/reports/0x21.md#entities-and-remaining-hypotheses)
  and [AquaAIR procedure](research/validation/community-validation.md#tone-aquaair).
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

- Identify the meaning, periods and chronological order of historical energy
  and cost blocks in reports `0x25`–`0x28`, and validate against independent data.
  See the [energy history investigation](research/topics/energy-history/README.md).

## User command reliability

- Investigate the underlying cause of delayed K1 reversion in
  [AquaAIR issue #6](https://github.com/guix77/esphome-aldes-usb-gateway/issues/6)
  and extend coverage to other scenarios, including the warning-on-reversion path. See the
  [AquaAIR validation scope](research/validation/validation.md#aquaair-v040-validation-sample--78-december-2026).

Hardware-validate the following cases across the remaining T.One equipment and
modes listed under [Hardware validation](#hardware-validation):

- Cancellation of unsent intentions on external setting/mode conflicts, USB
  loss/reset and unsafe context; preservation of independent waiting requests.
- The 90-second waiting expiry and 60-second retained-display expiry.
- Uncertain delivery or application, and optimistic display rollback after
  failure, cancellation or expiry.
- Zone reactivation without a remembered target, and combined mode + temperature
  requests.

## Hardware validation

Use the [community validation guide](research/validation/community-validation.md)
for equipment-specific procedures and reporting.

### T.One AIR and AquaAIR

- Extend hardware coverage using the [community validation guide](research/validation/community-validation.md#shared-tone-observations),
  including vacation programming and queued DHW/vacation actions.
- Validate remaining developer acquisitions on both models and extend `0x24`
  coverage across operating conditions and installations; see the
  [AquaAIR procedure](research/validation/community-validation.md#tone-aquaair).
- Identify USB fields for unexposed AquaAIR DHW settings: temperature setpoint,
  household composition, anti-legionella, all-electric mode and anode maintenance/reset.

### T.Flow Hygro+ and Nano

- Validate native T.Flow writes on hardware, including provisional mode readback
  and duration acceptance; see [command evidence and limits](research/topics/tflow/README.md#native-command-provenance).
- After sufficient hardware qualification, consider Web distribution of the four
  model/VMC combinations from the shared T.Flow package.
- Validate the integrated T.Flow CDC fix on hardware and extend passive results
  to other installations and VMC variants; see the
  [first community feedback](research/topics/tflow/README.md#first-community-hardware-feedback--10-december-2026).
  Explore Nano and other unknown formats
  with Discovery first; no model compatibility is presumed. See
  [T.Flow observations](research/validation/community-validation.md#tflow-hygro-and-nano).

### InspirAIR Top and Side

- Explore each model's appropriate USB interface, enumeration and spontaneous
  traffic with Discovery; document positive and negative outcomes. See
  [InspirAIR observations](research/validation/community-validation.md#inspirair-top-and-side).

### Other Aldes equipment

- Investigate suitable ConnectBox USB interfaces after hardware verification;
  use passive Discovery without assuming protocol compatibility. See
  [other equipment](research/validation/community-validation.md#other-aldes-equipment).
