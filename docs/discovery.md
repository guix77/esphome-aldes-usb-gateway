# Discovery: observe USB communication

Share exploration results in the [Discovery discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/5).

Discovery helps contributors collect USB traffic from Aldes equipment for which
the project has no qualified T.One mapping or dedicated reader. It emulates the
existing Connect Box USB device personality and records what the equipment sends.
It does not provide equipment controls, identify the model automatically or
establish compatibility with InspirAIR or another Aldes family. T.Flow has a
separate experimental [telemetry and controls profile](tflow.md), with limited positive
community hardware feedback using a local CDC fix. Universal compatibility and
hardware validation of the integrated patch remain unestablished.

On the reference T.One AIR installation, the owner reports that Discovery was
tested on hardware: frames were received regularly and the diagnostics worked.
This observation does not qualify every feature or installation. Discovery and
its transmission restrictions also have software tests; enumeration and capture
on other equipment, including T.Flow, remain to be qualified on hardware. A device
that expects an application handshake may remain silent.

## What Discovery does and does not send

The Discovery profile does **not** send T.One application commands, ACKs, Pong,
settings or acquisition requests. This prohibition is enforced by the USB
transport, including after a USB restart. Discovery does not load or clear T.One
recovery and restoration journals.

It does answer standard USB enumeration and CDC control requests: the equipment
is the USB host and Discovery is an emulated USB device. It is not an electrical
tap between the equipment and an existing Connect Box, and it does not capture
all traffic that such a tap could see. Do not combine Discovery with a T.One model
or developer package.

## Install Discovery

You need the recommended ESP32-S3 DevKitC-1 WROOM-1 N16R8, a USB data cable,
ESPHome **2026.11.0 or newer** and access to your Wi-Fi network. Discovery is not
offered by this project's Web installer. It has a separate
[public configuration](../firmware/aldes-discovery.yaml) which includes the
version-pinned Discovery package; the root `aldes-discovery.yaml` is for project
development and uses local sources.

1. Create a personal device configuration in ESPHome Device Builder, or use the
   CLI. Copy the contents of [firmware/aldes-discovery.yaml](../firmware/aldes-discovery.yaml)
   to your device YAML. Give `device_name` a unique value if you use more than one
   ESPHome device with that name.
2. Provide `wifi_ssid`, `wifi_password` and a unique `api_encryption_key` in the
   ESPHome secrets file beside the device YAML. The [example secrets file](../secrets.yaml.example)
   shows the names; the [installation guide](installation.md#esphome-packages-installation)
   explains creating a key and using Device Builder. Keep these values private.
3. Validate the configuration. The reference pins `v0.4.3`; its package
   and component need the matching published tag and network access to resolve.
   The package configures DEBUG logging and the `DISCOVERY` profile; do not disable
   that logging or add T.One-only options.
4. With the equipment disconnected, flash the board through its **COM / USB-UART**
   port. Device Builder can install directly when its host has serial access, or
   produce a factory image for flashing from the computer attached to the board.
   For CLI use, replace the filename and port below:

   ```sh
   esphome config my-discovery.yaml
   esphome run my-discovery.yaml --device /dev/YOUR_USB_UART_PORT
   ```

5. Check that the board connects to Wi-Fi and that you can read its ESPHome logs.
   The separate native **USB / OTG** port is reserved for the equipment, not the
   serial console. Do not connect the computer and equipment as simultaneous
   power sources without checking the wiring and power paths.
6. Connect the board's USB/OTG port to the equipment's USB host using a data cable
   and an appropriate power arrangement. Follow the equipment's own connection and
   shutdown instructions. For **T.One AIR and AquaAIR**, use the five-minute PAC
   shutdown and connection procedure in the [installation guide](installation.md).
   Other equipment has not been qualified; do not assume the T.One procedure
   establishes compatibility or that it applies unchanged to other products.

Home Assistant is optional for collecting logs. If added there, the profile
provides native USB status and counters; it does not create PAC controls.

## Collect and export a capture

Connect a log collector before the event you want to observe when possible. Keep
the configuration and its secrets available to the collector.

In **ESPHome Device Builder**, find the Discovery device and select **Logs**.
Choose the wireless connection to follow the gateway over the network. The USB
serial option requires access to the board's COM / USB-UART port and a suitable
power arrangement. Start viewing before the event, then copy and save the complete
log output to a private text file; check for disconnected sessions or truncated
output. Device Builder's logs are available without installing the CLI on your
computer.

Alternatively, with ESPHome CLI, replace the YAML filename and gateway address
with your own:

```sh
esphome logs my-discovery.yaml --device GATEWAY_IP > capture-private.log
```

Keep the raw log private: it can contain network information and unidentified
device data. Record the equipment model and firmware, cable and power arrangement,
initial state, timestamps, what was connected or changed, and any collection gaps.
Stop the collector normally when the observation is complete.

### Optional device web server

The public Discovery reference does **not** enable an HTTP web server. If you want
to view diagnostics and logs in a browser directly on the gateway, add the ESPHome
web server to your personal Discovery YAML, validate it and install the new
firmware. For example:

```yaml
web_server:
  port: 80
  auth:
    type: digest
    username: !secret web_username
    password: !secret web_password
```

Add both secrets to the same secrets file, then open `http://GATEWAY_IP/` on your
local network and sign in. The server can display entity states and live logs;
its `/events` stream also contains log events. It does not create an archive or
replace a log collector. Keep access restricted to a trusted network: HTTP does not
encrypt the traffic. The optional server does not change
Discovery's application-TX prohibition. See the [ESPHome web server reference](https://esphome.io/components/web_server/).

Browser or web-server output may be formatted or buffered differently from CLI
logs. Preserve the full text and verify that the extractor recognizes its capture
records; if it reports no or malformed records, keep the original and collect a
complete Device Builder or CLI log instead. Review all copies before sharing.

The [extractor](../scripts/extract-discovery.py) needs Python 3 and the project
checkout or a copy of that script. From the repository root, for example:

```sh
python3 scripts/extract-discovery.py capture-private.log > capture.jsonl
```

Use the actual private log path if it is elsewhere. The extractor reads the entire
input before writing output and fails on malformed or truncated capture records.
It selects Discovery records and drops unrelated log lines; it does **not** redact
unknown payload fields or certify anonymity. Review the JSONL and any photos
before sharing. Remove credentials, network addresses, identifiers and other
private information, and preserve the original privately. Follow the
[research evidence and redaction guide](../research/reports/README.md#reproduce-and-contribute-evidence)
and explain any transformations. Never publish your secrets file or unreviewed log.

## Check the capture

If the profile is added to Home Assistant, its device page includes:

| Entity | Meaning |
|---|---|
| **USB mounted** | Whether the emulated device is currently mounted by the host. |
| **USB capture status** | `waiting_for_host`, `capturing`, `capture_loss` or `stopped`. |
| **USB RX packets** | Successfully received bulk OUT packets, including zero-length packets. |
| **USB errors**, **USB queue overflows**, **Dropped USB diagnostic traces** | Reported receive/rearm errors, event queue losses and trace losses. |
| USB bus resets | Bus-reset events observed by the USB driver. |

`capturing` indicates a mounted connection without reported transport loss; it
does not guarantee complete logs or prove that application payloads were received.
If no packets arrive, check mount state, cable, ports and power, then record what
was observed. An unknown device may not enumerate or may require a handshake.
Do not send guessed T.One commands to force traffic; Discovery has no application
transmission path.

Check for `CAPTURE_LOSS`, counter increases, logger buffer drops and gaps or
disconnects in the collector. The 16 kB boot-log buffer is bounded and replayed
after a log client connects; replay can repeat records and capturing into that
buffer stops at its first replay. The 32-entry receive queue and separate 64-entry
trace queue are also bounded. Loss counters do not cover every possible logger or
collector loss. No packet archive is periodically written to device flash.

## Record format and limits

`CAPTURE` records contain a sequence number, `t_ms` in milliseconds since boot,
USB generation, event kind, length and exact hexadecimal bytes. Kinds are 0 for
a received packet, 1 for reset, 2 for TX completion, 3 for TX failure and 4 for
RX error. Packet boundaries, short packets, zero-length packets and queued
old-generation observations are preserved. Discovery does not apply T.One frame
validation or interpret the payload.

The JSONL extractor keeps these fields and adds source-line and replay indicators;
it also exports USB trace, loss and boot-replay summaries. Replayed records can be
duplicates and are not automatically deduplicated. `t_ms` wraps after about 49.7
days and resets on reboot; it is not UTC, and the log display time may be later
than reception. Preserve sequence, generation and context when comparing records.

Capture covers successful bulk OUT transfers delivered to the driver and selected
control/lifecycle diagnostics. It does not capture every host poll, electrical
ACK/NAK, USB-level CRC error or every control-transfer payload. Absence from the
log is not proof that no electrical activity occurred. For the technical
implementation and tests, see [architecture](architecture.md) and
[development](development.md); for observations and evidence limits, see
[research](../research/README.md).
