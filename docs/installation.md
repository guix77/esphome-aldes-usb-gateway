# Installation and updates

For standard browser installation without Device Builder or CLI, see the
[Web installation guide](web-installation.md). The advanced methods below retain explicit permissions and optional features.


Use ESPHome Device Builder or ESPHome CLI **2026.11.0**, the reference version
used by CI. No custom Docker setup is required. Install ESPHome using its
[official guide](https://esphome.io/guides/installing_esphome/).

For equipment without a qualified T.One mapping, advanced users can select the
[passive Discovery profile](discovery.md) instead. It has no PAC control or model
support claim. Keep a single YAML and choose one profile per device.

## Hardware and first install

Use the [reference N16R8 board and USB topology](compatibility.md). Identify the
board's two connectors before flashing: **USB/UART** connects to the computer;
**native USB/OTG** connects to the PAC after installation. The component owns the
native USB peripheral, so it cannot also supply a USB console, USB host component
or native USB Improv interface. Do not flash through the PAC's USB connection.
Use a data cable and verify the board's power arrangement; see the
[hardware procedure](hardware-validation.md). Disconnect the PAC while performing
the initial installation. No soldering is needed with suitable exposed connectors.

## Choose an advanced configuration

Both methods use the same ESPHome component and offer advanced options. Choose
one configuration per device; neither uses the Web installer's managed updates.

### Versioned ESPHome packages

Use a small personal YAML that imports a package pinned to a release. This is the
simpler option for most custom installations; update the version reference when
you choose to upgrade.

1. Start from [AIR](../examples/air.yaml), [AquaAIR](../examples/aquaair.yaml),
   or the passive [Discovery](../examples/discovery.yaml) example. AquaAIR is
   experimental; Discovery observes traffic and does not control equipment.
2. Set the device name and, for T.One, the zone count and names and PAC timezone.
   Keep the example's Wi-Fi, API and permission blocks in your local YAML.

The `v0.1.0` package reference requires the public release tag to exist. During
preparation, use the complete checkout configurations below or the isolated package
validation harness. Do not replace a release reference with a moving branch.

### Complete YAML configurations

Use an expanded configuration when you want direct control of the component and
entity definitions, or are working from a local checkout. The examples load the
component from `../components`, so keep that relative path valid.

1. Clone the repository and start from [AIR](../examples/full-air.yaml),
   [AquaAIR](../examples/full.yaml), or [Discovery](../examples/discovery-full.yaml).
   The [developer AIR](../examples/developer-air.yaml) and
   [developer AquaAIR](../examples/developer.yaml) examples include developer tools.
2. Edit the device name, model, zones, timezone and entities as appropriate. Keep
   the configuration alongside the checkout or update its local component path.

### Install either configuration

1. Copy [the secrets example](../examples/secrets.yaml.example) to `secrets.yaml`
   alongside your configuration and set your Wi-Fi credentials and a unique API
   encryption key. Generate the key with `openssl rand -base64 32` or Device
   Builder's key generator. Never share or commit `secrets.yaml`.
2. Validate and install using Device Builder's **Install** action and its normal
   USB/UART flashing workflow. With the CLI, use the path to your selected YAML:

   ```sh
   esphome config examples/air.yaml
   esphome run examples/air.yaml --device /dev/YOUR_USB_UART_PORT
   ```

3. Disconnect the computer when appropriate for the board's power design; connect
   the PAC to native OTG. Verify Wi-Fi/API discovery and `Last message` in Home
   Assistant. Add the ESPHome integration with the local encryption key.
4. For T.One, begin read-only. Check fresh room temperatures and settings before
   explicitly enabling `allow_writes: true` and installing the rebuilt firmware.

## Operation and permissions

The packages poll energy every 15 minutes. Technical reports are decoded when
received and requested with the five acquisition buttons; periodic technical
excursions are off. Some requests can enter 0x24 and need a temporary K1 write to
return. They are refused unless AIR, `allow_writes: true` and
`secondary_polling.allow_temporary_setpoint_return: true` are explicitly configured
and the remaining safety checks pass. Enabling that return permission alone does
not enable periodic technical polling. See [acquisition](automatic-acquisition.md).

`automatic_recovery` defaults to true and permits bounded page recovery. The developer
package exposes a runtime switch; its state resets to the configured value on reboot. Setting it
to false does not disable deliberate user acquisition, configured energy polling,
or permitted setting requests. `developer_mode` does not grant write permission.

## Updates and rollback

For versioned packages, change the remote package's `@v…` reference and review
the release notes. For complete YAML configurations, review component changes and
update the checkout and your local YAML deliberately. Then validate, compile and
install over the network using Device Builder or:

```sh
esphome compile air.yaml
esphome upload air.yaml --device aldes-gateway.local
```

For the package method, each release package pins `external_components` to its own matching tag. Do not
independently override that source for a normal install. Keep the device name,
entity names, secrets and a copy of the previous local YAML. To roll back, restore
the previous component version or package tag and YAML, then compile and install that version. Rollback is
an explicit firmware operation, not an automatic settings replay. The reference configurations
use ESPHome OTA encryption derived from the locally configured API key; retain
that key for future updates. Standard precompiled variants use the separate [Web distribution](web-installation.md); the package procedure above builds your personal configuration.

For updates while the PAC is connected, first use **Resume normal operation**,
wait for a fresh normal 0x21 and no pending command/restoration, then update.
An OTA restart does not make a pending PAC transaction safe or reversible.

## Troubleshooting

| Symptom | Check |
|---|---|
| No USB reports | Native OTG connector, data cable, compatible PAC host, board power; UART is for flashing |
| No Home Assistant device | Wi-Fi reachability, ESPHome integration, unique API key and network logs |
| Writes unavailable | `allow_writes`, active/fresh 0x21, USB state, applicable limits, pending transaction and `Last message` |
| Technical request refused | AIR model, configured active K1, known mode, return permission and healthy persistence |
| Technical temperatures unavailable | Expected outside active/fresh 0x24; last energy totals are retained differently |
| Ambiguous command result | Read the IHM and fresh observed state before another request; never assume USB receipt equals application success |
| Diagnostics missing | Entity configured? Developer gate? HA disabled entity registry? See the catalogue and migration notes |

Do not repeatedly reset the PAC or replay uncertain commands to force a report.
Capture anonymized evidence for a reproducible [technical issue](../CONTRIBUTING.md).
