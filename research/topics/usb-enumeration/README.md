> **Current installation procedure — T.One AIR and AquaAIR:** switch off the

Current tooling note: the manual soft reconnect/full-stack reset buttons and
descriptor/CDC counter entities described in historical trials below have been
removed. Timestamped SETUP, descriptor, CDC and EP0 traces remain available.
> PAC’s electrical supply, wait 5 minutes, connect the ESP32-S3 to the PAC, then
> restore PAC power. This is currently the only known procedure that ensures a
> correct initial USB-host state. It is not needed for subsequent OTA updates.
> The investigations below document earlier trials; they do not establish the
> underlying cause. Finding a reliable alternative is tracked in [TODO](../../../TODO.md).

> **Archived USB investigation.** Current activation and names are documented in
> [developer tools](../../../docs/development.md). Detailed IRQ/EP0, SETUP and raw frame
> captures now require both `developer_mode: true` and `raw_logging: true`, plus
> DEBUG logger level. With tracing disabled, IRQ registration uses the original
> driver handler directly. Earlier DMA descriptions below are historical.

> **Historical investigation context:** The component is configured for DWC2
> Slave/IRQ mode (DMA disabled). RXFLVL interrupts include a `FIFO` log with
> `GRXSTSR`, a non-popping peek of the first queued receive status. The driver
> alone reads GRXSTSP and FIFO data. This snapshot is bounded by the existing
> 32-event per-reset IRQ trace cap, can observe only the first status at each
> IRQ entry and does not prove what happened electrically. The earlier DMA
> descriptions below document the preceding experiment; DMA register contents
> have no meaning as active transfers in this build. Later AIR results are in
> [validation](../../validation/validation.md); this is not a new request to repeat the trial.

# USB enumeration investigations

## Native CDC receive experiment — 13 December 2026

[`usb-cdc-acm-experimental.yaml`](usb-cdc-acm-experimental.yaml) is a standalone
ESPHome **2026.11.0** experiment using the built-in `tinyusb` and `usb_cdc_acm`
components. It uses the reference ESP32-S3 board, 16 MB flash, octal 80 MHz PSRAM
and native USB pins, without loading `aldes_usb` or any project package. Its
original AldesConnect identity is `0483:5740`, manufacturer `STMicroelectronics`,
product `STM32 Virtual ComPort` and serial `00000000001A`, with language `0409`
and `bcdDevice` `0200`. It requests Slave/IRQ mode with DMA disabled.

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

The experiment was installed and its encrypted API responded on the reference
AIR gateway. No positive native-CDC frame-reception result was supplied in this
conversation. The positive frame report below concerns the normal custom
transport; it must not be attributed to this native CDC experiment. No bus-level
capture was supplied, so no cause for native CDC reception behavior is established.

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
enumeration problems. AquaAIR, all T.Flow variants, InspirAIR and other equipment
remain to be qualified with the new identity; their earlier hardware results
used the previous identity. Current behavior is defined in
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
| Other profiles/models | No hardware validation of this LINE_CODING standardization on AquaAIR, Discovery, InspirAIR or other T.Flow variants. SET retention outside the previously reported T.Flow installation has software coverage only. |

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

Share observations and ideas in the [USB connection discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/3).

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

## Test without restarting the PAC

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
