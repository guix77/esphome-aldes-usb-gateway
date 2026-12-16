# TODO

Open work only. Evidence and procedures belong in the linked records and guides.

## Future improvements

- Clock setting and synchronization for T.One AIR and AquaAIR remain desired if
  new USB protocol evidence becomes available; this is not a prerequisite for
  1.0.0. See the [closed clock-write investigation](research/topics/clock-write/README.md).

## User command reliability

- Investigate the underlying cause of delayed K1 reversion in
  [AquaAIR issue #9](https://github.com/guix77/esphome-aldes-usb-gateway/issues/9)
  and extend coverage to other scenarios, including the warning-on-reversion path. See the
  [AquaAIR validation scope](research/validation/validation.md#aquaair-v040-validation-sample--78-december-2026).

Hardware-validate the following cases across the remaining T.One equipment and
modes listed under [Hardware validation](#hardware-validation):

- Cancellation of unsent intentions on external setting/mode conflicts, USB
  loss/reset and unsafe context; preservation of independent waiting requests.
- The 90-second waiting expiry and observed-state rollback while displays remain held.
- Uncertain delivery or application, and optimistic display rollback after
  failure, cancellation or expiry.
- Zone reactivation without a remembered target; combined mode + temperature
  requests on AquaAIR and in AIR cooling/scheduled modes beyond the reference
  heating-mode trials.

## Hardware validation

Use the [community validation guide](research/validation/community-validation.md)
for equipment-specific procedures and reporting.

### Web installation and adoption

- Qualify browser flashing, Wi-Fi/API provisioning and ESPHome adoption of the
  distributed configurations on hardware, including credential preservation.
  See the [installation workflow](docs/installation.md).

### T.One AIR and AquaAIR

- Qualify disconnect/backpressure recovery, remaining expiry-recovery cases and
  revised retry-budget charging/exhaustion/renewal on AIR. See
  [native CDC evidence and limits](research/topics/usb-enumeration/README.md#integrated-native-cdc-air-feedback--14-december-2026).
- Hardware-validate AquaAIR vacation programming and queued DHW/vacation actions;
  see the [shared T.One checks](research/validation/community-validation.md#shared-tone-observations).
- Validate the **AquaAIR-only DHW heating** diagnostic across natural transitions
  beyond the documented recharge samples; see the
  [diagnostic scope](docs/entities.md#dhw-activity-diagnostic).

### T.Flow Hygro+ and Nano

- Observe natural Boost return; see
  [command provenance](research/topics/tflow/README.md#native-command-provenance).
- Extend USB and control feedback to other installations and VMC variants;
  validate only the documented T.Flow format and commands. Other variants
  remain outside Web distribution pending hardware evidence. See
  [T.Flow observations](research/validation/community-validation.md#tflow-hygro-and-nano).

### InspirAIR Top and Side

- Hardware-validate the experimental read-only Top profile only after verifying
  USB electrical roles and interface compatibility. Side remains unsupported. See
  [InspirAIR validation](research/validation/community-validation.md#inspirair-top-and-side).
