# Discovery: passive USB exploration

Discovery is a v0.1.0 observation tool for equipment that can communicate with the
existing emulated Connect Box USB device personality. It does not implement or
claim control compatibility with T.Flow, InspirAIR or other Aldes families.
Enumeration and spontaneous payloads on those devices remain to be verified.

## Install one profile per device

Use the [public Discovery configuration](../firmware/aldes-discovery.yaml), or
the local-checkout configuration at the repository root. Keep one local YAML,
local Wi-Fi credentials and a unique API encryption key, as in the
[installation guide](installation.md). The reference target is the same ESP32-S3
N16R8 / ESP-IDF / ESPHome 2026.11.0 platform. The package and component both pin
v0.1.0; the public tag must exist for remote installation.

Discovery selects `aldes_usb.profile: DISCOVERY`. Normal AIR/AquaAIR configurations
use `TONE` by default and do not need a new option. Do not combine model and
Discovery packages. There is no model selection, zone configuration, PAC command,
ACK, Pong, acquisition, developer-mode switch or write permission in this schema.
Even false/empty T.One options are rejected. DEBUG logging is required. Detailed
USB/SETUP/IRQ/EP0 tracing is enabled before USB installation; its existing safety
caps remain. AIR/AquaAIR instrumentation and write guards remain separate.

The native USB connector is owned by the component and connects to the equipment's
USB host. It cannot simultaneously provide a USB console. Use the distinct UART
connector for initial flashing, then network logs/OTA. No flash or device trial
was performed during the software preparation; consult the compatibility matrix.

## What strict application passivity means

The Discovery adapter consumes transport events without instantiating the T.One
session, framer, acquisition controller or NVS restoration logic. It neither reads
nor clears a previous T.One restoration journal. The transport rejects application
TX both at admission and at deferred submission. The compile-time Discovery flag
wins even if a conflicting TX authorization define is present; stopping/restarting
USB cannot lift this prohibition. Home Assistant exposes no application commands.

Standard descriptor and CDC control responses remain necessary for USB enumeration.
These are not T.One ACKs or application writes. This is an emulated peripheral,
not a passive electrical tap between an original Connect Box and the equipment.
An equipment model that requires an application handshake may remain silent.

## Collect and export

Connect a log collector before a planned observation. With the same device YAML:

```sh
esphome logs aldes-discovery.yaml --device aldes-discovery.local > capture-private.log
```

Keep that raw log private. It can contain network details. Stop the collector
normally when the desired sequence is complete, then extract only capture records:

```sh
python3 scripts/extract-discovery.py capture-private.log > capture.jsonl
```

The CLI extractor needs only standard Python. A malformed/truncated capture line
fails the export rather than being silently accepted. It removes unrelated log
lines, including ordinary Wi-Fi messages; it does **not** redact unknown payload
fields or certify anonymity. Review captures before sharing, describe equipment,
firmware, cable, starting conditions and missing intervals, and preserve the private
original. The [research guide](../research/protocol/protocol-analysis.md) provides the evidence policy.

Home Assistant gets native USB status and counters. Use ESPHome logs for payloads;
Recorder/text sensors are not a packet archive. No extra server, MQTT broker,
cloud upload or second YAML is required.

## Record format and limits

`CAPTURE` records contain sequence, reception time `t_ms` (32-bit milliseconds
since boot), USB generation, event kind, length and exact hexadecimal bytes.
Kinds follow the transport: 0 packet, 1 reset, 2 TX completion, 3 TX failure,
4 RX error. Packet boundaries, short packets and zero-length packets are retained.
Malformed/unknown application data is retained without checking T.One signatures,
lengths or checksums. Queued old-generation records are retained as observations.
Sequence numbers describe exported event order, not a hardware transaction ID.

The extractor preserves those fields, adds source-line and replay indicators, and
also exports USB trace, loss and boot-replay summaries. It preserves duplicates
from boot replay; no automatic deduplication, framing, checksum repair or physical
interpretation is performed. `t_ms` wraps after about 49.7 days and resets on
reboot; preserve generation, sequence and collection context instead of treating
it as UTC. Log output time can be later than the embedded reception time.

The package requests a 16 kB native boot-log buffer and DEBUG boot capture, replayed
after API client connections with a short subscription delay. This captures a
bounded early interval, not a persistent recording. Replays can repeat the same
events, and capture into the boot buffer stops on the first replay. Check the
replay summary for dropped lines. See [ESPHome logger](https://esphome.io/components/logger/#logger-replay-boot-logs-action).

USB RX and trace queues remain bounded (32 and 64 events). Raw draining is limited
to 32 events per main-loop call so continuous traffic does not monopolize that loop.
`CAPTURE_LOSS` and HA counters report observed RX/trace losses and receive/rearm errors. Logger
buffer loss and collector disconnections are separate limitations; HA's capture
status does not prove a complete file. No raw capture is written periodically to
ESP32 flash. At excessive traffic rates the result may be incomplete.

The payload capture covers successful bulk OUT transfers delivered by the current
class driver. It is not an electrical trace: USB-level CRC errors, every host poll,
ACK/NAK and EP0 data payloads are not all available. Existing control-request
headers and bounded register/lifecycle traces remain useful alongside the payloads.

## Software evidence and hardware limits

Native tests compile the actual adapter and USB transport without T.One protocol
sources, inject arbitrary/64-byte/ZLP payloads, reset generations, queue overflow
and a leftover journal, and verify unchanged bytes and no application TX. A second
build deliberately defines both Discovery and application-TX permission to prove
that Discovery wins. Schema/package checks reject T.One controls and quiet/native
USB logging; a fifth reference firmware compilation covers Discovery.

These establish software behaviour, not physical T.Flow compatibility. Before
claiming a device result, independently record enumeration and received payloads
on that equipment. A short targeted hardware check is appropriate before release;
no full repetition of the previous T.One campaign is implied.
