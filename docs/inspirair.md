# Experimental InspirAIR Top (read-only)

This explicit `INSPIRAIR` / `TOP` profile is a candidate reader, with **no hardware validation**. USB role, enumeration, electrical compatibility and Modbus RTU over USB CDC are unverified. The gateway reuses the existing ESP32-S3 USB **device** transport and diagnostics; it does not implement a USB host. If the ventilation unit is also a USB device, this transport cannot communicate with it. There is no automatic profile detection or Web installer distribution.

The public [serial Modbus configuration](https://github.com/avilleret/esphome-aldes/blob/main/inspirair.yaml) supplies semantic reference only: it is not evidence that these registers or this framing work over USB. Automated protocol and transport tests do not establish hardware compatibility.

Share exploration and hardware trial results in the [InspirAIR discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/8).

## Local installation and configuration

Use ESPHome **2026.11.0** or newer and the project's ESP32-S3 DevKitC-1
N16R8 / ESP-IDF configuration (16 MB flash, 8 MB octal PSRAM). Installation uses
a local checkout, the root [inspirair.yaml](../inspirair.yaml) reference and the
reusable [main package](../packages/inspirair.yaml). There is no InspirAIR Web
Installer variant, provisioning/adoption entry point or stock OTA manifest.
Do not combine this profile with T.One, T.Flow or Discovery packages.

### Prepare the local configuration

Obtain a checkout containing the InspirAIR profile. For a reproducible v0.5.1
installation, use that tag **after it has been published**:

```sh
git clone --branch v0.5.1 https://github.com/guix77/esphome-aldes-usb-gateway.git
cd esphome-aldes-usb-gateway
```

Before publication, use the reviewed development checkout instead. Keep the
component and packages from the same revision; these instructions use local
files and do not depend on remote package resolution.

Create a personal `inspirair-device.yaml` at the checkout root, alongside
`components/` and `packages/`, with this complete configuration:

```yaml
substitutions:
  device_name: aldes-inspirair
  slave_address: '2'
  component_source:
    type: local
    path: components
packages:
  gateway: !include packages/inspirair.yaml
wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password
api:
  encryption:
    key: !secret api_encryption_key
esphome:
  build_path: build/inspirair-device
```

Choose a unique `device_name` if another gateway already uses this name. The
package explicitly selects `profile: INSPIRAIR` and `model: TOP`; it provides
readings and USB diagnostics only. Change `slave_address` only to match the
known device setting (1–247, default 2); broadcast address zero is prohibited.
Do not select this profile for other models.

Create or update private `secrets.yaml` beside your personal YAML, using
[secrets.yaml.example](../secrets.yaml.example) as the template. Preserve any
existing secrets and supply:

```yaml
wifi_ssid: "YOUR_WIFI_SSID"
wifi_password: "YOUR_WIFI_PASSWORD"
api_encryption_key: "YOUR_BASE64_API_KEY"
```

Generate a unique API encryption key for this gateway:

```sh
python3 -c 'import base64, secrets; print(base64.b64encode(secrets.token_bytes(32)).decode())'
```

Replace `YOUR_BASE64_API_KEY` with that result and keep the configuration,
credentials and key private. The package keeps DEBUG logging and UART0 with
`baud_rate: 0` for network logs. Do not enable USB CDC or USB Serial/JTAG logging:
the separate native USB/OTG port and GPIO19/20 are reserved for the ventilation
connection.

### Validate, build and flash with the CLI

With the ventilation unit disconnected, run from the checkout root:

```sh
esphome config inspirair-device.yaml
esphome compile inspirair-device.yaml
```

Correct validation or build errors before uploading. These commands do not
flash the board and do not establish hardware compatibility. Connect the board's
**COM / USB-UART** programming port, then upload using its actual serial port:

```sh
esphome upload inspirair-device.yaml --device /dev/YOUR_USB_UART_PORT
```

Keep the ventilation unit disconnected while programming. Determine cable,
power paths and the connection/shutdown procedure from that InspirAIR Top's
hardware documentation; the T.One procedure has not been qualified for InspirAIR.
Check power arrangements before connecting simultaneous sources. Follow the
[first hardware test](#first-hardware-test) before using the native USB/OTG port.

### Install with ESPHome Device Builder

1. On the host running Device Builder, place `components/` and `packages/` from
   the same checkout beside the device YAML. A checkout on the browser computer
   alone is insufficient if Device Builder runs on another host. Keep the local
   paths shown in the example, or adapt them to the server's directory layout.
2. Create a new device without installing the wizard's generated firmware. Open
   **Edit**, replace the generated YAML with the complete example above and save.
3. In the secrets editor, set `wifi_ssid`, `wifi_password` and a unique
   `api_encryption_key` as described above. Keep existing secrets for other devices.
4. Select **Validate**. Resolve any missing local paths or configuration errors
   before installing.
5. Leave the ventilation unit disconnected and connect the board through its
   **COM / USB-UART** port. Select **Install** and use the USB option available
   for your setup. If Device Builder cannot access the board, choose a manual
   download and flash the generated factory image from the computer connected
   to the board, following ESPHome's installation prompts.
6. Confirm the gateway joins Wi-Fi, then follow the
   [first hardware test](#first-hardware-test) for the ventilation connection.

### Home Assistant, logs and later updates

Once the gateway is on the network, add its discovered ESPHome integration in
Home Assistant, or add it manually using the gateway's IP address. Enter the
configured API encryption key when requested. Readings start unknown; there
are no ventilation controls. **USB mounted** only confirms a USB mount;
**Data available** means at least one field is fresh. Use the
[polling and failure behavior](#polling-and-failure-behavior) section to interpret
missing or stale values.

Collect DEBUG logs over the network, replacing the hostname with the gateway's
IP address if local name resolution is unavailable:

```sh
esphome logs inspirair-device.yaml --device aldes-inspirair.local
```

For later firmware changes, keep the local components and packages on the same
reviewed revision, validate and compile again. Upload through COM / USB-UART with
the ventilation unit disconnected, or use ESPHome OTA on the reachable gateway
(`esphome upload inspirair-device.yaml --device aldes-inspirair.local`). OTA
updates use your own compiled configuration; there is no stock InspirAIR update
channel. Reapply the first-test precautions before resuming a hardware trial.

Only exact FC03 reads of these address/count pairs can pass either the immediate or deferred USB TX guard:

| Address (hex) | Words | Entity / decoding |
| --- | --- | --- |
| 0420 | 1 | Operating level code: 0 vacation, 1 daily, 2 push button, 3 boost, 4 max speed |
| 0001 | 2 | Product SAP: two raw hex words in received order |
| 0008 | 2 | Board SAP: two raw hex words in received order |
| 000C | 1 | Software version: raw U16 |
| 015E | 1 | Inlet temperature: signed 16-bit × 0.01 °C |
| 015F | 1 | Extract air temperature: signed 16-bit × 0.01 °C |
| 015C | 1 | Bypass code: 0 undefined, 1 open, 2 intermediate, 3 closed |
| 0180 | 1 | Error code: raw U16 |

Identity word significance is unresolved: `ABCD 1234` preserves wire order and does not claim a combined SAP integer. Unknown enum values stay numeric. There is no generic `FFFF` sentinel rule (including for signed temperatures); assess unexpected values against hardware observations.

## Polling and failure behavior

Polling starts with `0420`, five seconds after setup, then waits at least five seconds between completed transactions. Only one request is outstanding. Response framing accepts fragmented and concatenated RTU frames and checks slave, FC03/exception function, byte count and CRC16. The response word count must match the outstanding read. Unsolicited/pre-delivery data cannot update entities. Each field expires individually after 120 seconds; `data_available` means at least one field is fresh, not a complete successful sweep. `report_age` measures the most recent accepted non-exception response.

Any CRC-valid Modbus exception skips that register until restart. This includes transient exceptions: the minimal profile makes no automatic retry (retry bound: zero). Delivery and response each have a three-second deadline. A timeout, failed delivery, USB generation change after polling starts, RX loss or continuity gap stops USB and polling, invalidates all observations and reports `halted_restart_required`. Restart the gateway explicitly to resume. Initial enumeration resets before the first request are allowed.

FC03 responses carry no register address or transaction identifier. A quiet delay alone cannot prove that a late response is gone. Consequently, the gateway never advances to another register after an ambiguous timeout, even if a matching late response arrives. USB stop cancels armed transfers; it does not navigate any device application pages. There are no writes, controls, persistence, T.One acknowledgements or recovery navigation.

## First hardware test

1. Confirm the exact Top model, connector pinout, power arrangement and USB roles from appropriate hardware documentation before connection. Do not assume a mechanically compatible cable establishes electrical compatibility. If both endpoints are devices, stop: USB host support is outside this profile.
2. Flash the local configuration through the board's normal programming connection. Collect DEBUG network logs from boot, including USB traces, with the ventilation unit initially disconnected. Record board type, firmware revision, model and slave address.
3. Connect only after the roles and connection are established. Watch enumeration and `usb_mounted`; a mount alone does not validate Modbus. The first application request at slave 2 must be `02 03 04 20 00 01 84 C3`. Check raw TX/RX logs and the locally displayed operating level before interpreting later fields.
4. If there is no response within the deadline, preserve the minimal timestamped TX/RX and USB diagnostic excerpt and stop the trial. Do not cycle slave addresses, invent framing or add registers. Restart explicitly only for a deliberate new trial after investigating the connection.
5. If `0420` succeeds, observe one slow sweep. Compare the level, temperatures and bypass with the unit's own display. Preserve exceptions and raw identity words without guessing their order. The board SAP read at slave 2 is `02 03 00 08 00 02 45 FA`.
6. Check a deliberate disconnect during polling: observations must become unavailable and polling must halt until restart. Record actual hardware results separately from automated tests. Remove any sensitive identifiers from shared excerpts while retaining timing and protocol bytes needed to reproduce the observation.

The synthetic unit-test response `02 03 02 00 01 3D 84` and exception `02 83 02 30 F1` are test vectors, not hardware captures.
