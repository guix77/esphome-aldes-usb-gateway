# TODO

## Open protocol research

Hardware observations and protocol research are complementary. Share protocol
findings and anonymized captures in [Research & Discovery](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/categories/research-discovery),
hardware results in [Hardware Testing & Validation](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/categories/hardware-testing-validation),
and questions and suggestions in [Questions & Feedback](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/categories/questions-feedback).
Issues track reproducible bugs and work the maintainer has decided to take on.
Detailed experiments and negative results stay in the linked investigations;
completed checks stay in the [validation record](research/validation/validation.md).

### USB host initialization

- **Find a reliable alternative to the preliminary five-minute electrical
  shutdown of T.One AIR/AquaAIR.** Understand host initialization and enumeration,
  and validate a reliable connection procedure before changing installation
  guidance. The [USB investigation](research/topics/usb-enumeration/README.md)
  records results, unsuccessful reset/reconnect attempts and instrumentation
  limits; the root cause remains unresolved. Subsequent OTA updates need no shutdown.
  [Join the USB connection discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/3).

### Report acquisition

- Closed the nine-byte initialization candidate after three negative AIR trials.
  Preserve [evidence and archived patch](research/topics/frame-9/README.md);
  no further trials planned. The general neutral return from `0x24` remains open.

- **Request different T.One reports and return to `0x21` without changing PAC
  settings.** Only `0x26` energy acquisition currently has a validated deterministic
  sequence on the reference AIR. Manual startup ACK observations are not a general
  route; the guarded K1 return is an experimental setting-changing workaround,
  and a neutral deterministic exit from `0x24` remains unknown. Review successful,
  unsuccessful and interrupted trials in [report transitions](research/topics/report-transitions/README.md).
  [Join the report acquisition discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/4).
- Improve on-demand acquisition and technical monitoring once deterministic
  sequences are established; do not restore removed tools merely to repeat old trials.

### Unknown fields and proprietary protocols

- **Heating setback at `0x21` offsets 75–76 validated on AIR, 3 December 2026**:
  repeated Eco/Comfort alternations with unchanged targets give 200/0 (2/0 °C),
  sometimes one report late. Promoted to standard read-only `heating_setback`,
  Diagnostic and disabled by default, for AIR/AquaAIR and Web. The standard
  entity is now hardware-validated on AIR; it uses the temperature icon and one
  display decimal, without reducing internal decoding precision. AquaAIR,
  programmed modes and cooling remain open.
  The PAC applies the setback; climate targets are unchanged. See the
  [field evidence](research/reports/0x21.md#heating-setback-at-7576).
- **Developer `unknown_86` implemented, awaiting hardware validation**: raw UInt8
  from `0x21` offset 86, Diagnostic, enabled by default, no unit or interpretation.
  HA history can observe future changes during normal use. Reported chronology:
  26 November `0x09`, 27 November `0x0A`, 3 December `0x0B`; stable across observed
  setting/mode, damper-opening and energy-acquisition changes. Counter/internal
  event index remains hypothetical; electrical restarts appear more numerous than
  increments, and a wider field is not excluded. See the
  [existing investigation](research/reports/0x21.md#report-21-offset-86-investigation-after-first-hardware-write).
  No acquisition change or new research campaign; validate the entity before committing.
- Decode unknown fields while separating correlation, community hypotheses and
  independent validation; retain rejected interpretations. See the
  [report analyses](research/reports/README.md), especially
  [0x20](research/reports/0x20.md), [0x21](research/reports/0x21.md) and
  [0x24](research/reports/0x24.md). Known low-byte frequency duplication is not an
  open request for a second frequency sensor.
- Explore protocols of other Aldes equipment from passive captures after hardware
  verification; never presume T.One/T.Flow compatibility. See
  [T.Flow research](research/topics/tflow/README.md) and
  [equipment observations](research/validation/community-validation.md).

### Vacation dates

- AIR nonzero vacation writes validated by owner-reported readback; general
  atomic programming added. Complete AquaAIR hardware validation. See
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

- Implemented in software: bounded volatile waiting for ordinary settings, latest
  intention per field, absolute 90-second expiry, revalidation at dispatch and
  cancellation on USB discontinuity, uncertain results or detected external edits.
  Climate and Air/DHW mode displays retain observations briefly during a healthy
  periodic energy cycle. No submitted-command replay or new diagnostic entity.
  See [transaction architecture](docs/architecture.md#settings-transactions),
  [user feedback](docs/usage.md#check-the-result-of-a-command),
  `tests/test_component.cpp` and `tests/test_protocol.cpp`.
- **Validated on the reference three-zone AIR, 3 December 2026**: same-zone
  coalescing, multizone serialization with immediate and roughly 20-second USB
  deliveries, three requests during a 20.063-second energy excursion, retained
  control usability, Heating comfort to eco followed by three targets, and
  preservation of a physical override observed after confirmation. See the
  [hardware record](research/validation/validation.md#user-command-queue-hardware-validation--3-december-2026)
  and [selected evidence](research/captures/README.md#user-command-queue-3-december-2026).
- **Still hardware-unqualified**: cancellation of an unsent conflicting intention,
  90-second expiry, 60-second retained-display expiration, USB-loss cancellation
  and uncertain-result handling (automated coverage exists). Extend coverage to
  other AIR units/versions, cooling, K4–K6, AquaAIR/DHW and queued vacation actions.
  These trials are not electrical USB captures or independent Modbus validation.
- **Optimistic display validated on the reference three-zone AIR, 3 December
  2026**: immediate waiting targets, replacement without intermediate visual
  rollback, multizone targets and thermostat modes, and display during energy
  acquisition. Per-field priority remains latest valid waiting intention, pending
  transaction, then observation. Admission, confirmation and remembered targets
  use only observations; no optimistic persistence or replay. See the
  [follow-up hardware record](research/validation/validation.md#queued-settings-optimistic-display--3-december-2026).
  Cancellation, expiry and failure rollback retain automated coverage; these
  follow-up trials do not qualify them on hardware.
- **Zone reactivation validated on the reference three-zone AIR, 3 December
  2026**: restoration of the remembered target and direct temperature changes
  on an individually stopped thermostat. The strictly no-remembered-target case
  and combined mode + temperature calls remain automated-test coverage only.
  Explicit targets use the existing zone slot and mode/limit checks; mode-only
  requests retain guarded restoration and ask for a target in HA when none exists.
  No default, boot send or optimistic persistence. See the
  [reactivation hardware record](research/validation/validation.md#zone-reactivation--3-december-2026).
- Keep navigation, recovery budgets and K1 journal/restoration independent of
  pending requests. Do not extend waiting to prolonged recovery or technical
  monitoring to make an automation complete.

## Hardware validation

Choose any applicable subset from the detailed
[community validation guide](research/validation/community-validation.md). Share results in
the [T.One AIR and AquaAIR](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/1), [T.Flow](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2),
or [Discovery](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/5) discussions, as appropriate.

### T.One AIR

- Extend K4–K6 coverage and compare K7–K9/tenth-slot candidates, cooling,
  scheduled modes and other hardware/software versions. Check probes, technical
  measurements, physical states and unknown fields against independent readings.
  See [AIR observations](research/validation/community-validation.md#tone-air).

### T.One AquaAIR

- Validate USB connection and common AIR features, extra zones, DHW modes/gauge/
  probes, heating/DHW transitions, energy/costs and model-specific unknown fields.
  See [AquaAIR observations](research/validation/community-validation.md#tone-aquaair).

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
