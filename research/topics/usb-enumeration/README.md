# USB enumeration investigations

Investigation closed, 16 December 2026. Native ESPHome CDC is the current
transport; the supported connection procedure and its limitations are in
[installation](../../../docs/installation.md) and [troubleshooting](../../../docs/troubleshooting.md#usb-connections-and-power).
The findings below retain failed trials, hypotheses and scoped hardware evidence;
unresolved host behavior is a limitation, not an active capture request.

The separate [UART/MCP2221/TOUG investigation](../uart-mcp2221/README.md)
records reported AquaAIR reception, unconfirmed writes and a suspected USB
behavioral incompatibility on two TOUG boards.
These results are distinct from the native CDC trials below.

## Research outcome — 14 December 2026

On the reference **T.One AIR**, the native ESPHome 2026.11.0 CDC transport
received normal `21` reports and, with DMA enabled, changed K1 **18 → 19 → 18 °C**,
with both writes confirmed by subsequent matching reports. The native CDC driver,
10 ms flush timeout and DTR condition were not patched. The successful variant
retains the AldesConnect identity and a one-byte control-interface protocol
override to `01`; it does not establish compatibility of the untouched native
`00` descriptor or the standard ESPHome identity with this native transport.

This closes the present feasibility experiment, not production qualification.
Other models, endurance, disconnect/backpressure recovery and other commands
remain unqualified. At the experiment commit `934b014`, **no native CDC integration into `aldes_usb`
was made**. Current integration and limitations are documented in
[architecture](../../../docs/architecture.md#usb-transport-and-ownership).

| Trial | Result / evidence |
|---|---|
| Custom transport: standard ESPHome identity, temporary PID/full Aldes identity changes by OTA | AIR reception retained without PAC restart; [identity record](#usb-identity-and-ota-on-tone-air--13-december-2026). |
| Custom transport: initial 115200/8N1 LINE_CODING | AIR GET at 422 ms, expected seven bytes, valid `21`, ready; no SET observed. Earlier T.Flow SET retention is separate evidence; [line-coding record](#line-coding-standardization--13-december-2026). |
| Native passive CDC, original protocol `00`, Slave | Installed, encrypted API reachable; no positive acquisition qualification with this descriptor. |
| Custom control protocol `01 → 00` only | AIR communication failure reported, cause not definitively established; restored to `01`. |
| Native passive CDC, protocol `00 → 01` only, Slave | Two valid `20` reports 80.063 s apart; no TX expected from the passive consumer. |
| Native stream acquisition, protocol `01`, Slave | `25 → 26 → 27 → 28 → 21`, then ready; [selected evidence](#native-cdc-acquisition-feedback--14-december-2026). |
| Native K1 +1 °C, Slave | 24 bytes discarded, interrupt watchdog in DWC2, K1 still 18 °C after restart; [failure analysis](#native-cdc-slaveirq-k1-failure). |
| Same native acquisition/K1 variant, DMA only | Read `21`, +1 °C and restore confirmed; [DMA evidence](#native-cdc-dma-only-comparison). |

Four layered YAMLs are retained as reproducible single-variable controls:

| Entry point | Consumer / control protocol / USB mode |
|---|---|
| [`usb-cdc-acm-experimental.yaml`](usb-cdc-acm-experimental.yaml) | Passive raw RX / original `00` / Slave |
| [`usb-cdc-acm-protocol-01.yaml`](usb-cdc-acm-protocol-01.yaml) | Same passive RX / `01` / Slave |
| [`usb-cdc-acm-acquisition.yaml`](usb-cdc-acm-acquisition.yaml) | Framed acquisition and explicit K1 buttons / `01` / Slave |
| [`usb-cdc-acm-acquisition-dma.yaml`](usb-cdc-acm-acquisition-dma.yaml) | Same acquisition/buttons / `01` / DMA; final successful trial |

All shared one build path and device name; these entry points are archived
experimental controls, not a request for further hardware trials.
The two headers implement the guarded descriptor override and stream consumer;
the API helper and host-only tests below are retained for reproducibility.
No failed/obsolete helper copies, installed dependency edits or experimental
files at the repository root are needed. Build artifacts, caches and the local
secrets link stay ignored by the repository's existing `.gitignore`.

## Integrated native CDC AIR feedback — 14 December 2026

The maintainer reports the first positive integrated `feature/native-cdc` trial
on a T.One AIR: reception, navigation and energy acquisition worked. The branch
configures standard ESPHome identity/line coding, control protocol `01` and DMA;
no firmware hash or new descriptor/bus capture was supplied. This is hardware
feedback on that installation, not qualification of K1 return, endurance,
disconnect/backpressure recovery or other profiles/models.

At firmware commit **`6e7251a`**, the maintainer subsequently validated two
integrated native CDC DMA writes on the same T.One AIR: **Off → Heating comfort**
and **K1 → 17 °C**. The [retained evidence](../../captures/usb/native-cdc-dma-writes-air-6e7251a.txt)
shows new matching `0x21` readbacks and `confirmed_by_readback` for both commands;
the maintainer independently confirmed both through Modbus. The second command
encountered a rejected 90-byte checksum-invalid report, then a matching valid
report. Automatic return to `ready`, with no watchdog or restart, is reported.
This validates these writes and rejection/recovery in this trial; it does not
qualify K1 excursion/restoration journals, all commands or other models.

The maintainer reports that the rejected and following valid frames differed
only at offsets 13–14 (`00 00` → `A4 06`, 1700 little-endian), retaining checksum
`D2`. Full frame bytes and Modbus logs were not supplied. The maintainer reports
a similar observation during earlier CDC DMA research. This pattern is compatible
with a PAC TX buffer changing during asynchronous transmission. It remains a hypothesis,
not an established fault location or reason to accept a bad checksum.

A subsequent [navigation timing trial](../report-transitions/README.md#navigation-ack-timing-experiment)
validates the energy route without the minimum ACK interval on this AIR; the
selected evidence and limits are retained in that record.

**Cold start, 14 December 2026, firmware `6e7251a`:** the maintainer validates
startup on this T.One AIR with native CDC DMA. The [selected evidence](../../captures/usb/native-cdc-cold-start-air-6e7251a.txt)
contains valid `0x21` diagnostics (`reports21=2`, then `3`) and total valid-frame
counts of seven, then eight. Home Assistant retrieved TOP/BOTTOM versions and
populated energy counters from startup, corroborating reception of `0x20`,
`0x26` and `0x21`. Temperature limits and energy tariffs were not retrieved;
energy costs were not checked because their entities were disabled.

The counts are compatible with `20 → 25 → 26 → 27 → 28 → 21`, but do not confirm
that exact sequence or its duration: acquisition preceded logger connection.
The 34.828 s connection message measures logger connection, not startup-route
duration. This validates the reported cold start on this installation, not
repeatability across power cycles, other models or all startup acquisitions.

The [selected 154-byte stream and log timings](../../captures/usb/native-cdc-framer-timeout-air-2026-12-14.h)
retain an interrupted `0x26` prefix followed by a complete checksum-valid `0x21`.
The original framer discarded both at 08:55:13.923 and communication recovered
from subsequent reports. The excerpt records provenance and clock/checksum
anonymization. It is also the single byte source for the native regression tests.
The original byte capture predates the expiry-recovery correction; it is not a
hardware replay of that correction.
Current framing behavior is specified in [architecture](../../../docs/architecture.md#framing-reports-and-session-state).

**OTA and automatic energy acquisition, feedback received 14 December 2026:**
the maintainer reports a successful OTA update on this T.One AIR, followed by
automatic energy acquisition and correct return to `0x21` despite an interrupted
report. This supplies hardware feedback for interrupted-report handling after a restart
with the integrated native CDC DMA transport. No new raw log excerpt, frame bytes
or exact flashed revision was supplied with this feedback, so it does not identify
the precise framer resynchronization path or replay the earlier 154-byte case.

The new automatic-recovery retry budget was **not exercised** in this trial.
Energy acquisition has its own controller and budgets; its successful completion
does not validate retry charging, loop detection, exhaustion or renewal of the
revised recovery allowance. Those behaviors retain automated-test coverage and
still need hardware qualification.

A subsequent [AIR K1 stability-correction trial](../report-transitions/README.md#native-cdc-air-k1-stability-correction--14-december-2026)
validates the nominal journaled restoration after technical navigation with native
CDC DMA on this AIR; the timing comparison and qualification limits are recorded
there. The earlier write-only trial above did not exercise this return mechanism.

## AquaAIR native CDC feedback — 15 December 2026

The maintainer reports native CDC v0.6.0 confirmation from **Aarklendoia on
five-zone AquaAIR** and **arreus on six-zone AquaAIR**. These are community
hardware results for those installations; they extend the AIR feedback above,
without qualifying all commands, repeated cold starts, disconnect/backpressure
or recovery-budget exhaustion and renewal. No new raw transport capture was
supplied with these confirmations.

The five-zone return trials include a spontaneous P24 → P21 return without TX
and a successful journaled K1 excursion/restoration; their timing and evidence
limits are recorded in the [existing transition research](../report-transitions/README.md).
The six-zone controlled IHM trial identifies [Household composition](../../reports/0x21.md#household-composition-at-83).
These initial reports did not validate the subsequent continuous-monitoring
feature or optimized return implementation. Later
[monitoring observations](../report-transitions/README.md#continuous-monitoring-on-air-and-aquaair-1516-december-2026)
provide separate scoped evidence.
[T.Flow native CDC feedback](../tflow/README.md#native-cdc-and-migration-feedback--15-december-2026)
covers one Hygro+ B200-FAN installation; other variants and InspirAIR retain
their hardware qualification limits.

## Custom-driver historical context

The current T.One connection procedure is maintained in
[installation](../../../docs/installation.md) and
[troubleshooting](../../../docs/troubleshooting.md#usb-connections-and-power).
No reliable alternative host-initialization procedure was established by the
custom-driver trials below; finding one is no longer an active task.

The soft-reconnect/full-stack-reset buttons, descriptor counters and low-level
IRQ/EP0 instrumentation described below have been removed. Their timestamped
SETUP, descriptor, CDC and EP0 traces remain in archived captures. At that
custom-driver checkpoint, detailed traces required developer mode, raw logging
and DEBUG level. Current native CDC raw logging and tools are documented in
[development](../../../docs/development.md#logging-and-usb-observation).

> **Historical investigation context:** The component is configured for DWC2
> Slave/IRQ mode (DMA disabled). RXFLVL interrupts include a `FIFO` log with
> `GRXSTSR`, a non-popping peek of the first queued receive status. The driver
> alone reads GRXSTSP and FIFO data. This snapshot is bounded by the existing
> 32-event per-reset IRQ trace cap, can observe only the first status at each
> IRQ entry and does not prove what happened electrically. The earlier DMA
> descriptions below document the preceding experiment; DMA register contents
> have no meaning as active transfers in this build. Later AIR results are in
> [validation](../../validation/validation.md); this is not a new request to repeat the trial.

## Native CDC receive experiment — 13 December 2026

[`usb-cdc-acm-experimental.yaml`](usb-cdc-acm-experimental.yaml) is a standalone
ESPHome **2026.11.0** experiment using the built-in `tinyusb` and `usb_cdc_acm`
components. It uses the reference ESP32-S3 board, 16 MB flash, octal 80 MHz PSRAM
and native USB pins, without loading `aldes_usb` or any project package. Its
original AldesConnect identity is `0483:5740`, manufacturer `STMicroelectronics`,
product `STM32 Virtual ComPort` and serial `00000000001A`, with language `0409`.
The YAML requests `bcdDevice` `0200` and Slave/IRQ mode with DMA disabled; the
[retained build artifacts](#native-descriptor-comparison--13-december-2026)
instead resolve `bcdDevice` to `0256`.

Inspection of the installed ESPHome 2026.11.0 schemas and sources confirmed that
the native components support VID/PID and string overrides, RX debug with a
dummy receiver, and SDK overrides for DMA mode and `bcdDevice`. The schema
validated. The native stack retains device class `EF/02/01`, an IAD, standard
configuration/endpoint descriptors and initial 115200/8N1 line coding. It has no
YAML option to clone the custom device/configuration descriptors or the
then-used all-zero LINE_CODING. The matching identity therefore does not make the two
transports equivalent. See upstream [TinyUSB](https://esphome.io/components/tinyusb/)
and [USB CDC-ACM](https://esphome.io/components/usb_cdc_acm/) documentation;
the installed version's sources take precedence over newer documentation.

The dummy receiver drains RX and logs hex chunks after 64 bytes or 20 ms idle,
without decoding or application writes (ACK, Pong, settings or recovery).
The native stack still handles USB control requests and allocates TX machinery.
Chunk boundaries and timestamps do not preserve USB packet boundaries or bus
timing. Check for `USB RX ... buffer full` errors. With no VBUS monitor, unplugging
may only suspend USB without firing `on_unmount`.

The original passive experiment was installed and its encrypted API responded
on the reference AIR gateway. Later [protocol-01 native acquisition feedback](#native-cdc-acquisition-feedback--14-december-2026)
confirms a route to valid `21` reports on that installation. This does not
qualify acquisition with the original protocol-00 descriptor. The separate
custom-transport identity and line-coding trials below must not be confused
with the native CDC result. No electrical USB bus capture was supplied.

ESPHome expects `secrets.yaml` next to the top-level YAML; it does not search
ancestor directories. Create an ignored local symlink to the checkout's existing
secrets once, then validate from the repository root without compiling or uploading:

```sh
ln -s ../../../secrets.yaml research/topics/usb-enumeration/secrets.yaml
docker compose run --rm esphome config research/topics/usb-enumeration/usb-cdc-acm-experimental.yaml
```

The link supplies `wifi_ssid`, `wifi_password` and `api_encryption_key` without
copying credentials into research files; never commit secrets or the local link.
Logs use the encrypted network API; UART and
USB logging are disabled. Native ESPHome OTA uses the same key for later updates;
the already-installed firmware must support the method and credentials used for
the first upload. The build directory is `/config/build/usb-cdc-acm-experimental`
in the repository's Compose environment. Follow the
[installation and power procedure](../../../docs/installation.md) for hardware tests.
The first OTA attempt failed because the experimental YAML lacked an OTA
platform. The retained YAML includes native `ota: platform: esphome`; this was
a configuration prerequisite, not evidence of a USB failure.

## Native descriptor comparison — 13 December 2026

This is a read-only comparison of the existing native CDC experiment's local
build artifacts against the gateway baseline at **`b0162de`**, not a USB bus
capture or a new hardware qualification. The inspected environment is ESPHome
**2026.11.0**, with artifacts under
`B = .esphome/build/usb-cdc-acm-experimental/` in the checkout (the same path
under `/config/` in the shared Compose environment). The current research YAML
uses a different build path; it was not regenerated for this comparison.

`dependencies.lock` resolves `espressif/esp_tinyusb` **2.2.1**,
`espressif/tinyusb` **0.21.0~6** and ESP-IDF **5.5.6**. The TinyUSB component hash
is `95e10bf67a64897daadb95681c032cfbbdc77240931fc23f47709a254a3db290`.

Effective settings from the retained sdkconfig/header:

```text
CONFIG_TINYUSB_DEBUG_LEVEL=1
CONFIG_TINYUSB_MODE_SLAVE=y
CONFIG_TINYUSB_MODE_DMA=n
CONFIG_TINYUSB_SUSPEND_CALLBACK=n
CONFIG_TINYUSB_RESUME_CALLBACK=n
CONFIG_TINYUSB_CDC_ENABLED=y
CONFIG_TINYUSB_CDC_COUNT=1
CONFIG_TINYUSB_CDC_RX_BUFSIZE=1024
CONFIG_TINYUSB_CDC_TX_BUFSIZE=256
CONFIG_TINYUSB_CDC_EP_BUFSIZE=512
CONFIG_TINYUSB_DESC_USE_ESPRESSIF_VID=n
CONFIG_TINYUSB_DESC_USE_DEFAULT_PID=n
CONFIG_TINYUSB_DESC_CUSTOM_VID=0x1234
CONFIG_TINYUSB_DESC_CUSTOM_PID=0x5678
CONFIG_TINYUSB_DESC_BCD_DEVICE=0x0256
```

Other USB classes are disabled. CDC, Serial/JTAG and secondary Serial/JTAG USB
consoles are disabled. The raw sdkconfig writes `DESC_BCD_DEVICE=256`; the
generated C header defines **`0x256`**. This option is Kconfig type `hex`, and the
effective Device bytes are therefore **`56 02`**, irrespective of the current
YAML's requested value. The native internal endpoint buffer is 512 bytes, while
the Full Speed Bulk descriptors below advertise 64-byte packets.

ESPHome supplies its own Device and string table. The generated `main.cpp`
overrides the VID/PID to `0483:5740` and supplies the AldesConnect strings above;
the SDK fallback VID/PID and Espressif strings are not selected. The native
Device reconstructed from that initializer, its setters and effective macros is
18 bytes:

```text
12 01 00 02 EF 02 01 40 83 04 40 57 56 02 01 02 03 01
```

No custom Configuration pointer is provided, so `esp_tinyusb` selects its
`descriptor_fs_cfg_default`. Expanding the local `TUD_CONFIG_DESCRIPTOR` and
`TUD_CDC_DESCRIPTOR` macros gives these **75 bytes**:

```text
09 02 4B 00 02 01 00 A0 32
08 0B 00 02 02 02 00 00
09 04 00 00 01 02 02 00 04
05 24 00 20 01
05 24 01 00 01
04 24 02 06
05 24 06 00 01
07 05 81 03 08 00 01
09 04 01 00 02 0A 00 00 00
07 05 02 02 40 00 00
07 05 82 02 40 00 00
```

Arithmetic expansion was performed without a compiler and compared byte-for-byte
against `descriptor_fs_cfg_default` in the existing
`B/build/aldes-native-usb-rx.elf`: identical. The ELF's separate
`descriptor_dev_default` uses fallback VID/PID `1234:5678`; it is not the Device
selected by ESPHome. No existing artifact was modified.

| Field | Gateway baseline `b0162de` | Native CDC experiment artifact |
|---|---|---|
| Device class/subclass/protocol | `02/02/00` | `EF/02/01` |
| VID/PID | `303A:4001` | `0483:5740` from experiment overrides |
| `bcdDevice` | `0200` | `0256` |
| Configuration length / interfaces | 67 bytes / 2 | 75 bytes / 2 |
| IAD | Absent | 8 bytes, first interface 0, count 2, function `02/02/00`, `iFunction=0` |
| Control `bInterfaceProtocol` | `01` | `00` |
| Control / data `iInterface` | `0 / 0` | `4 / 0` |
| CDC header `bcdCDC` | `0110` (`10 01`) | `0120` (`20 01`) |
| ACM / Call Management `bmCapabilities` | `02 / 00` | `06 / 00` |
| Configuration `bmAttributes` | `C0`: self-powered | `A0`: bus-powered, Remote Wakeup advertised |
| Power / EP0 maximum packet | 100 mA / 64 bytes | 100 mA / 64 bytes |
| Notification endpoint / size / interval | `82 / 8 / 16` | `81 / 8 / 1` |
| Bulk OUT endpoint / size / interval | `01 / 64 / 0` | `02 / 64 / 0` |
| Bulk IN endpoint / size / interval | `81 / 64 / 0` | `82 / 64 / 0` |
| Data interface class/subclass/protocol | `0A/00/00` | `0A/00/00` |

Notification intervals are milliseconds at Full Speed; Bulk `bInterval=0` has no
polling-interval meaning. The native control interface advertises string index
4, but ESPHome's supplied string table leaves that slot `nullptr`. The table is
copied without filling missing entries from the SDK fallback strings, and
`tud_descriptor_string_cb(4, ...)` returns `NULL`.

In this exact TinyUSB version, `process_set_config()` **skips an IAD** with
`p_desc = tu_desc_next(p_desc); continue;`. It then calls `driver->open()` with
the Interface descriptor. It does not use the IAD's `bInterfaceCount` to bind
interfaces: `tu_bind_driver_to_ep_itf()` walks all interfaces and endpoints
within the returned `drv_len`. Native `cdcd_open()` consumes 58 bytes starting
at the control interface, covering both interfaces and all three endpoints.
The gateway driver opens its control and data interfaces separately. These
source observations do not establish that an IAD or any individual descriptor
difference causes the observed hardware behavior.

Precise local source references (paths relative to `B`; line numbers refer to
the retained artifact copies, not a newer upstream revision):

- `dependencies.lock`: lines 20–39 (`esp_tinyusb`), 50–69 (TinyUSB/IDF).
- `sdkconfig.aldes-native-usb-rx`: lines 1953–2040; `build/config/sdkconfig.h`: lines 874–892, especially 878 (`bcdDevice`).
- `src/main.cpp`: lines 329–334 (identity setters); `src/esphome/components/tinyusb/tinyusb_component.h`: lines 58–95 (strings/Device); `tinyusb_component.cpp` in that directory: lines 20–64 (driver configuration).
- `managed_components/espressif__esp_tinyusb/usb_descriptors.c`: lines 117–219 (enumerations and Configuration); `descriptors_control.c` in that component: lines 149–151 (NULL string), 196–215 (Device/Configuration selection), 253–264 (string selection/copy); `Kconfig`: lines 90–94 (`bcdDevice` type).
- `managed_components/espressif__tinyusb/src/device/usbd.h`: lines 247–282 (descriptor macros); `device/usbd.c`: lines 1251–1299 (`process_set_config()`); `class/cdc/cdc_device.c`: lines 295–372 (`cdcd_open()`); `tusb.c`: lines 295–316 (interface/endpoint binding), with the latter paths relative to that component's `src/`.

Artifact SHA-256 identifiers:

```text
dependencies.lock: dbfc03d10f833c32fce8b542bf9f4b7301b4621a467c728868c676778c565895
build/config/sdkconfig.h: 6591b038c60e713458e7f35d5f9474ba6279fa89833ed9e9dfbe7816ca3ab5ef
managed_components/espressif__tinyusb/src/device/usbd.c: 38de54351d81878e6543f2b022d0c39f45d28c8f0888491796398dec45e727be
managed_components/espressif__tinyusb/src/device/usbd.h: 2d96013219d47fd60416007a1ae12f067d30d9b18d0ec5ba6ff931845538938e
```

### Local control-interface protocol experiment

The custom-driver trial changed only Configuration byte **16** (zero-based
offset `0x10`), control-interface `bInterfaceProtocol`, from `01` to `00`.
The maintainer subsequently reported failed communication on T.One AIR with
this change. No detailed failure-stage log or controlled restart/cable-state
comparison accompanied that report. This is a reported negative hardware
result on one installation, not definitive proof that the protocol byte alone
caused the failure or that `00` cannot work with a different descriptor/driver.
The custom descriptor is restored to `01`; no new hardware result is claimed
for the restoration, and its driver behavior is unchanged.

### Native CDC control-interface protocol 01 experiment

[`usb-cdc-acm-protocol-01.yaml`](usb-cdc-acm-protocol-01.yaml) resumes the native
experiment with the opposite single-byte comparison: **native Configuration
offset 24 (`0x18`), `bInterfaceProtocol`, changes from `00` to `01`**. The different
offset reflects the native descriptor's eight-byte IAD. Later passive RX and
acquisition results below use this override; no other descriptor byte is changed.

The variant includes the original YAML unchanged. Board, flash/PSRAM, identity
strings, Device descriptor, DMA, line coding, CDC buffers, logging, Wi-Fi, API,
OTA and build path are inherited. Explicit IDF/component version pins preserve
the originally resolved 5.5.6 / 2.2.1 / 0.21.0~6 versions. The `tinyusb` ID only
names the existing component for the lambda; it adds no USB interface.

[`native-cdc-protocol-01.h`](native-cdc-protocol-01.h) copies the dependency's
unmodified `descriptor_fs_cfg_default` to a static 75-byte RAM buffer, changes
only offset 24 and supplies it through the public `set_full_speed_config()`
setter. The boot automation runs at priority 1100, before TinyUSB's BUS priority
1000, so its normal `setup()` installs that descriptor. No installed dependency,
descriptor callback, class driver or control-request implementation is patched.
IAD, capabilities, string indices, attributes and endpoints remain native.

Guards require ESPHome 2026.11.0, the original effective `bcdDevice=0256` and the
exact original 75-byte Configuration before applying the one-byte change.
An unexpected Configuration stops startup before USB installation rather than
silently running a different experiment. The original YAML's requested
`bcdDevice=0200` is deliberately left untouched: in the inspected 2026.11.0
generator, native TinyUSB writes the SDK option again as integer `0x0100`,
serialized as `256` and interpreted by Kconfig as hexadecimal `0256`. The guard
preserves the observed artifact value without correcting that separate issue.

With the same ignored `secrets.yaml` link described above, validate the variant
from the repository root without compiling or uploading:

```sh
docker compose run --rm esphome config research/topics/usb-enumeration/usb-cdc-acm-protocol-01.yaml
```

Use the original `usb-cdc-acm-experimental.yaml` to select the unmodified native
`00` descriptor again. The custom-driver YAMLs do not load this experiment.

The [two supplied passive RX lines](../../captures/usb/native-cdc-passive-air-feedback-2026-12-14.txt)
contain identical checksum-valid 41-byte `20` reports at 22:55:42.943 and
22:57:03.006, **80.063 seconds apart**. The absence of ACK/acquisition logs was
explained by the active passive YAML: its RX path was the UART dummy receiver
and `UARTDebug::log_hex()`, never `protocol::Session`. Valid bytes in a raw debug
log do not activate acquisition. This was not an observed ACK delivery failure.

### Native CDC stream acquisition

[`usb-cdc-acm-acquisition.yaml`](usb-cdc-acm-acquisition.yaml) extends the
protocol-01 variant above with application acquisition. It preserves its Device
and Configuration descriptors, native CDC class, endpoint addresses, buffers,
DMA, line coding, identity, version pins and other USB settings. The original
passive YAMLs remain available unchanged. Only the dummy debug reader is removed:
[`native-cdc-acquisition.h`](native-cdc-acquisition.h) becomes the sole CDC stream
consumer and logs raw `RX stream` bytes and `TX requested` bytes itself.

The YAML includes the checkout's actual `components/aldes_usb/protocol.h` and
`protocol.cpp` through ESPHome's source includes. It reuses `valid_frame()`,
`decode21()`, `Session`, `next_recovery()` and the existing ACK constructor,
without loading the custom USB transport or exposing normal climate controls.
It does not intercept, override or wrap any TinyUSB callback. No installed
dependency or production component is modified for this extension.

The observed startup route `20 → 25 → 26 → 27 → 28 → 21` is followed only when
those valid reports actually arrive; it is not replayed as a timed script. The
shared Session selects ACKs for the current page among `20`, `25`–`28`:

| Observed page | Requested bytes |
|---|---|
| `20` | `FD FA 08 FF 40 20 FE A4` |
| `25` | `FD FA 08 FF 45 25 FE 9A` |
| `26` | `FD FA 08 FF 46 26 FE 98` |
| `27` | `FD FA 08 FF 47 27 FE 96` |
| `28` | `FD FA 08 FF 48 28 FE 94` |

The helper shares the production Session policy: a 1.5-second evidence limit,
30-second same-page spacing, ten revisits per ten-minute window and requirement for a
new report after a request. First visits in an episode are free; three normal
`21` reports end the episode without clearing retry debt. See the
[current recovery rules](../../../docs/architecture.md#recovery-and-update-boundaries).
The recorded hardware trials predate this accounting change.
It rechecks freshness after preparation logging,
requires a mounted, unsuspended native device and no unread or partial stream
data before requesting TX. A valid `21` receives no ACK; three fresh valid `21`
reports satisfy the reused Session's `ready()` condition. Automatic acquisition
introduces no ACK `21`, Ping/Pong, settings or secondary-acquisition command.
The two explicit manual K1 experiment buttons below are separate from that policy.
The original five-second global ACK interval is removed in the current
[navigation timing experiment](../report-transitions/README.md#navigation-ack-timing-experiment);
the recorded hardware results below predate that change.

The generic CDC API is a byte stream. The helper reconstructs frames by the
existing signatures, declared length, terminator and checksum, then validates
the normal `21` layout through `decode21()`. Incomplete frames expire after
1.5 seconds, matching the custom framer's timeout. It does not invent USB packet
boundaries or claim to reproduce packet-boundary resynchronization. Timestamps
refer to stream consumption, not physical USB receipt; native buffer-loss
messages still need review, and loss of whole valid frames may be invisible.

Delivery evidence remains explicitly limited:

- `TX requested (USB delivery unconfirmed)` means `write_array()` was called.
  Its void return cannot prove transport acceptance. The shared policy's cooldown
  and, for a revisited page, retry are charged even if native CDC drops the request;
  the policy transaction is marked `DELIVERY_UNKNOWN`, never delivered.
- `TX buffers drained; USB delivery remains unconfirmed` means native `flush()`
  returned success. The native implementation may have moved or dropped bytes;
  this is not a USB transfer-completion notification.
- A subsequent valid report is logged as an observation after the request,
  without claiming that the request caused it or that USB delivery was confirmed.

Further requests wait for TX buffers to drain and for the shared fresh-report
and cadence guards. A flush failure, a 90-second buffer deadline (the existing
`TX_TIMEOUT_MS`) or a disconnect while pending stops further application TX for
the experiment's lifetime. RX logging continues. The native USB stack is left
untouched, so this does not cancel a possibly pending native IN transfer or
prevent its late completion. No custom transport restart/cancellation mechanism
or USB delivery callback is reproduced here.

Validate the YAML without a firmware build or flash, using the same ignored
secret link as the other variants:

```sh
docker compose run --rm esphome config research/topics/usb-enumeration/usb-cdc-acm-acquisition.yaml
```

For a host-only test of stream reconstruction, captured ACK bytes and the reused
policy (not native USB hardware), run:

```sh
python3 -B research/topics/usb-enumeration/test-native-cdc-acquisition.py
```

The test uses the existing anonymized
[30 November navigation capture](../../captures/navigation-2026-11-30.json) and
the actual protocol implementation; it generates temporary fixtures under
ignored `build/`. Acquisition and K1 hardware outcomes are distinguished below.

An initial acquisition firmware attempt failed C++ compilation because
`id(aldes_rx)` generated a pointer while the helper expects `Port &`. The retained
YAML dereferences it as `*id(aldes_rx)` for the loop and button calls. The sole
reader replaces the existing interface with `!extend aldes_rx` and removes its
dummy debug receiver; it must not create another interface/reader. The host test
also exercises a dereferenced const port pointer. Neither build failure nor a
host test establishes native hardware compatibility.

### Native CDC acquisition feedback — 14 December 2026

The maintainer confirms successful native CDC acquisition on the reference
T.One AIR via **`25 → 26 → 27 → 28 → 21`**. Feedback was received on 14 December;
the available log lines contain clock times without a calendar date or timezone.
The [selected existing log excerpt](../../captures/usb/native-cdc-acquisition-air-feedback-2026-12-14.txt)
retains the valid-report diagnostics, requested ACK bytes and `ready` status,
with provenance and transformations. The running container used the acquisition
variant with the native protocol-01 Configuration, without callback interception.

| Observation | Printed clock time |
|---|---|
| Valid `25`, ACK `25` requested | 23:01:22.917 |
| First valid `26` | 23:01:22.955 |
| ACK `26` requested after a later fresh `26` | 23:01:42.974 |
| First valid `27` | 23:01:42.975 |
| ACK `27` requested after a later fresh `27` | 23:02:02.946 |
| First valid `28` | 23:02:02.946 |
| ACK `28` requested after a later fresh `28` | 23:02:22.906 |
| First valid `21` | 23:02:22.950 |
| Third valid `21`, `ready` | 23:03:02.956 |

This supports acquisition and normal-report reception through the generic native
CDC on one AIR. It does not independently validate the omitted RX payloads,
confirm individual USB deliveries or prove which request caused each transition.
Other models/profiles, the original protocol-00 variant and endurance remain
outside this hardware validation. K1 results are recorded separately below.

### Manual native CDC K1 experiment

The acquisition YAML additionally exposes two standard template buttons:
**CDC K1 plus one** and **CDC K1 restore**. They are experimental manual actions,
not an automatic setpoint excursion or production climate controls. They use
`protocol::setpoint_command(0, target, command)` unchanged, including its
88-byte mask/template, whole-degree validation, 16–30 °C defaults and checksum.
No alternate frame constructor or USB mechanism is added.

The first button saves the current K1 from a fresh, stable `21` in RAM and
requests **+1 °C**. Another increase is refused until restoration is confirmed;
it cannot overwrite the saved original. The second button requests that saved
original value. Off/sentinel readings, out-of-range/fractional targets, queued RX,
partial frames, absent `ready`, pending TX or readback, and a halted transport
refuse a request. The final mounted/freshness check runs after preparation logs.

RX/TX bytes remain logged. Every valid `21` also logs its K1 value. A subsequent
valid `21` matching `protocol::matches()` confirms the requested target at the
application-readback level; it does not simulate or confirm USB delivery. Reports
already consumed before the request cannot confirm it. Automatic ACK acquisition
does not compete while a K1 readback is pending. A 60-second window, using the
existing `READBACK_TIMEOUT_MS`, starts at the request because no USB delivery
timestamp exists. Mismatches/timeouts are unconfirmed and never retried
automatically; the original remains saved for a later explicit restore.

Restoration confirmation releases the saved original for a new experiment.
The snapshot is RAM-only: an ESP32 restart/OTA loses it and does **not** restore
the PAC automatically. The normal native TX-failure stop still applies, and
pending native USB bytes are not cancelled. Host tests cover these guards and
readback handling; the distinct Slave failure and DMA hardware success follow.

[`native-cdc-buttons.py`](native-cdc-buttons.py) uses the already-installed
`aioesphomeapi` and PyYAML in the ESPHome container. It reads the existing API
encryption key from `/config/secrets.yaml`, discovers `ButtonInfo` entities and
uses their current keys with `button_command()`. It needs no Home Assistant
integration or additional Web server. With a firmware containing these buttons
installed, run from the host (choose an existing ESPHome container from
`docker ps`; substitute its name and the device IP):

```sh
CDC_CONTAINER=EXISTING_ESPHOME_CONTAINER
docker exec "$CDC_CONTAINER" python -B /config/research/topics/usb-enumeration/native-cdc-buttons.py --host DEVICE_IP list
docker exec "$CDC_CONTAINER" python -B /config/research/topics/usb-enumeration/native-cdc-buttons.py --host DEVICE_IP plus
docker exec "$CDC_CONTAINER" python -B /config/research/topics/usb-enumeration/native-cdc-buttons.py --host DEVICE_IP restore
```

Use the restore command after checking the matching `21` confirmation for the
increase. The script's success message confirms only that the native API button
press was sent; the firmware logs indicate whether it was accepted and whether
K1 readback matched. Entity discovery and CLI help do not press a button.

### Native CDC Slave/IRQ K1 failure

The [maintainer-supplied excerpt](../../captures/usb/native-cdc-slave-k1-failure-air-feedback-2026-12-14.txt)
records an 88-byte `10` request for **18 → 19 °C** at 23:18:24.134. Its length,
target `6C 07` (=1900) and checksum are valid. At .138 the helper reported buffers
drained, but native `usb_tx_0` warned **`not connected; dropping 24 bytes`**.
The ESP32 subsequently restarted with an interrupt watchdog on CPU1, with PC
`0x42020888` resolved to `handle_ep_irq`, `dcd_dwc2.c:1232`; the supplied backtrace
also includes `dwc2_ep_count:131` / `handle_ep_irq:1225` / `dcd_int_handler:1383`.
After restart, `21` readbacks at 23:19:02.670 and 23:19:22.666 remained **18 °C**.
No 19 °C confirmation is available. The API helper's disconnect roughly 0.5 s
after a press is its normal client cleanup, not evidence of the crash cause.

Local-source findings for the exact versions above (ESPHome path below relative
to the experiment build root; TinyUSB paths relative to its managed component):

- ESPHome `src/esphome/components/usb_cdc_acm/usb_cdc_acm_esp32.cpp:164–255`
  queues data and waits **10 ms** in `tinyusb_cdcacm_write_flush()`. On timeout,
  it retries only if `tud_cdc_n_connected()` is true; otherwise it logs pending
  bytes and calls `tud_cdc_n_write_clear()`. TinyUSB
  `src/class/cdc/cdc_device.c:144–149` defines connected as `tud_ready()` plus
  DTR bit 0. The warning proves this predicate failed, not which term failed:
  actual DTR/control-line requests and bus readiness were not captured.
- In Slave mode, `src/tusb_option.h:346` enables dedicated hardware FIFO use.
  `src/tusb.c:360–370` uses `usbd_edpt_xfer_fifo()`; DWC2
  `src/portable/synopsys/dwc2/dcd_dwc2.c:786` stores a pointer to the live software
  FIFO. `epin_write_tx_fifo():961–991` pulls bytes from that FIFO, including a
  later packet, without checking the actual count returned by
  `tu_hwfifo_write_from_fifo()`. `handle_epin_slave():1095–1120` refills on TXFE
  and removes its mask when hardware transfer size reaches zero.
- Eight-byte ACKs fit a single 64-byte packet; an 88-byte setting needs a tail
  packet. A 24-byte pending count is consistent with **64 + 24**, but does not
  prove that the first 64 bytes reached the PAC. FIFO occupancy and inter-core
  log order do not give physical packet-completion timing.
- The functional custom transport submits a stable contiguous frame using
  `usbd_edpt_xfer()`, observes completion/result/length, and uses its 90-second
  transfer deadline. It does not impose this native DTR/10 ms discard policy.
  Sharing the DWC2 backend therefore does not imply the same multi-packet path.

**Probable mechanism, not demonstrated root cause:** the native timeout/connected
policy clears the live FIFO while a Slave IN transfer still expects its tail;
TXFE may then remain asserted, producing an IRQ storm and watchdog. The warning,
size dependence and interrupt backtrace support this hypothesis, but no register
trace or bus capture proves that full chain. The crash PC alone is not proof of
an infinite loop at that instruction. A proposed `tud_ready()`-based retry patch
was **not applied or tested**: the next experiment changed DMA alone to preserve
the native CDC implementation.

### Native CDC DMA-only comparison

[`usb-cdc-acm-acquisition-dma.yaml`](usb-cdc-acm-acquisition-dma.yaml) includes the
existing acquisition/K1 variant and changes only the mutually exclusive SDK
mode choice: `CONFIG_TINYUSB_MODE_DMA=y`, `CONFIG_TINYUSB_MODE_SLAVE=n`.
ESPHome's CDC implementation, its 10 ms TX flush and DTR retry condition are
unmodified. Descriptors (including control protocol `01`), identity, line coding,
buffers, protocol rules and buttons are inherited unchanged. No installed
dependency or callback is patched.

This isolates the DWC2 DMA path from the previous Slave/IRQ path. It does not
remove the native driver's timeout/DTR discard policy. With DMA, the stream uses
an endpoint buffer rather than the live software-FIFO Slave path; an 88-byte
write fits the configured 512-byte endpoint buffer, while Full Speed wire packets
remain at most 64 bytes. This explains a plausible sensitivity to DMA without
establishing the exact Slave watchdog cause.

The [selected existing DMA logs and artifact provenance](../../captures/usb/native-cdc-dma-k1-air-feedback-2026-12-14.txt)
confirm the following on the same reference AIR (feedback received 14 December;
printed times have no date/timezone):

| Observation | Printed clock time |
|---|---|
| Three valid `21`, K1 18 °C, ready | 23:33:02.650–23:33:42.635 |
| +1 °C command requested | 23:33:50.811 |
| Subsequent `21`, K1 19 °C, matching-command confirmation | 23:34:02.784 |
| Restore command requested | 23:34:59.358 |
| Subsequent `21`, K1 18 °C, matching-command confirmation | 23:35:02.784 |
| Later valid `21`, K1 still 18 °C | 23:40:42.669 |

Existing build artifacts confirm `CONFIG_TINYUSB_MODE_DMA=1`, Slave unset, one
CDC interface, RX/TX buffers 1024/256 and endpoint buffer 512. The staged CDC
implementation equals the installed ESPHome source; the excerpt records its
SHA-256 and exact artifact references. No discard or new watchdog was found in
the available runtime window. Reading and both K1 writes/restoration are thus
validated at **application readback level**, not by intercepted USB-completion
callbacks or a bus analyser. The PAC was already sending normal `21` reports
at this DMA boot (`TX requests=0`): the full startup page route was observed
earlier in Slave mode, not independently repeated under DMA in this excerpt.
This is one installation and a short trial, not endurance or other-model
qualification; neither DTR state nor the absence of all future native timeouts
is established.

Validate without compiling or flashing:

```sh
docker compose run --rm esphome config research/topics/usb-enumeration/usb-cdc-acm-acquisition-dma.yaml
```

Use `usb-cdc-acm-acquisition.yaml` again for the unchanged Slave/IRQ baseline.
The production custom driver remains DMA-disabled.

## USB identity and OTA on T.One AIR — 13 December 2026

The maintainer confirmed Aldes frame reception on the reference three-zone
T.One AIR after replacing only the normal firmware's USB identity with
`303A:4001`, manufacturer/product `ESPHome`, and a lowercase, separator-free MAC
serial number. The custom CDC descriptor structure, endpoints, initial all-zero
LINE_CODING, disabled DMA and Aldes protocol were retained. This did not use
ESPHome's native CDC class driver. The first trial fixed the serial to that
board's MAC; the shared implementation now derives the same value automatically
from each ESP32's MAC, independently of profile or model.

The maintainer also confirms that USB identity changes by OTA worked on this
T.One AIR without restarting the PAC. The gateway itself restarts after OTA;
the PAC remained powered and frame reception resumed. This qualifies the tested
identity changes on this installation, not every possible PID, host cache state
or cold-start sequence.

Provenance: direct maintainer feedback in the development conversation on
13 December 2026, including "j'ai les trames" for reception and the subsequent
confirmation of identity changes by OTA without a PAC restart. No raw frame or
USB bus capture accompanied these reports. They are owner-reported hardware
evidence, not independent byte-level analysis, command validation or endurance
tests. They do not establish that an identity change alone resolved earlier
enumeration problems. AquaAIR, InspirAIR and other equipment remain to be
qualified with the new identity. The later [B200-FAN native CDC report](../tflow/README.md#native-cdc-and-migration-feedback--15-december-2026)
supports operation on that installation, without isolating USB identity or
LINE_CODING behavior; other T.Flow variants remain unqualified. Current behavior is defined in
[USB transport and ownership](../../../docs/architecture.md#usb-transport-and-ownership).

## Line coding standardization — 13 December 2026

The normal custom transport was tested on the reference T.One AIR with TinyUSB's
initial LINE_CODING: `00 C2 01 00 00 00 08` (115200 baud, one stop bit, no parity,
eight data bits). The [selected ESPHome log excerpt](../../captures/usb/line-coding-air-2026-12-13.txt)
preserves the boot-relative GET timestamp, response bytes, valid-P21 diagnostics
and `ready` status, with source and transformations recorded alongside it.

The retained instrumentation reports `GET_LINE_CODING` at **422 ms**, request
type `A1`, value `0000`, interface `0`, length `7`, and response
`00 C2 01 00 00 00 08`. The replay's wall-clock time is later than the USB event;
`@422` is the original boot-relative time. Subsequent parser diagnostics identify
90-byte `0x21` reports as valid and the protocol status becomes `ready`.
No `SET_LINE_CODING` was observed in this trial. The maintainer supplied this
result and the corresponding existing Compose log was inspected read-only;
no new USB requests, firmware build or flash were performed for this analysis.
The excerpt contains no raw P21 payload and is not an electrical bus capture.

| Behavior | Hardware evidence and limits |
|---|---|
| Standard initial 115200/8N1 reply | Confirmed on this T.One AIR with valid P21 reception and `ready`. No SET occurred, so this does not validate SET retention on AIR or all AIR installations. |
| Retaining SET values after ACK | Benjamin's earlier T.Flow Hygro+ B200-FAN feedback supports the local CDC fix and later integrated behavior: [initial trial](../tflow/README.md#first-community-hardware-feedback--10-december-2026), [v0.5.0 feedback](../tflow/README.md#v050-community-control-feedback). This is community hardware evidence, without raw request/value captures. It predates the new USB identity and standard initial reply and does not qualify those changes on T.Flow. |
| Other profiles/models | No hardware validation of this LINE_CODING standardization on AquaAIR, InspirAIR or other T.Flow variants. SET retention outside the previously reported T.Flow installation has software coverage only. |

The shared driver now starts with 115200/8N1 and retains seven-byte
`SET_LINE_CODING` data only after ACK for every profile, removing the T.Flow-only
condition. The experimental value traces and boot-lifetime RAM capture were
removed. Descriptor layout, endpoints, DMA mode and application protocols are
unchanged. Current semantics are defined in
[USB transport and ownership](../../../docs/architecture.md#usb-transport-and-ownership).

## Historical investigation — November 2026

The identity descriptions and captures below are historical. The shared transport
now uses ESPHome's USB identity; see [current behavior](../../../docs/architecture.md#usb-transport-and-ownership)
and the [AIR reception report and qualification limits](../../validation/validation.md#esphome-usb-identity--13-december-2026).


This section summarizes investigation on one T.One AIR installation with an
ESP32-S3. It is observational: the exact cause of the intermittent failure
was not established. The notes below describe experimental builds as well as
the production component; experimental buttons and instrumentation are not
necessarily available in the released firmware.

## Symptoms and observed states

* Both the Web firmware and a local reference sometimes failed to communicate
  after power was removed from the ESP32. Once running, communication could
  remain stable for hours, including across multiple software restarts.
* In one failure the device driver installed successfully, USBRST and ENUMDONE
  were observed, and the frame number advanced, but no SETUP was recorded for
  approximately 54 minutes. In another state DSTS indicated suspend, FRAME was
  zero, and no reset, enumeration or SETUP was observed. A suspend indication
  alone does not establish what the host is electrically doing.
* USB mount, valid application data, and permission to write are separate
  states. A mount alone does not prove the PAC application is communicating.
* A complete power interruption of the PAC later restored enumeration. This is
  an observed recovery, not proof of a specific defective component or a
  guarantee for other installations.

## Experiments and results

Experiments used ESPHome 2026.11.0, ESP-IDF 5.5.6, esp_tinyusb 2.2.1 and
TinyUSB 0.21.0~6, with the DWC2 device in Slave/IRQ mode. Experimental builds
blocked application transmissions. Bounded RAM records captured resets,
enumeration, EP0 and RX status without printing from the interrupt handler.
Observers still add timing and memory overhead; their snapshots are sequential,
not an atomic electrical measurement. Compare outcomes from the same binary.

| Method | Observation and limit |
| --- | --- |
| Software restart / OTA | Some restarts or installations preceded recovery; others did not. The effect was not reproducible. |
| Soft disconnect A | Detach/reconnect sometimes restored enumeration without ESP32 reboot or driver reinstall; it also failed repeatedly. Both 1 s and 30 s detached intervals produced occasional recoveries, without demonstrated difference in effectiveness. An [anonymized A capture](../../captures/usb/soft-detach-recovery.txt) records one example. |
| Pads and internal pulls disabled B | One documented experiment recovered after four failed A attempts, without reboot or reflash; other B attempts failed. The [anonymized DWC2 excerpt](../../captures/usb/dwc2-detach-a-b.txt) records this comparison. |
| Short sequences and varied connected windows | Multiple reconnects were explored around the observed reset and setup timings. No reliable recovery strategy was established. |
| PHY startup, delayed startup and early DWC initialization | Instrumentation and timing variants were compared. The recorded experiments did not establish a reproducible PHY initialization defect or remedy. |
| Firmware marker / persistence | Reinstalling the identical binary and two marker-only changes remained unsuccessful in the reported test. A novel binary or configuration hash is therefore insufficient to explain recovery. No persistent-state mechanism explaining a first-install-only effect was identified. |

In the reported same-boot DWC2 comparison, the failed A reconnect and successful
B reconnect both produced USBRST near +200 ms and ENUMDONE near +210 ms;
register snapshots after these events matched apart from the frame count. The
successful reconnect first showed RXFLVL and SETUP approximately 101 ms after
ENUMDONE, while the failed attempt recorded no SETUP. These are software
observations and do not establish whether the host transmitted a packet that
the device failed to receive. In Slave/IRQ mode RXFLVL may be masked while the
driver drains the RX FIFO; that transient mask alone is not an error.

The USB Serial/JTAG to OTG handover, PHY pad and pull controls, FIFO and EP0,
interrupt masks, OTA behavior, restart types and persistent state were examined.
No single cause was proven. A host state affected by PAC power cycling remains
plausible, as do a device-side receive or timing issue, or multiple interacting
mechanisms. Earlier recollections involving cable length or quality are
uncertain and should not be treated as established results. The known PHY pull
override issue in [TinyUSB issue 2943](https://github.com/hathach/tinyusb/issues/2943)
was addressed by [Espressif's fix](https://github.com/espressif/esp-idf/commit/9c8517045c207c6617bd4e34b263c4cf5c0fee1b),
present in the investigated SDK; this does not rule out other timing issues.
[ESP-IDF issue 9826](https://github.com/espressif/esp-idf/issues/9826) discusses
reset differences relevant to USB Serial/JTAG. A bus analyzer would be needed
to distinguish host silence from traffic not received by the ESP32.

## Existing developer diagnostics

The following historical implementation notes describe the existing component
and earlier investigations. Experimental snapshots and forced electrical tests
are not production recovery recommendations.

## Earlier enumeration diagnostics — 26 November 2026

The user reports that macOS recognizes the ESP32-S3 as STM32 Virtual ComPort
0483:5740, while the PAC leaves it `usb_not_mounted` with the previous USB
counters at zero, after trying three cables. These are user-reported results,
not an independently captured PAC trace. This diagnostic update does not
establish that the PAC can be made to enumerate without a power cycle.

## Reconnect USB

With `developer_mode: true`, the component creates a diagnostic **Reconnect USB** Home Assistant button by
default. Its label can optionally be configured:

```yaml
aldes_usb:
  developer_mode: true
  automatic_recovery: false
  reconnect_usb:
    name: Debug reconnect USB
```

The action is accepted only in developer mode, with the USB stack
running, no transaction awaiting USB completion or readback, and no automatic
stack restart pending. A press during an existing reconnect is refused without
extending the interval. It does not bypass an exhausted USB restart budget.

The USB task calls `tud_disconnect()`. After **at least 1000 ms measured from
that successful call**, the main loop schedules `tud_connect()` on the same USB
task. There is no blocking delay, stack uninstall/reinstall, PAC power cycle,
application frame, setting write, replay, or NVS budget reset. Stop/shutdown
cancels an outstanding reconnect. A failed disconnect/connect is logged and
not retried automatically.

Measurements are invalidated immediately. The status becomes `usb_reconnecting`
during the cycle and then waits for a real new mount. TinyUSB's cached
configuration can survive a pull-up toggle: it is deliberately not considered
proof of a successful reconnect. Fresh PAC data must rebuild the same existing
readiness criteria. No protocol decoder, command builder, allowlist, timeout,
write enable or persistent budget was changed by this update.

## Reset USB stack

The component also creates a separate diagnostic **Reset USB stack** button by
default. Existing device YAML needs no change. Optional customization:

```yaml
aldes_usb:
  reset_usb:
    name: Debug reset USB stack
```

This is the full-reset comparison experiment. The existing Reconnect USB
button retains its lightweight disconnect/connect behavior. DMA mode, USB
descriptors, EP0 handling, startup priority and application protocol are unchanged.

The full reset requires developer mode, a running idle transport,
no pending application transaction, soft reconnect or automatic restart, and
healthy persistence. Manual resets do not consume the persistent automatic USB
restart budget and remain available when it is exhausted, provided no automatic
restart is pending. A five-second cooldown between accepted manual resets applies;
rejected presses do not extend it. This cooldown is volatile and restarts with
the ESP32. Automatic recovery keeps its separate persistent three-per-hour cap.

The button immediately invalidates measurements and queues the operation for
the ESPHome loop. That loop calls `tinyusb_driver_uninstall()`, which owns
TinyUSB task deletion, descriptor cleanup, TinyUSB/DWC2 teardown and PHY release.
It never calls uninstall from the task being deleted. After at least 1000 ms
measured from **successful completion of uninstall**, the main loop calls
`tinyusb_driver_install()`. The off interval is nonblocking; the driver APIs
themselves are synchronous, and install can wait for its task to initialize.
Shutdown cancels a queued or waiting reset. Failure of either API marks the
component failed, logs the stage, and prevents automatic retry/reinstall.
Manual resets do not reserve an automatic recovery attempt.

No application frame is sent or replayed by this cycle. On success, a fresh
mount callback is required; a cached configured flag is insufficient. The
normal fresh-report readiness rules then apply. Diagnostic counters remain
cumulative so compare increments. The `status` entity reports `usb_resetting`
during the cycle and `usb_reset_failed` on driver failure (a persistence error
retains its existing status).

INFO messages prefixed `FULL USB @...` mark the request, uninstall
begin/completion, install begin/completion and any failure. Keep them with the
existing `EP0`, `BUS`, `CTRL`, `ENUM` traces and `trace_drops` counter.

After recompilation/upload through the user's normal ESPHome workflow, first
validate Reset USB stack on macOS, then repeat it on the PAC without changing
the firmware. A successful reinstall alone is not successful enumeration:
look for a new reset, SETUP reception/DMA progression, configuration and mount.
Do not combine this experiment with disabling DMA or delaying initial USB
activation. No upload, button press or PAC operation is performed by the agent.

## What is traced

The network logger records these messages at INFO, independently of
`raw_logging` (which still controls application-frame dumps only):

```text
BUS @... tud_disconnect OK; soft detach for at least 1000 ms
BUS @... tud_connect OK; waiting for host enumeration
BUS @... reset speed=...
ENUM @... GET_DESCRIPTOR device type=0x01 index=0 langid=0x0000 length=8
ENUM @... GET_DESCRIPTOR configuration type=0x02 index=0 langid=0x0000 length=9
ENUM @... GET_DESCRIPTOR string type=0x03 index=1 langid=0x0409 length=255
CTRL @... SETUP bmRequestType=... bRequest=... wValue=... wIndex=... wLength=...
ENUM @... mount (SET_CONFIGURATION accepted)
ENUM @... unmount
BUS @... suspend remote_wakeup=...
BUS @... resume
```

This is an illustrative sequence, not a hardware capture or a mandatory request
order. SET_ADDRESS and SET_CONFIGURATION appear as control SETUP requests
(`bRequest=05` and `09`). A mount means TinyUSB accepted a nonzero configuration;
it does not prove report 21 communication. A suspend is not by itself proof of a
cable removal. Timestamps are receive-time milliseconds since ESP boot, not the
later time when the main loop prints the queued message.

Five optional counters can be added to the existing `diagnostics:` block:

```yaml
diagnostics:
  device_descriptors:
    name: USB device descriptor requests
  configuration_descriptors:
    name: USB configuration descriptor requests
  string_descriptors:
    name: USB string descriptor requests
  bus_resets:
    name: USB bus resets
  trace_drops:
    name: Dropped USB diagnostic traces
```

The three descriptor counters count standard GET_DESCRIPTOR SETUPs delivered by
the DWC2 driver to TinyUSB, including attempts that fail later. They cannot count
packets the controller failed to receive or dispatch. They do not count the configuration callback
that TinyUSB also calls internally while processing SET_CONFIGURATION. Trace
drops count only diagnostic-queue loss and do not change protocol health.

## Compatibility with the actual linked stack

The implementation was checked against **esp_tinyusb 2.2.1**, **TinyUSB
0.21.0~6** and ESP-IDF 5.5.6, as resolved by the installed ESPHome 2026.11.0.

Unlike the Pico implementation, Espressif owns strong descriptor and mount/
unmount callback definitions in `descriptors_control.c` and `tinyusb.c`.
Defining Pico-style replacements would cause duplicate symbols. The port
therefore uses a GNU linker wrapper (`--wrap=dcd_event_handler`) to observe the
actual DCD SETUP events, then forwards the same event pointer and ISR flag to
the original dispatcher. This sees descriptor requests before the class driver
has opened and preserves Espressif's descriptor generation and control replies.
Its DWC2 interrupt dispatcher lives in a different translation unit, so the
external call is wrapped at link time. The built ELF must retain that call to
the wrapper; this is part of the build verification.

Mount/unmount use `tinyusb_config_t.event_cb`. The supported
`CONFIG_TINYUSB_SUSPEND_CALLBACK` and `CONFIG_TINYUSB_RESUME_CALLBACK` options
are enabled to receive the other two events through the same callback, without
overriding Espressif's strong symbols. Descriptor bytes, VID/PID/strings,
GET_LINE_CODING, SET_LINE_CODING and endpoint behavior remain unchanged.

The DCD observer can run in an interrupt. It only copies a bounded event to a
separate 64-entry FreeRTOS queue and increments counters using the explicit
ISR-safe critical-section API. Ordinary task snapshots use its corresponding
task API. Xtensa does not guarantee lock-free `std::atomic<uint32_t>` here;
it is not used for these ISR counters. There is no printing, parsing, waiting,
NVS access or application transfer in the observer. Full diagnostic queues drop
traces, while the original DCD event is always forwarded. The main loop prints
at most 64 queued traces per iteration. The existing packet queue and its
overflow protections stay independent.

This hook depends on the pinned internal DCD API. Recheck headers, linkage and
tests when upgrading TinyUSB; a passing PC enumeration on another stack would
not establish compatibility of that hook.

## Raw DWC2 / EP0 instrumentation

The subsequent macOS reconnect capture reaches SET_ADDRESS, device descriptors
(8/18 bytes), configuration descriptors (9/67 bytes), SET_CONFIGURATION and
mount. On the PAC, a reset is reported after reconnect but no DCD SETUP follows.
Those observations validate the higher-level hook with macOS, but do not prove
that the PAC sent no SETUP on the wire. In this DMA driver, the SETUP event is
emitted after the EP0 OUT setup-phase-done interrupt. The added instrumentation
observes the earlier hardware stage without changing DMA mode or EP0 handling.

During this investigation no additional YAML was needed. These detailed logs
now require the two development options above and DEBUG logging:

```text
EP0 USB IRQ observer registered
EP0 @... irq-before reset=1 +0ms active=... GINT=.../... DAINT=.../...
EP0 @... OUT ctl=... int=... size=... dma=... mask=...
EP0 @... IN ctl=... int=... size=... dma=... mask=...
EP0 @... core=... hw=... AHB=... USB=... DCFG=... DCTL=... DSTS=...
EP0 @... reset-after reset=1 +0ms ...
BUS @... class reset callback
EP0 @... poll reset=1 +...ms ...
```

`irq-before` snapshots are taken on raw USBRST, ENUMDNE, suspend, wakeup and OTG
interrupts, and on the first 32 EP0 IN/OUT interrupts per raw USBRST. SOF and
bulk endpoint interrupts are not logged. A single `IRQ trace limit reached`
message marks that deliberate cap; it is separate from `trace_drops`, which
counts queue loss. Bus/reset snapshots continue after the EP0 cap.

`reset-after` captures registers immediately after the original interrupt
callback returns for USBRST or ENUMDNE. The existing `BUS reset speed=0` is
TinyUSB's event at ENUMDNE (Full Speed), not a claim that enumeration completed.
The class reset callback is another marker: after a BUS reset it shows that the
TinyUSB task entered the application class reset. That callback can also occur
on configuration changes and stack deinitialization; it is not a separate
hardware reset counter or proof that the whole core reset finished.

Three main-loop snapshots are due at >=10, >=100 and >=1000 ms after USBRST,
rescheduled relative to ENUMDNE if it follows. They do not block; the `+...ms`
field reports actual elapsed time (saturated at 65535), not a guaranteed timer
deadline. Stop cancels pending snapshots. Registers are read sequentially, so
these are observations of a live controller, not an atomic hardware capture.
The ISR queues its snapshots after invoking the original handler: DCD events
generated within that handler may print first. Use capture timestamps and the
stage labels when comparing the sequence.

The IRQ observer uses `--wrap=esp_intr_alloc` because DWC2's call to
`dcd_int_handler` is in its own translation unit. Only the pinned registration
with source `ETS_USB_INTR_SOURCE`, flags exactly `ESP_INTR_FLAG_LOWMED`, and
encoded argument `0x0100` (device role 1, port 0) gets an observer callback. It
calls the saved callback exactly once with the saved argument and preserves
the allocation's source, flags, return handle and return code. Other calls,
including IRAM handlers and host/other-port registrations, pass through.
No flags, interrupt priority, clock, interrupt mask, EP0 register, PHY override,
DMA buffer or TinyUSB source is modified. Registration must produce the
`observer registered` line; its absence makes the raw IRQ instrumentation
inconclusive. This mechanism depends on the pinned port implementation and
must be rechecked on dependency upgrades. The interrupt API and non-IRAM
behavior are documented in the [ESP-IDF interrupt allocation guide](https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/api-reference/system/intr_alloc.html).

The observer uses ESP-IDF's `USB_DWC` register layout. It reads neither FIFO-pop
register `GRXSTSP` nor FIFO/DMA packet memory. It only reads status/configuration
registers, timestamps and queues snapshots; the original driver alone clears
W1C interrupt bits and arms EP0. There is additional timing overhead from
register reads and queue copies, so compare macOS and PAC with the same build.
The 64-entry trace queue now holds 108-byte entries (6912 bytes plus FreeRTOS
overhead, allocated at runtime); this is not reflected in the static RAM size.

Useful fields for comparing the two hosts:

| Field | Interpretation in the pinned DWC2 implementation |
|---|---|
| `active` | GINTSTS & GINTMSK sampled at IRQ entry; USBRST `0x1000`, ENUMDNE `0x2000`, OEPINT `0x80000`, IEPINT `0x40000`, suspend `0x800`, wakeup `0x80000000` |
| `GINT`, `DAINT` | Raw status / mask; EP0 OUT DAINT bit 16, EP0 IN bit 0 |
| OUT/IN `ctl` | EPENA bit 31, STALL bit 21, NAKSTS bit 17, USBAEP bit 15; EP0 MPS encoding is bits 0–1 |
| OUT `int` | XFRC bit 0, AHB error bit 2, setup-phase-done bit 3, back-to-back SETUP bit 6, setup-packet-received bit 15 (inspect the raw value even when not enabled in DOEPMSK) |
| OUT `size` / `dma` | SETUP count bits 29–30 and the current DMA address; compare reset-after and subsequent values with macOS, without reading the pointed-to buffer |
| `AHB`, `hw`, `core` | DMA enable bit 5, hardware architecture bits 3–4, and Synopsys core ID/revision |
| `DCFG`, `DCTL`, `DSTS` | Device address bits 4–10, soft disconnect bit 1, suspend status bit 0 and enumerated-speed bits 1–2, respectively |

An EP0 interrupt/setup flag with no DCD SETUP narrows the failure toward DWC2
handling. A correctly armed EP0 followed by no flags still does not prove the
host transmitted nothing: malformed/unreceived traffic requires a bus capture.
Masked pending flags, absent EPENA/USBAEP, STALL, unexpected DMA state or a
missing class reset callback provide more specific follow-up directions. Do
not change registers or disable DMA based solely on one snapshot.

## Historical test without restarting the PAC

1. Install the compiled diagnostic firmware through the existing programming/
   OTA workflow. Leave the three diagnostic/write/recovery flags as shown above.
   This development task compiles the image; it does not upload or press the
   button on a device.
2. First confirm on macOS that the new firmware logs device/configuration/string
   requests and mount. This checks the instrumentation against a reacting host.
3. Connect to the PAC. Keep network logs open and press Reconnect USB **once**.
   Save logs from before the press through the subsequent waiting period.
4. Interpret only the observed stage:

| Evidence after the soft reconnect | Bounded conclusion |
|---|---|
| Disconnect/connect succeeded; no bus reset or SETUP observed | No host enumeration attempt reached this device in the observed interval. Software reconnect may be insufficient for this PAC. |
| Bus reset, but no descriptor requests | The host reacted at bus level; standard enumeration did not advance to the observed descriptor stage. |
| Descriptor requests/control SETUPs, no mount | Enumeration started and stopped before TinyUSB accepted a nonzero configuration. Preserve request lengths, repeats and the last stage. |
| Mount, no application RX | Configuration succeeded; the next question concerns application exchange rather than USB enumeration. |
| Fresh report 21 | Reading has resumed; existing freshness/readiness rules still apply. |

Compare counter increments, not just cumulative totals from a prior macOS
session. Inspect `trace_drops` if the textual sequence seems incomplete. No
software trace can prove what the PAC electrically attempted but the ESP32
never received. This procedure does not automatically power-cycle the PAC or
send any recovery/setting frame.

## Restart ESPHome

The developer example also configures the native ESPHome `restart` button,
`Restart ESPHome`, as a diagnostic entity. It restarts the entire ESP32 and
ESPHome runtime. `Reconnect USB` performs a logical USB detach and reattach;
`Reset USB stack` uninstalls and reinstalls TinyUSB with a five-second manual
cooldown, independently of the persistent automatic restart budget. A full ESPHome restart can be used to observe whether the PAC
retains its active report; no particular report after restart is guaranteed.
Use these controls only while the gateway is idle. The native restart button is
not governed by the component's USB transaction guards or restart budget.

## Historical design evidence

The initial architecture review was performed on 24 November 2026 without an
ESP32 or PAC connected. The findings below preserve the scope of that review;
they do not independently establish a cause for earlier ESP32 failures. Sources
and pinned references are listed in [references](../../sources.md).

| Finding | Evidence and implication at review |
|---|---|
| Standard CDC has a different initial line coding | Pico driver analysis and installed TinyUSB `cdc_device.c`: default 115200/8N1 versus the captured seven zeros. This is a concrete difference; the necessity of zeros was not independently established by this port. |
| Standard descriptors differ | Pico descriptor source and HACF #505: generic macros add an IAD and use a different device class. Fidelity was a design reason, not proof that each difference independently prevents enumeration. |
| A 3-second TX timeout was too short | HACF #587 records USB completion after 13.587 s; #589 records 4.860 s and 4.250 s. This established premature cancellation on the Pico, not a universal host timing bound. |
| USB receipt is not application success | #594 reports an acknowledged group write without visible change, while individual masked writes worked. A newer matching state is needed for confirmation. |
| `41 21` is not a safe poll | #589 and upstream REPRODUCTION/VALIDATION describe a return to Hello, including truncated page 25. It must not be interpreted as a routine 21 poll. |
| Framing assumptions were incomplete | The Pico firmware's FA-only counter misses local FF-FD21; the upstream Python raw reader accepts both. Header-like energy payload bytes are not independent reports. |
| A guessed CRC was wrong | The CRC8-DARC hypothesis fits one Hello but not the 112-byte public 22; additive complement fits both. The public 22 is a regression fixture. |
| Host enumeration can depend on PAC boot | Issue #3 reports an AquaAIR that did not enumerate on hotplug but did after a power cycle. This is installation-specific evidence. |
| Cable and power problems exist | HACF #612 reports a cable working on a PC but not the PAC. Supply current and ESP32 Wi-Fi peaks remained a hardware question. |
| Other pages are not safe periodic telemetry | RD13 #619 reports startup-only data and page 4A lockups during refresh attempts. |

The review also identified possible conflicts between native USB and an ESP32
console, host component or pin assignments. Those conflicts were verified against
the installed stack, but were not established as explanations of other people's
failures. Speculative Modbus/pong exchanges were not treated as a validated
initialization sequence. See the [report-transition investigation](../report-transitions/README.md)
for the related experiments and limitations.

## Community provenance

Alexandre's USB emulation and tiagfernandes' public descriptor/capture evidence
underlie the adapted T.One personality. Yakov / yakovpakhomov's upstream
AquaAIR report provides independent boot-only enumeration and clock-loss
observations, not validation of this ESP32 port. Yanis / arreus reports cable
sensitivity on an earlier gateway. See [sources](../../sources.md) for the
original reports and pinned implementation; these observations do not establish
one universal cause for enumeration failures.
