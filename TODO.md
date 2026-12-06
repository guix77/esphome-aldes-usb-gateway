# TODO

Open work only. Completed checks belong in the
[validation record](research/validation/validation.md); detailed experiments stay
in the linked investigations.

## Open protocol research

### USB host initialization

- Find a reliable alternative to the preliminary five-minute electrical shutdown
  of T.One AIR/AquaAIR and validate a connection procedure. See the
  [USB investigation](research/topics/usb-enumeration/README.md).

### Report acquisition

- Find deterministic sequences to request T.One reports and return to `0x21`
  without changing PAC settings, including a neutral return from `0x24`. See
  [report transitions](research/topics/report-transitions/README.md).

### Unknown fields and proprietary protocols

- Validate **Active heating setback** across AquaAIR Eco/Comfort transitions and characterize its behavior in
  programmed modes and cooling, where applicable. See the
  [field analysis](research/reports/0x21.md#heating-setback-at-7576).
- Identify the field at `0x21` offset 86 by observing future variations during
  normal use. See the
  [existing investigation](research/reports/0x21.md#report-21-offset-86-investigation-after-first-hardware-write).
- Decode unknown fields through independent observations. See the
  [report analyses](research/reports/README.md), especially
  [0x20](research/reports/0x20.md), [0x21](research/reports/0x21.md) and
  [0x24](research/reports/0x24.md).
- Explore proprietary protocols of other Aldes equipment using passive captures.
  See [T.Flow research](research/topics/tflow/README.md) and
  [equipment observations](research/validation/community-validation.md).

### Vacation dates

- Complete AquaAIR hardware validation of vacation date programming. See
  [vacation-write evidence](research/topics/vacation-write/README.md).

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

- Obtain raw DEBUG RX/TX logs for [AquaAIR issue #6](https://github.com/guix77/esphome-aldes-usb-gateway/issues/6)
  and establish why K1 was reported confirmed before changing confirmation logic.
  See the [analysis and capture request](research/topics/aquaair/README.md#k1-confirmation-investigation).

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

### T.One AIR

- Extend coverage to other units and hardware/software versions, cooling
  and scheduled modes; compare K7–K9/tenth-slot candidates. Check probes, technical measurements,
  physical states and unknown fields against independent readings. See
  [AIR observations](research/validation/community-validation.md#tone-air).
- Validate queued vacation actions.

### T.One AquaAIR

- Have Edtech hardware-validate developer acquisitions and the 1 °C K1 return: acquired
  reports, independent K1 temporary change/restoration, external-change protection
  and final stable `0x21`. See [AquaAIR research](research/topics/aquaair/README.md).
- Extend target-control coverage to K5/K6 and readings to K6, other units/versions, cooling and scheduled modes,
  technical/DHW probes, natural heating/DHW transitions and unknown fields 83/86;
  validate queued DHW/vacation command reliability. See
  [AquaAIR observations](research/validation/community-validation.md#tone-aquaair).
- Identify unexposed DHW settings only from independent IHM observations and raw
  reports; see the [DHW inventory](research/topics/aquaair/README.md#unexposed-dhw-settings).

### T.Flow Hygro+ and Nano

- When deepening T.Flow support and hardware validation, define four reference
  configurations: `aldes-tflow`, `aldes-tflow-developer`, `aldes-tflow-vmc` and
  `aldes-tflow-vmc-developer`. Replace the `tflow-all-entities` test scenario with
  `aldes-tflow-vmc-developer`, sharing packages using the same structure as T.One.
  Eventually provide two Web installer variants, with and without integrated VMC,
  both without developer entities.
- Obtain the first passive ESP32-S3 hardware results for the experimental T.Flow
  profile, distinguishing VMC variants. Explore Nano and other unknown formats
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
