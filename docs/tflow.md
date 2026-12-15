# Experimental T.Flow telemetry and controls

T.Flow Hygro+ with integrated VMC is available in the Web Installer, with Wi-Fi/API
provisioning, ESPHome adoption and stock OTA updates. Nano and Hygro+ without
integrated VMC remain experimental ESPHome packages only. Native ESPHome CDC
has community hardware confirmation on one B200-FAN Hygro+ with ESP32-S3 N16R8; other T.Flow configurations remain unqualified. See the
[hardware evidence and limits](../research/topics/tflow/README.md#native-cdc-and-migration-feedback--15-december-2026).

<a id="install-from-an-experimental-checkout"></a>

## Web installation

For **Hygro+ with integrated VMC**, select that model in the
[Web Installer](https://guix77.github.io/esphome-aldes-usb-gateway/); no thermostat
count is needed. Follow the [installation, adoption and update workflow](installation.md).
The public reference is [firmware/tflow-hygro-fan.yaml](../firmware/tflow-hygro-fan.yaml).
Browser flashing, provisioning and adoption still need hardware qualification.
OTA has community confirmation only for the installation and migration path in
the hardware evidence linked above.
Other T.Flow combinations and InspirAIR are outside Web distribution.

## Install with ESPHome packages

Use ESPHome **2026.11.0** or newer and the project's ESP32-S3 DevKitC-1 N16R8 /
ESP-IDF configuration. [firmware/tflow.yaml](../firmware/tflow.yaml) is the user
reference for custom configurations: it imports the versioned
[main package](../packages/tflow.yaml), without Web provisioning, adoption or stock
OTA manifests. Do not combine it with T.One packages or Discovery.

Create a personal configuration, for example `tflow-device.yaml`:

```yaml
packages:
  gateway: github://guix77/esphome-aldes-usb-gateway/firmware/tflow.yaml@v0.7.0
  # Optional: expose the eight additional raw diagnostics.
  # developer: github://guix77/esphome-aldes-usb-gateway/packages/tflow-developer.yaml@v0.7.0
substitutions:
  device_name: aldes-tflow
  model: HYGRO_PLUS
  integrated_vmc: 'true'
```

Use the same published project tag for both packages and the component.
These references use `v0.7.0`; installation requires that tag to be published.
For validation before publication, see [development checks](development.md#release-checks).

Put `wifi_ssid`, `wifi_password` and a unique `api_encryption_key` in private
`secrets.yaml` beside your configuration; see
[secrets.yaml.example](../secrets.yaml.example). Validate and build with the
ESPHome CLI or Device Builder:

```sh
esphome config tflow-device.yaml
esphome compile tflow-device.yaml
```

For local development, the root [tflow.yaml](../tflow.yaml) keeps local component
and package paths. See [development](development.md#profile-packages) for the
checkout workflow.

These commands do not upload. For an agreed hardware trial, flash through the
board's **COM / USB-UART** port with the equipment disconnected. The separate
USB/OTG port and GPIO19/20 are reserved for the heater. Determine cable, power
paths and connection/shutdown procedure from that T.Flow's documentation; the
T.One procedure has not been qualified for T.Flow. Check power arrangements
before connecting simultaneous sources.

## Model and integrated ventilation

One component and [main package](../packages/tflow.yaml) support four
compile-time combinations. Set substitutions in your personal configuration:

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
for ranges, steps, modes and duration defaults. Target temperature controls and
command validation use **50–65 °C**, in 0.5 °C steps, for both models.

Set the duration **before** selecting Comfort or Vacation. Changing a duration
draft sends nothing and does not alter a command already submitted. Restarting
discards the drafts. The heater's unlimited-duration option is not available;
independent heater-display confirmation and acceptance of every finite duration
remain unvalidated; see the hardware evidence linked above. A matching mode cannot
confirm that the requested duration was applied. Boost's documented automatic
return to Auto is reflected when observed.

Commands require a healthy connection and recent readings. Only one request is
accepted at a time; wait for its result before submitting another. Controls show
an accepted request immediately, while the separate observed setpoint and mode
readings continue to show telemetry. Check **Last command result**: local
buffer drainage does not establish that the heater applied the setting.
On failure or timeout, controls return to valid observed values or become unknown.
Commands are never retried automatically, restored at startup or sent to initialize
a silent heater. For confirmation deadlines and error handling, see
[T.Flow transactions](architecture.md#tflow-transactions).

## Telemetry

The [entity catalogue](entities.md#experimental-tflow-readings) lists every reading,
its limits and its exposure in the main or optional developer package. Add
`tflow-developer.yaml` alongside the firmware reference as shown above for additional
raw diagnostics; it preserves model/VMC settings and requires no T.One developer
options.

Energy values are experimental and are not yet eligible for Home Assistant's
Energy dashboard. No costs, daily history or persistent correction are synthesized.
Raw fields with unqualified meanings should not be treated as physical measurements.

## Freshness and transport losses

Functional readings and controls follow the [native retention policy](architecture.md#availability-and-persistence).
After 60 seconds without a valid report or when USB loses trust, data availability
is revoked and pending commands are ended; uncertain local TX requires an explicit restart. Displayed states remain held;
new commands and confirmation require fresh data.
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
