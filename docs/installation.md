# YAML installation and updates

For the normal installation, use the [Web installer](web-installation.md).
YAML installation allows custom zone names, external temperature sensors and
additional experimental features. It uses ESPHome **2026.11.0**.

## Hardware and first installation

Use the [reference board and USB topology](compatibility.md). Flash through
**USB/UART**, with the PAC disconnected; native **USB/OTG** is reserved for the
PAC. Follow the [hardware procedure](hardware-validation.md).

<a id="versioned-esphome-packages"></a>
## Versioned packages

Keep one configuration per device. For example:

```yaml
substitutions:
  device_name: aldes-tone-air-3
  zone_count: "3"
  zone_1_name: Living room
  pac_timezone: Europe/Paris
packages:
  gateway: github://guix77/esphome-aldes-usb-gateway/packages/aldes-tone-air.yaml@v0.1.0
esphome:
  friendly_name: Aldes T.One AIR
  name_add_mac_suffix: true
wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password
api:
  encryption:
    key: !secret api_encryption_key
```

Use `aldes-tone-aquaair.yaml` for AquaAIR. Copy
[secrets.yaml.example](../secrets.yaml.example) beside your configuration as
`secrets.yaml`, fill it in and keep it private. Packages default to three zones;
`zone_count` accepts 0–6. See [configuration](configuration.md) for overrides.
Packages can also be copied into a YAML file using normal ESPHome configuration.

Validate and install using Device Builder or the CLI:

```sh
esphome config my-device.yaml
esphome run my-device.yaml --device /dev/YOUR_USB_UART_PORT
```

After flashing, for **T.One AIR and AquaAIR**:

1. **Switch off the PAC’s electrical supply and wait 5 minutes.**
2. Disconnect the ESP32-S3 from the computer and, while the PAC remains powered
   off, connect native **USB/OTG** to the PAC’s USB port.
3. **Restore power to the PAC**, wait for communication and check fresh readings.
4. Add the ESPHome integration to Home Assistant with your encryption key.

This is currently the only known procedure that ensures a correct initial state
of the PAC’s USB host. See the [USB investigations](../research/topics/usb-enumeration/README.md) for the
observations and unresolved host/device startup behaviour.

**Subsequent updates can be installed normally over OTA**, with the PAC powered
on and the ESP32-S3 still connected. The five-minute shutdown and connection
procedure is not needed for those updates. For CLI updates:

```sh
esphome compile my-device.yaml
esphome upload my-device.yaml --device DEVICE_IP
esphome logs my-device.yaml --device DEVICE_IP
```

## Standard behaviour and developer tools

Web and YAML installations expose the same standard Aldes entities: current
report **0x21**, energy/cost **0x26**, and basic operational diagnostics.
Energy acquisition runs every 15 minutes. No 0x20/0x22/0x23/0x24 entities or
acquisition buttons are created in standard mode, even disabled.

Add the developer package at the same version to expose technical reports,
manual acquisitions, protocol tools and detailed diagnostics:

```yaml
packages:
  gateway: github://guix77/esphome-aldes-usb-gateway/packages/aldes-tone-air.yaml@v0.1.0
  developer: github://guix77/esphome-aldes-usb-gateway/packages/developer.yaml@v0.1.0
```

It enables developer mode and DEBUG/raw logging. Periodic technical acquisition
remains off; manual acquisitions can require a guarded temporary K1 change and
restoration. AquaAIR automatic temporary return is not supported. See
[development](development.md), [acquisition](automatic-acquisition.md) and the
[entity catalogue](entities.md).

## Web firmware adoption and updates

The fourteen public model/zone configurations in [firmware/](../firmware) are
used for both precompiled Web firmware and Device Builder adoption. They add
provisioning and published firmware updates through `packages/distribution.yaml`.
Once a personalised adopted firmware is installed, stock firmware update offers
are removed. Adoption alone does not replace the running firmware.

For your own YAML with model packages, update the package/component references
at the same tag and compile/install your configuration. Review release notes.

## Local repository development

Use the tracked six-zone root YAML models and ignored personal `*.local.yaml`
overrides. See the [local Docker workflow](development.md#local-esphome-cli-with-docker).
Discovery has its own [passive configuration](discovery.md) and is not offered
by the Web installer.
