# Community hardware validation

Active protocol research is closed. This guide concerns validation of existing
behavior and compatibility within the documented profiles, not new unknown-field,
report-navigation, outlet-state or energy-history capture campaigns. Results and
limitations are retained in the [research index](../README.md) and
[validation record](validation.md). Open stabilization work is in [TODO](../../TODO.md).

- [T.One AIR](#tone-air)
- [T.One AquaAIR](#tone-aquaair)
- [Shared T.One observations](#shared-tone-observations)
- [T.Flow Hygro+ and Nano](#tflow-hygro-and-nano)
- [InspirAIR Top and Side](#inspirair-top-and-side)
- [Sharing a result](#how-to-share-a-useful-result)

## Before observing

Follow [installation](../../docs/installation.md) and
[USB connections and power](../../docs/troubleshooting.md#usb-connections-and-power).
Use only the profile matching the equipment. Product-level ConnectBox support
alone establishes neither electrical roles nor protocol compatibility.
Compare existing functions during ordinary use or owner-intended changes; verify
restoration afterwards. Stop on unexpected behavior. Do not provoke faults,
protections, defrost or unqualified commands. Software tests and builds do not
establish hardware compatibility; repeated observations on one installation
are not independent installations.

## T.One AIR

The reference installation is a three-zone AIR without DHW. The
[T.One guide](../../docs/tone.md) describes supported behavior; the
[hardware record](validation.md) scopes actual trials. Generalization to all
PAC firmware, cooling and scheduled modes is not established. The AIR/AquaAIR
installation discussion #1 is closed. Report reproducible defects through Issues,
with only the evidence needed to reproduce them.

## T.One AquaAIR

Five- and six-zone AquaAIR have community hardware evidence, including native
CDC; see the [five-zone field record](validation.md#aquaair-field-feedback--6-december-2026)
and [six-zone observations](validation.md#aquaair-ecs-and-navigation-handoff-10-december-2026).
These do not qualify every command, operating mode or failure path. The
[continuous-monitoring observations](validation.md#continuous-monitoring-on-air-and-aquaair--1516-december-2026)
add scoped resumption evidence, separate from control and long-term retention.

For existing developer acquisitions, distinguish report navigation from lasting
K1 restoration. Check the original setting after the pre-restoration hold and
60-second passive watch; do not interrupt an unresolved restoration to reproduce
an edge case. The delayed-reversion investigation remains in
[issue #9](https://github.com/guix77/esphome-aldes-usb-gateway/issues/9).
The [DHW heating diagnostic](../../docs/entities.md#dhw-activity-diagnostic) is a
composite observation with sample limits, not a universal state enumeration.

## Shared T.One observations

Remaining functional hardware checks concern the existing commands and safety
paths listed in [TODO](../../TODO.md#user-command-reliability): external conflicts,
unsent cancellation, waiting expiry, uncertain delivery, display rollback, zone
reactivation, combined mode/target requests and queued DHW/vacation actions.
Compare the independent IHM or thermostat, expected and actual settings, unchanged
neighboring zones and final restoration. Do not mistake a second USB-derived HA
entity for independent evidence, or local TX-buffer drainage for PAC application.
Web flashing, provisioning and ESPHome adoption also retain their hardware limits.

Protocol results and remaining unknowns belong in the existing
[report audits](../reports/README.md), [outlet-state conclusions](../topics/outlet-states/README.md)
and [energy-history interpretation](../topics/energy-history/README.md). Their
closure does not validate unknown fields, physical damper position or new writes.

## T.Flow Hygro+ and Nano

[T.Flow discussion #2](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2)
remains open for hardware validation. Follow the [T.Flow guide](../../docs/tflow.md)
for supported functions and connection precautions. Current
[feedback](../topics/tflow/README.md#native-cdc-and-migration-feedback--15-december-2026)
covers one Hygro+ B200-FAN with integrated VMC, including native CDC, controls
and duration acceptance on the heater display. Nano and other configurations
remain hardware-unvalidated and outside Web distribution. Do not assume that
shared configuration or passing fixtures establish support on those variants.

Validate only documented T.Flow behavior after confirming the hardware interface
and known 77-byte format. For owner-intended changes, compare requested
temperature/mode/duration with the independent heater display and telemetry;
there is no duration readback. Natural Boost return, other installations,
energy-counter interpretation and fitted VMC measurements retain the limits
recorded in [T.Flow research](../topics/tflow/README.md). Include model, firmware,
VMC configuration, timings and positive or negative connection results.
Web flashing, provisioning and adoption still require hardware qualification.

## InspirAIR Top and Side

[InspirAIR discussion #8](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/8)
remains open for hardware validation. The experimental **Top** profile has no
hardware validation; USB role, electrical compatibility and Modbus RTU over CDC
are unverified. **Side** is unsupported. Follow the
[Top first-trial procedure](../../docs/inspirair.md#first-hardware-test) only after
verifying the actual connector, electrical characteristics and USB roles.
The gateway implements a USB device, not a USB host.

The candidate reader sends only eight allowlisted FC03 reads; it is not passive.
Use the documented stop conditions, record exact model/reference and firmware,
independent readings and connection outcome, and do not infer compatibility
from serial Modbus references or successful software tests.

## How to share a useful result

Use the dedicated T.Flow/InspirAIR discussions above for hardware validation,
[Questions & Feedback](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/categories/questions-feedback)
for questions, and Issues for reproducible bugs or work accepted by the maintainer.
Partial or negative results are useful when their scope is explicit.

Give exact equipment/firmware, gateway version and installation method, installed
options, timezone, expected result, actual result and restoration. For a defect or
hardware validation, retain only the minimal relevant timestamped RX/TX and
independent observations, identifying gaps, delays and whether a value derives
from USB. This is not a request for additional protocol-research captures.

Remove credentials, addresses, identifiers and private dates before sharing.
Follow the [capture policy](../captures/README.md#installation-id-redaction),
including P22 Installation ID redaction, decoded identifiers and checksum
provenance. Keep original logs private. See [contributing](../../CONTRIBUTING.md).
