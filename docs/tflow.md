# Experimental T.Flow telemetry and controls

T.Flow Hygro+ and Nano have experimental reading and control support through an
ESPHome checkout, outside the Web Installer. First positive community reading
trials cover one Hygro+ installation; Nano is untested. **Native writes and the
integrated CDC fix remain hardware-unvalidated on this gateway.** See the
[hardware evidence and its limits](../research/topics/tflow/README.md#first-community-hardware-feedback--10-december-2026).

## Install from an experimental checkout

Use a complete checkout containing this profile, ESPHome **2026.11.0** or newer,
and the project's ESP32-S3 DevKitC-1 N16R8 / ESP-IDF configuration. T.Flow uses
the checkout-based reference below and is not a Web installer variant.

[tflow.yaml](../tflow.yaml) is the local development configuration.
[firmware/tflow.yaml](../firmware/tflow.yaml) is a checkout-based
user reference with relative paths to the component and package: keep it in that
checkout instead of copying the file alone into Device Builder. Both use
[packages/tflow.yaml](../packages/tflow.yaml). Do not combine with
T.One, Discovery, `tone-common.yaml` or `tone-developer.yaml`.

Create an ignored root `tflow.local.yaml` for personal settings:

```yaml
packages:
  device: !include tflow.yaml
  # Optional: expose the eight additional raw diagnostics.
  # developer: !include packages/tflow-developer.yaml
substitutions:
  device_name: aldes-tflow
```

Put `wifi_ssid`, `wifi_password` and a unique `api_encryption_key` in private
`secrets.yaml` next to the top-level configuration, following
[secrets.yaml.example](../secrets.yaml.example). From the checkout root:

```sh
docker compose run --rm esphome config tflow.local.yaml
docker compose run --rm esphome compile tflow.local.yaml
```

These commands do not upload. For an agreed hardware trial, flash through the
board's **COM / USB-UART** port with the equipment disconnected. The separate
USB/OTG port and GPIO19/20 are reserved for the heater. Determine cable, power
paths and connection/shutdown procedure from that T.Flow's documentation; the
T.One procedure has not been qualified for T.Flow. Check power arrangements
before connecting simultaneous sources.

## Model and integrated ventilation

One component and [main package](../packages/tflow.yaml) support four
compile-time combinations. Set substitutions in the private override:

```yaml
substitutions:
  model: HYGRO_PLUS
  integrated_vmc: 'true'
```

The defaults are Hygro+ with integrated ventilation. Choose `model: NANO` for
Nano and `integrated_vmc: 'false'` without integrated VMC. These are independent
settings: select them from the actual equipment. Changing them
requires rebuilding and installing the firmware; there is no automatic model
detection. Software configuration support does not establish hardware compatibility.
See the [entity catalogue](entities.md#experimental-tflow-readings) for the
readings exposed by each setting.

## Native commands

The main package includes temperature and mode controls; a developer package is
not required. Use the [entity catalogue](entities.md#experimental-tflow-readings)
for ranges, steps, modes and duration defaults.

Set the duration **before** selecting Comfort or Vacation. Changing a duration
draft sends nothing and does not alter a command already submitted. Restarting
discards the drafts. The heater's unlimited-duration option is not available;
acceptance of every finite duration remains unvalidated. A matching mode cannot
confirm that the requested duration was applied. Boost's documented automatic
return to Auto is reflected when observed.

Commands require a healthy connection and recent readings. Only one request is
accepted at a time; wait for its result before submitting another. Controls show
an accepted request immediately, while the separate observed setpoint and mode
readings continue to show telemetry. Check **Last command result**: local
acceptance and USB delivery do not establish that the heater applied the setting.
On failure or timeout, controls return to valid observed values or become unknown.
Commands are never retried automatically, restored at startup or sent to initialize
a silent heater. For confirmation deadlines and error handling, see
[T.Flow transactions](architecture.md#tflow-transactions).

## Telemetry

The [entity catalogue](entities.md#experimental-tflow-readings) lists every reading,
its limits and its exposure in the main or optional developer package. Add
`tflow-developer.yaml` alongside the main package as shown above for additional
raw diagnostics; it preserves model/VMC settings and requires no T.One developer
options.

Energy values are experimental and are not yet eligible for Home Assistant's
Energy dashboard. No costs, daily history or persistent correction are synthesized.
Raw fields with unqualified meanings should not be treated as physical measurements.

## Freshness and transport losses

Readings start unknown and become unavailable after 60 seconds without a valid
report or when the USB connection loses trust. Reconnection requires fresh data;
previous readings are not restored from flash or Home Assistant history.
**USB mounted** alone does not establish reception, and **Data available** does
not guarantee every optional field is known. See the
[diagnostic catalogue](entities.md#tflow-diagnostics) to interpret status and loss
indicators, and [availability invariants](architecture.md#tflow-availability-and-errors)
for implementation details.

DEBUG logging is required. Collect network logs privately using the
[collection/export workflow](discovery.md#collect-and-export-a-capture).
Logs are bounded, collection can lose data, and the board keeps no persistent
capture archive. Keep originals private and review them before sharing.

## Further hardware trials

Follow the [requested T.Flow trials](../research/validation/community-validation.md#tflow-hygro-and-nano)
and share results in the [T.Flow discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2).
Host tests and firmware compilation do not establish physical compatibility.
