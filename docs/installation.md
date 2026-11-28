# Installation and updates

For standard browser installation without Device Builder or CLI, see the
[Web installation guide](web-installation.md). The package instructions below
retain explicit permissions and optional advanced features.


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

1. In Device Builder, create a configuration using [air.yaml](../examples/air.yaml)
   or [aquaair.yaml](../examples/aquaair.yaml). AquaAIR is experimental.
2. Set `device_name`, `zone_count` (0–6), zone names and `pac_timezone` to match the PAC.
   Copy the complete example, including its local `wifi`, `api` and permission blocks.
3. Keep credentials in Device Builder's local `secrets.yaml`:

   ```yaml
   wifi_ssid: YOUR_WIFI
   wifi_password: YOUR_WIFI_PASSWORD
   api_encryption_key: YOUR_UNIQUE_BASE64_KEY
   ```

   Generate a unique API key with `openssl rand -base64 32` or Device Builder's
   standard key generator. Never share it or commit `secrets.yaml`.
4. Validate and install using Device Builder's **Install** action and its normal
   USB/UART flashing workflow. If using CLI:

   ```sh
   esphome config air.yaml
   esphome run air.yaml --device /dev/YOUR_USB_UART_PORT
   ```

5. Disconnect the computer when appropriate for the board's power design; connect
   the PAC to native OTG. Verify Wi-Fi/API discovery and `Last message` in Home
   Assistant. Add the ESPHome integration with the local encryption key.
6. Begin read-only. Check fresh room temperatures and settings before explicitly
   enabling `allow_writes: true` and installing the rebuilt firmware.

The `v0.1.0-rc.1` package reference requires the public release tag to exist. During
preparation, use the checkout-based [developer configurations](development.md)
or the isolated package validation harness. Never substitute a moving branch
in a published release example.

## Operation and permissions

The packages poll energy every 15 minutes. Technical reports are decoded when
received and requested with the five acquisition buttons; periodic technical
excursions are off. Some requests can enter 0x24 and need a temporary K1 write to
return. They are refused unless AIR, `allow_writes: true` and
`secondary_polling.allow_temporary_setpoint_return: true` are explicitly configured
and the remaining safety checks pass. Enabling that return permission alone does
not enable periodic technical polling. See [acquisition](automatic-acquisition.md).

`automatic_recovery` is a separate narrow page-recovery permission. Keeping it
false does not disable deliberate user acquisition, configured energy polling,
or permitted setting requests. `developer_mode` does not grant write permission.

## Updates and rollback

Change only the remote package's `@v…` reference, review the release notes, then
validate, compile and install over the network using Device Builder or:

```sh
esphome compile air.yaml
esphome upload air.yaml --device aldes-gateway.local
```

Each release package pins `external_components` to its own matching tag. Do not
independently override that source for a normal install. Keep the device name,
entity names, secrets and a copy of the previous local YAML. To roll back, restore
the old package tag and YAML, then compile and install that version. Rollback is
an explicit firmware operation, not an automatic settings replay. The package
uses ESPHome OTA encryption derived from the locally configured API key; retain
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
