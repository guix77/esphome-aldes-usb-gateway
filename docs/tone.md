# T.One AIR and AquaAIR

T.One AIR and AquaAIR support zone temperatures and controls for 1–6 thermostats,
global operating modes and energy readings. AquaAIR also exposes domestic hot
water controls. Both models are available through the Web Installer and ESPHome
packages. Use the ESP32-S3 DevKitC-1 WROOM-1 N16R8 reference hardware and a USB
data cable; see [compatibility](../README.md#hardware-and-compatibility).

## Installation

In the [Web Installer](https://guix77.github.io/esphome-aldes-usb-gateway/), select
**T.One AIR** or **T.One AquaAIR** and the number of configured thermostats.
Model and zone selection are manual. Install through the board's **COM / USB-UART**
port with the PAC disconnected, configure Wi-Fi and add the discovered ESPHome
device in Home Assistant. Follow the [installation instructions](installation.md)
for provisioning and encryption.

For the first PAC connection, follow the
[USB and power procedure](troubleshooting.md#usb-connections-and-power): switch
off the PAC's electrical supply and wait five minutes, disconnect the computer,
connect the board's **USB / OTG** port to the PAC while it is still off, then
restore PAC power. Check the PAC clock after restarting it.

To manage your own configuration, [adopt the Web-installed gateway](installation.md#adoption-into-esphome)
or start with the matching [ESPHome package reference](installation.md#esphome-packages-installation).
Choose the reference for your actual model and thermostat count; see
[configuration](configuration.md) for room names and external temperature sensors.

## First checks in Home Assistant

Open **Settings → Devices & services → ESPHome**. The gateway device contains
connectivity and command diagnostics; the separate Aldes equipment device contains
the thermostats, operating modes and measurements.

Before using controls, wait for fresh zone temperatures and check **USB mounted**,
**Data available** and **Last message** on the gateway. A mounted USB connection
alone does not establish that the PAC is sending data or ready for commands.
For Web firmware, Home Assistant's timezone must match the PAC's local clock;
the gateway does not set that clock automatically.

## Everyday controls

Choose **Global air mode** for the installation before adjusting individual rooms.
Select a heating or cooling mode supported by your equipment, then set each
zone's target in **1 °C steps**. Global mode changes affect all rooms. Turning
one zone **Off** stops that zone independently; to restart it, choose the matching
Heat or Cool mode or supply a temperature. See
[zone controls](usage.md#zones-and-global-air-mode) for reactivation rules.

On AquaAIR, **DHW mode** selects Off, On or Boost. **DHW level** shows the
heater's five-level gauge, not an exact water temperature or volume. DHW
setpoint, anti-legionella, all-electric mode and anode maintenance/reset are not
exposed. See [hot water controls](usage.md#domestic-hot-water-on-aquaair).

After a change, check **Last message**. Controls can display an accepted request
before the PAC confirms it, and requests may wait while another command finishes.
If delivery is uncertain, check the physical thermostat or PAC interface before
requesting another change. See [command results](usage.md#check-the-result-of-a-command).

For [energy and costs](usage.md#energy-and-costs) and
[vacation dates](usage.md#vacation-dates-and-device-clock), follow the usage
reference. The [entity catalogue](entities.md) lists available readings and
feature-specific limits. Technical acquisitions and protocol-research tools are
optional developer features; see [technical readings and actions](usage.md#technical-readings-and-actions)
before enabling them.

## Updates and troubleshooting

Use the gateway's **Firmware update** entity for stock Web firmware, or ESPHome
Device Builder for an adopted or personal configuration. Wait for commands,
acquisitions and any K1 restoration to finish before updating. Network updates
leave the PAC powered on and the gateway connected; see
[updates and recovery](installation.md#web-firmware-updates-and-recovery).

Readings can retain their last valid values during communication loss; a visible
value does not guarantee fresh data. If controls are unavailable or readings stop
changing, start with the [device-status checks](troubleshooting.md#start-with-the-device-status)
and the gateway's **Last message**.
