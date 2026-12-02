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

- Establish a working clock-write command. Both layouts tried in the
  [clock-write investigation](research/topics/clock-write/README.md) failed;
  keep further trials separate from the normal component.
- Once writing is validated, study **Clock drift** detection and optional automatic
  correction in ESPHome or Home Assistant.

### Energy history

- Identify the meaning, periods and chronological order of historical energy
  and cost blocks in reports `0x25`–`0x28`, and validate against independent data.
  See the [energy history investigation](research/topics/energy-history/README.md).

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
