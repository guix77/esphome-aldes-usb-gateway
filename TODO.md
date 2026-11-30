# v0.1.0 release checks

- Run the native, schema, package and five reference compilation checks on the final checkout.
- Publish the reviewed sources only after the maintainer's release decision.
- After the tag exists, run `tests/check_remote_packages.py` from a clean configuration directory and confirm the tag-validation workflow succeeds.
- Require successful GitHub CI checks before merging; enable Discussions and disable Wiki in repository settings if available.
- Publish release notes from CHANGELOG.md with the reference ESPHome version and the compatibility limits.

The preparation work does not itself publish a tag or firmware. The detailed
[release checks](docs/development.md#release-checks) define the technical gate.

## USB host initialisation

- Find a reliable alternative to switching off the T.One AIR/AquaAIR PAC for
  5 minutes before connecting the ESP32-S3 and restoring PAC power. This is
  currently the only known procedure that ensures a correct initial USB-host
  state; subsequent OTA updates do not need it. Investigate host/device startup
  and enumeration using the [USB investigations](research/usb/usb-diagnostics.md), and
  validate any replacement procedure before changing the installation guides.

## Device clock

- Establish a working clock-write command from the [clock-write investigation](research/clock-write/README.md); both current layouts failed. Keep further trials separate from the normal component.
- After validation, study **Clock drift** detection and optional automatic correction in ESPHome or Home Assistant.
