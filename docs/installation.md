# Installation and updates

Choose the path that fits your device:

1. [Web installation](#web-installation): install the standard firmware from a browser.
2. [Adoption into ESPHome](#adoption-into-esphome): take ownership of an installed Web device in ESPHome Device Builder.
3. [ESPHome packages installation](#esphome-packages-installation): create your own ESPHome configuration for a new device.

The reference hardware is an ESP32-S3 DevKitC-1 with a WROOM-1 N16R8 module and
a USB data cable. Check the
[compatibility limits](../README.md#hardware-and-compatibility) and [USB and power precautions](troubleshooting.md#usb-connections-and-power)
before connecting it. T.One AquaAIR is experimental; cooling and zones K4–K6
have not received the same hardware validation as the reference AIR installation.

For a **new installation**, flash through the board's **COM / USB-UART** port
with the PAC disconnected. For the first connection to a T.One AIR or AquaAIR,
**switch off the PAC's
electrical supply and wait five minutes**. Disconnect the board from the computer,
connect its USB/OTG port to the PAC while the PAC remains powered off, then restore
PAC power. Wait for fresh readings before issuing commands. This is currently the
only known procedure that ensures a correct initial state of the PAC's USB host.
Adopting an already connected gateway does not require this procedure: leave the
PAC powered on and the gateway connected for adoption and network updates. Do not
combine power supplies without checking the wiring.

## Web installation

The Web installer provides standard AIR and AquaAIR firmware for 0–6 configured
thermostats. It does not automatically detect the model or the number of zones.
You need Chrome or Edge on a computer and Home Assistant **2026.11 or newer**;
ESPHome Device Builder and the command line are not required.

1. Leave the PAC disconnected and connect the board's **COM / USB-UART** port to
   the computer.
2. Open the [Web installer](https://guix77.github.io/esphome-aldes-usb-gateway/),
   select your model and configured thermostat count, and install the firmware.
   Select zero only if you do not want zone entities.
3. Enter your Wi-Fi credentials when prompted.
4. Add the discovered ESPHome device in Home Assistant and let it provision the
   individual API encryption key. Pair on a trusted local network: the first key
   exchange protects against passive observation, not an active network attacker.
5. Connect the board to the PAC using the five-minute procedure above. In Home
   Assistant, open **Settings → Devices & services → ESPHome**, select the gateway
   and check its diagnostic entities. **USB mounted** should indicate a connection
   and **Data available** should indicate that data is being received. Check that
   zone temperatures and other readings are fresh before using controls. If either
   diagnostic remains off, see the [hardware guide](troubleshooting.md).

The initial provisioning window lasts ten minutes; reset an unprovisioned board to
reopen it. The device name includes a MAC suffix, allowing several gateways on
the same network. Set Home Assistant's timezone to match the PAC's local clock.
The Web firmware receives timezone rules from Home Assistant; it does not set the
PAC clock. After changing the Home Assistant timezone, reload the ESPHome integration
to send the new rules.

### Web firmware updates and recovery

Install offered updates with the **Firmware update** entity in Home Assistant.
Updates are initiated by the user and retain the selected model, zone count, Wi-Fi
and API credentials.

The updater does **not** check whether a PAC command, acquisition or K1 restoration
is in progress. Start an update when no such operation is underway: a restart can
leave its result uncertain. If interrupted, check the PAC's actual settings before
making another request.

To change model or zone count, reinstall the appropriate Web variant. An erase or
factory reset clears device credentials and may remove recovery data; do not erase
while an operation is unresolved. Home Assistant stores its key separately: back
up Home Assistant and retain the device's key if moving it to another installation.
If the key is lost while the device still holds it, recovery requires the known key
or a safe serial reinstallation. See the [power and troubleshooting guide](troubleshooting.md).

Browser flashing, initial provisioning and Web OTA still require hardware
qualification; the available software checks do not establish that these steps
have succeeded on a board. See the [validation record](../research/validation/validation.md).

## Adoption into ESPHome

Adoption lets you manage an existing Web-installed gateway in ESPHome Device
Builder and customize its configuration. The running firmware advertises the
matching model-and-zone YAML from [firmware/](../firmware/). Adoption creates a
configuration; it does not itself replace the running firmware.

1. Make sure the gateway is online and available to ESPHome Device Builder.
2. In Device Builder, choose **Adopt** or **Take control** on the discovered
   gateway. Home Assistant and its Device Builder app can transfer the existing
   API key automatically. Review the generated YAML and confirm it contains the
   existing key before installing; encrypted OTA needs the key already on the
   gateway. If the key is not available in the generated configuration, follow
   the recovery steps below.
3. Review the generated YAML and its referenced model-and-zone variant. Keep the
   device identity and API key when migrating, and make any desired changes in the
   adopted configuration. See the [configuration reference](configuration.md).
4. Validate and install the configuration from Device Builder. The first installed
   adopted build replaces the running Web firmware; serial installation is an
   alternative if network installation is unavailable.

### Find the existing API key

If Home Assistant generated the key but Device Builder did not receive it, an
administrator with file access can retrieve it from Home Assistant's configuration
directory. This is a fallback for Home Assistant 2026.11; it is not an ordinary
device settings screen:

1. In Home Assistant, open the gateway's device page under **Settings → Devices &
   services → ESPHome** and note its Wi-Fi MAC address from the device information.
2. Using an administrator file editor or terminal with access to hidden files, open
   `/config/.storage/esphome.encryption_keys` in Home Assistant's configuration
   directory. Do not modify the file.
3. Under `data` → `keys`, find the entry for that MAC address and copy its value.
   Enter that key in the adopted YAML under `api: encryption: key:`, or put it in
   the Device Builder secrets file and reference it with `!secret`.
4. Keep the key private. If the MAC address has no entry, the key may have been
   supplied separately; check the original configuration or its secrets. Do not
   install a newly generated key over OTA as though it were the existing one.

The storage location and automatic handoff follow the [Home Assistant 2026.11
source](https://github.com/home-assistant/core/blob/2026.11.0/homeassistant/components/esphome/encryption_key_storage.py)
and the [Device Builder adoption behavior](https://github.com/esphome/device-builder/blob/main/docs/ARCHITECTURE.md#ha-encryption-key-handoff).

Until that first installation, the original firmware keeps offering its stock
**Firmware update** entity. The generated adopted configuration omits that entity,
so installing it transfers responsibility for future builds and updates to you.
Update the referenced variant to the desired released tag, review its release
notes and install the compiled configuration through Device Builder or native OTA.
If changing the API key, update the Home Assistant connection accordingly. To
return to stock firmware, reinstall the chosen Web variant and recheck provisioning.

Adoption YAML has automated configuration checks for all fourteen variants, but
adoption and native OTA have not yet been qualified on hardware. See the
[validation record](../research/validation/validation.md).

<a id="versioned-esphome-packages"></a>
## ESPHome packages installation

For a new device managed by ESPHome, start from the model-and-zone reference in
[firmware/](../firmware/): `aldes-tone-air-0.yaml` through `-6.yaml`, or the
corresponding `aldes-tone-aquaair` files. These references use the distribution
package that also supplies Web provisioning and the adoption import URL. They are
not the local development YAML files at the repository root. Discovery has a
separate [configuration and guide](discovery.md).

For example, the following personal configuration includes the three-zone AIR
reference and supplies its own credentials. The non-empty `name` substitution
selects the personal-configuration policy: stock firmware update offers are
omitted and you manage builds in your own YAML.

```yaml
substitutions:
  name: aldes-tone-air-3
  zone_1_name: Living room
packages:
  gateway: github://guix77/esphome-aldes-usb-gateway/firmware/aldes-tone-air-3.yaml@v0.1.0
esphome:
  friendly_name: Aldes T.One AIR
  name_add_mac_suffix: true
wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password
api:
  encryption:
    key: !secret api_encryption_key
provisioning: !remove
improv_serial: !remove
```

Choose the AquaAIR reference for AquaAIR and the suffix matching the number of
configured thermostats, from 0 to 6. Like the Web firmware, these references take
the timezone from Home Assistant. Copy [secrets.yaml.example](../secrets.yaml.example) beside your device
configuration as `secrets.yaml`, replace its placeholders with your Wi-Fi
credentials and a unique API encryption key, and keep it private. See
[configuration](configuration.md) for names, external temperature sensors,
package overrides and optional developer tools.

For example, generate a key with Python and put the output in `api_encryption_key`:

```sh
python3 -c 'import base64, secrets; print(base64.b64encode(secrets.token_bytes(32)).decode())'
```

The example removes the Web provisioning window because this configuration already
supplies Wi-Fi and API credentials. It pins the published `v0.1.0` tag.

### Create and install with Device Builder

1. Open ESPHome Device Builder. Create a new device, choose a unique name and
   finish the initial wizard without installing its generated firmware.
2. Open **Edit** on the new device. Replace the generated YAML with the example
   above, then select the model-and-zone reference for your installation. Change
   `name` to a unique device name and set `device_name` as well if you want a
   different network name. Save the configuration.
3. Open the Device Builder secrets editor and add `wifi_ssid`, `wifi_password`
   and `api_encryption_key`. Use a unique key for this device and keep it private;
   do not publish your secrets file. Save it, then return to the device editor.
4. Use **Validate** to check the YAML and resolve the referenced package. Correct
   any reported errors before installing.
5. Leave the PAC disconnected and connect the board's COM / USB-UART port. Select
   **Install** and choose the USB option available for your setup. If Device
   Builder runs on another host without access to the board, choose a manual
   download, download the factory image and use ESPHome Web on the computer
   connected to the board. Follow the prompts to flash it.
6. Connect the PAC using the five-minute procedure above. In Home Assistant, add
   the discovered ESPHome device using the configured API key. Check **USB mounted**,
   **Data available** and fresh zone readings before using controls, as in the
   [Web installation](#web-installation) checks.

With the CLI, put `my-device.yaml` and `secrets.yaml` in the same directory and
use the actual serial port:

```sh
esphome config my-device.yaml
esphome run my-device.yaml --device /dev/YOUR_USB_UART_PORT
```

After flashing, follow the same connection and Home Assistant checks. The component
and packages require ESPHome **2026.11.0 or newer**; the project reference builds
use 2026.11.0. The example has passed configuration validation against the public
`v0.1.0` tag; this does not establish a successful hardware installation.

### Package updates

Your YAML is the source of truth. Read the release notes, update the firmware
reference and any additional project packages to the same published tag.
Validate, compile and install your configuration with Device Builder, or use:

```sh
esphome config my-device.yaml
esphome compile my-device.yaml
esphome upload my-device.yaml --device DEVICE_IP
```

The personal configuration above uses native ESPHome OTA and does not supply the
Web firmware's managed **Firmware update** entity. As with Web updates, do not restart the gateway
during a command, acquisition or unresolved restoration. OTA does not require the
initial PAC shutdown procedure.
