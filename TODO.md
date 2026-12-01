# TODO

## USB host initialization

- Find a reliable alternative to powering off the T.One AIR/AquaAIR PAC for five minutes before connecting the ESP32-S3. Investigate host startup and enumeration using the [USB investigation](research/topics/usb-enumeration/README.md), then validate the replacement procedure before updating the installation guides. OTA updates do not require this shutdown.

## Report acquisition

- Find a reliable way to request specific reports and return to report `0x21` without changing device settings. Only the energy report `0x26` currently has a validated deterministic acquisition sequence.
- Improve on-demand acquisition and technical monitoring once deterministic sequences are established.

## Device clock

- Establish a working clock-write command. Both layouts tried in the [clock-write investigation](research/topics/clock-write/README.md) failed; keep further trials separate from the normal component.
- Once writing is validated, study **Clock drift** detection and optional automatic correction in ESPHome or Home Assistant.

## Energy history

- Identify the meaning, periods and chronological order of historical energy
  and cost blocks in reports `0x25`–`0x28`, and validate them against independent
  data. See the [energy history investigation](research/topics/energy-history/README.md).

## Hardware validation

### T.One AIR

- Validate K4–K6 on equipped installations and compare K7–K9 and the tenth candidate slot with independent observations; capture raw `0x21` words 25–32 and 65–72. See [0x21 research](research/reports/0x21.md) and [community validation](research/validation/community-validation.md).
- Validate cooling, scheduled-mode behavior and other firmware versions against independent readings; expand fan/probe coverage beyond the measured AIR operating points. See [community validation](research/validation/community-validation.md).
- Compare unknown `0x21` words 75–76 and byte 83 against independent Eco and routing observations, including transitions. See [0x21 research](research/reports/0x21.md).

### T.One AquaAIR

- Validate USB enumeration, AIR zones and DHW modes, gauge, probes and routing against the IHM, including natural transitions. See [community validation](research/validation/community-validation.md).
- Validate additional zones and the eight raw `0x21` candidate words on equipped installations; compare with independent settings and temperatures. See [0x21 research](research/reports/0x21.md).
- Validate model-specific energy, report navigation and owner-initiated writes with independent readback. See [community validation](research/validation/community-validation.md).

### T.Flow

- Perform the first passive ESP32-S3 hardware trial: enumeration, report framing and recovery across compatible variants. Compare temperatures, operating states and energy with independent readings. See [T.Flow research](research/topics/tflow/README.md).
