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

- Identify the periods and chronological order of the remaining blocks in reports `0x25`–`0x28`, and compare them with the IHM. The last `0x26` block already supplies cumulative energy and costs. See [energy-history research](research/topics/energy-history/README.md).
