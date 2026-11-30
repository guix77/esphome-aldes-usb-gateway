# Technical analysis and architecture

Current application acquisition: see [automatic acquisition](automatic-acquisition.md).
Current primitive tools and opt-in USB instrumentation: see [development](development.md).
The historical research notes below describe the original design; the automatic
controller now owns secondary/energy excursions and a durable K1 return journal.
Hardware observations are maintained in [validation](../research/validation/validation.md).

Research and first software validation: 24 November 2026. No ESP32 or PAC was
connected during development. The target installation is a T.One AIR with
three outlets; component configuration permits any documented K1–K6 subset.
Pinned sources and links are listed in [references](references.md).

## Why a custom class driver

The working Pico firmware supplies literal descriptors and an application class
driver through `usbd_app_driver_get_cb()`, with `CFG_TUD_CDC=0`. Its USB identity
is the captured STM32 ConnectBox, not a generic composite CDC device:

| Property | Observed value |
|---|---|
| VID / PID | `0483:5740` |
| bcdUSB / bcdDevice | `0200` / `0200` |
| Device class/subclass/protocol | `02 / 02 / 00` |
| Configuration | 67 bytes, two interfaces, no IAD, `C0`, 100 mA |
| Interface0 | CDC control `02/02/01`, notification `82`, interrupt8, interval16 |
| Interface1 | CDC data `0A`, OUT01 bulk64, IN81 bulk64 |
| Strings | `STMicroelectronics`, `STM32 Virtual ComPort`, `00000000001A`, lang0409 |
| GET_LINE_CODING | seven zero bytes |

SET_LINE_CODING receives seven bytes into a separate buffer, leaving the GET
reply unchanged. SET_CONTROL_LINE_STATE and SEND_BREAK complete their status
stage. Other class requests stall. Standard requests stay in TinyUSB's USB
core. The notification endpoint is opened but no speculative notifications
are emitted. Bulk IN needs no DTR gate.

Both interfaces are opened separately. Without an IAD and with built-in CDC
disabled, consuming both in one `open()` can leave interface1 unassociated in
TinyUSB's interface-to-driver map. The upstream code explicitly documents this
otherwise silent control-request stall.

## What failed, and what is not established

The evidence does not establish that all earlier ESP32 failures had one cause.
No controlled ESP32 A/B capture is available in the reviewed references.

| Finding | Evidence and implication |
|---|---|
| Standard CDC has a different initial line coding | Pico driver analysis and installed TinyUSB `cdc_device.c`: default 115200/8N1 vs the captured seven zeros. A concrete incompatibility; necessity of zeros is not independently proven by this port. |
| Standard descriptors differ | Pico descriptor source and HACF #505: generic macros add an IAD and use a different device class. Identity fidelity is justified; it is not proof that every difference independently prevents enumeration. |
| A 3-second TX timeout was too short | HACF #587 records USB completion after 13.587 s; #589 records4.860 s/4.250 s. An established cause of premature cancellation on the Pico. Retain90 s; do not confuse host polling delay with firmware malfunction. |
| USB receipt is not application success | #594 reports an acknowledged group write without visible change, while individual masked writes worked. A new matching state is required. |
| `41 21` is not a safe poll | #589 and upstream REPRODUCTION/VALIDATION describe a return to Hello, including truncated page 25. Use it only to enter an explicitly enabled, bounded technical excursion; never as a periodic 21 poll. |
| Framing assumptions were incomplete | Pico firmware's FA-only counter misses local FF-FD21; upstream Python raw reader accepts both. The embedded framer follows the latter. Header-like energy payload bytes are not independent reports. |
| A guessed CRC was wrong | The CRC8-DARC hypothesis fits one Hello but not the112-byte public22; additive complement fits both. The public22 capture is a regression fixture here. |
| Host enumeration can depend on PAC boot | Issue #3 reports an AquaAIR that did not enumerate on hotplug but did after a power cycle. This is installation-specific, not a rule for all PACs. |
| Cable/power problems exist | HACF #612 reports a cable working on PC but not PAC. Supply current and ESP32 Wi-Fi peaks remain a hardware question; firmware cannot prove one-cable reliability. |
| Other pages are not safe periodic telemetry | RD13 #619 reports startup-only data and page 4A lockups while trying to refresh. Automatic traversal is now explicitly opt-in; see the acquisition guide for guards and limits. |

An ESP32 standard-CDC attempt can additionally collide with the native console,
USB host component or pin usage. Those are architectural conflicts verified
against the installed source, not retroactively established explanations of
other people's failures. Earlier forum summaries also describe speculative
Modbus/pong exchanges; successful USB transfer did not make them a validated
initialization sequence. No such commands enter this implementation.

## ESPHome and ESP-IDF reuse

The installed ESPHome is 2026.11.0. Its `tinyusb` component uses
`espressif/esp_tinyusb`2.2.1 and the default IDF task configuration. The class is
`final`; its descriptor setters cannot configure all required device-class and
version bytes, and its final validation requires a built-in class component.
`usb_cdc_acm` wraps the built-in CDC class and ring-buffer UART path; changing
line coding callbacks does not replace the initial GET response.

Consequently this component reuses **esp_tinyusb directly**, including PHY
initialization, its FreeRTOS task, descriptor/string callbacks, USB core, DWC2
driver and shutdown API. It does not fork or patch ESPHome, IDF or TinyUSB.
The small class driver is adapted from the working Pico implementation.
The wrapper is pinned to 2.2.1 and TinyUSB to 0.21.0~6, the versions actually
resolved by the installed build. The four-argument Pico transfer call becomes
the five-argument API in this TinyUSB revision (`is_isr=false`).

The class driver owns the native USB PHY on GPIO19/20. YAML validation rejects
USB host, native tinyusb/CDC/keyboard components, USB console backends and
explicit use of those pins. `logger.hardware_uart: UART0`, `baud_rate: 0`
keeps network logging available without a native USB console. No USB-serial
JTAG console is needed or enabled by the example.

USB is installed at ESPHome BUS setup priority, before Wi-Fi association.
Unlike the Pico's blocking CYW43 initialization, the ESP32 USB worker can run
independently of later ESPHome setup and network activity. Association, API
clients and log readers have no role in receiving or decoding PAC data.
Exact enumeration timing still requires a hardware capture.

## Small ownership model

1. **TinyUSB task:** owns class-driver endpoints and transfer staging. OUT64
   completion copies into a 32-entry FreeRTOS queue and immediately rearms OUT.
   No parser, logger, NVS write or ESPHome callback runs there. Buffers are
   static, aligned internal data; settings fit in one 88-byte IN transfer.
2. **ESPHome loop:** drains packets with their receive time and bus generation,
   validates frames, runs the pure session state machine, publishes entities
   and commits bounded-recovery reservations. IN submission is deferred to the
   USB task with `usbd_defer_func`; only one request owns its buffer at a time.
3. **Pure C++ protocol:** has no ESP-IDF or ESPHome dependency. Command builders,
   framing, report layouts and state transitions are tested on the host under
   ASan/UBSan. The actual class-driver source is also compiled with a fake HAL.

Bus reset changes the generation; old packets and deferred sends cannot become
new-session data. Queue loss or RX errors discard buffered packets and
invalidate observations. Bad framing/checksum invalidates the current session
until new complete reports rebuild confidence. Suspend is treated as unmounted
because a bus-powered board without VBUS monitoring may otherwise retain a
misleading mounted state after cable removal. Electrical detach detection is
still part of hardware qualification.

## Timing and guards

| Bound | Rationale |
|---|---|
| Short USB packet/ZLP ends a transfer | Incomplete frames are discarded; they cannot swallow the next complete report. |
| 1.5 s incomplete-frame expiry | Conservative resynchronization boundary, matching the upstream freshness guard for recovery; not a new PAC timing specification. USB packets of one transfer should arrive much closer together. |
| 60 s report freshness | Upstream reader bound, retained independently of logging/network. |
| Write readiness | One fresh 21 at clean startup; three after genuine faults; one after normal navigation on a stabilized connection. Acquisition departure still requires three. |
| 90 s USB receipt | Upstream experimentally justified host polling allowance, no resubmission. |
| 60 s readback after receipt | Up to three nominal20 s report cycles; timeout means unconfirmed, never an optimistic success. Needs measurement on this target. |
| No fixed45 s cooldown | That was an observation/UI guard. A serialized request remains pending until post-delivery matching readback or expiry. Removing it does not shorten USB or freshness guards. |
| Recovery on a page at most 1.5 s old | Retains upstream send guard; uses actual RX timestamp, not a log-file timestamp. |
| Five controls per episode, ten/hour, ten-minute episode | Only 20/25/26/27/28 can reserve one attempt each. Three 21 reports finish the episode; unknown pages/failures stop recovery. |
| USB restart after 30 s, at most three per hour | Counterpart of usbguard; restarts an explicitly stopped stack, not a running but quiet PAC. No settings or recovery frame is replayed. |

Recovery masks, attempt counts and USB restart counts are committed to NVS
before transmission/restart. They survive reset. No trusted clock is assumed:
restored hourly counts are held for a full hour of new uptime. An unfinished
episode found at boot is blocked: its previous ten-minute deadline cannot be
verified. Three fresh 21 reports can clear that episode; rebooting cannot extend
it. Hourly counters reset after one uninterrupted hour, but that does not clear
an unfinished blocked episode. Already-reserved pages remain used.
This conservative behavior can require intervention; it prevents reboot loops
from becoming a blind navigation retry mechanism. NVS failure disables TX.

User settings are intentionally never persisted as a desired state or queue.
Ordinary user settings are never reconciled. Only the explicit temporary K1 return has a durable restoration journal. The authenticated
ESPHome API replaces TCP AUTH/ARM/SEND/STOP: a validated API action authorizes
one bounded send, and the request is consumed immediately. The Pico's TCP
arm expiry and monotonically increasing transport IDs are not retained as a
second remote protocol because there is no companion connection to police.

The adapter maintains a presentation-only cache of the last valid observed
setpoints and Air/ECS modes. One shared control-display projection overlays the
accepted command during USB_PENDING and AWAITING_READBACK. It is applied only to
the affected native climate/select publications, never to Session::report or any
protocol input. Measurements and diagnostics retain their actual availability.
Terminal transactions publish their real readback or cached rollback immediately,
before recovery can start another transaction. Subsequent publications resume the
normal freshness rules, including unavailability when no current report exists.
The cache and requested display are volatile and never authorize transmission.

On timeout or a transfer error, the component uninstalls TinyUSB. The wrapper
stops its task, calls `tusb_deinit()` and destroys the PHY, removing pending
controller data. Clearing a software busy flag alone would be unsafe. A failed
shutdown is fatal to the component and requires physical investigation. Even
a successful cancellation cannot undo partial receipt; its result stays
`delivery_unknown_no_retry`.

## Validation limits

The design initially had no ESP32/PAC proof. Subsequent AIR hardware trials are
recorded in [validation](../research/validation/validation.md); the [compatibility matrix](compatibility.md)
is the current statement of support. AquaAIR, cooling, K4–K6, other boards and
arbitrary electrical/power-loss behaviour are not inferred from AIR success.
The implementation favors an observable blocked state over an invented fallback.

Protocol timing in the adapter uses esp_timer_get_time()/1000, matching the RX
event clock rather than assuming ESPHome millis() has the same origin. Expiry
and publication sample after RX draining; no pre-drain snapshot may age newly
received records. All intervals retain uint32 modulo subtraction for rollover.

Manual developer USB stack resets do not consume the persisted automatic USB
restart budget. They require an idle component, healthy persistence and no
automatic restart waiting, and have a five-second volatile cooldown between
accepted requests. Application-page recovery reservations remain unchanged.

## Acquisition controller invariants

The existing adapter owns the shared acquisition phase, deadlines, observed-page
navigation, monitoring and durable K1 return. It intentionally retains its tested
structure for v0.1.0. Protocol complexity includes uncertain ACK destinations,
slow host polling, hybrid reports and distinguishing USB receipt from application
readback. Its implementation uses coupled adapter state because all traffic must
share transport ownership, NVS reservations and current evidence.

- Receive events drain before deadlines, eligibility and deferred submission.
- One ordinary write/ACK/acquisition/return owns the transport; requests are consumed once.
- A generation change invalidates old observations and deferred work.
- Acquisition follows the report actually received, with bounded access budgets.
- A fresh 24 and mode/limits authorize K1 return; the journal commits before TX.
- Restoration requires matching current temporary value and mode; external changes win.
- An uncertain restoration is never a blind settings retry, including after reboot.
- Live 24 publication ends immediately on exit; retained counters/configuration use different rules.

The [acquisition guide](automatic-acquisition.md) and [entity data policy](data-policy.md)
provide the current transitions, bounds and failure behaviour. Pure protocol tests
and adapter tests with a fake USB/preferences environment provide regression
coverage without turning hardware observations into simulated proof.

## Compilation-time adapter selection

`profile: TONE` (default) instantiates the existing AIR/AquaAIR adapter, with its
session, pure protocol and unchanged acquisition/restoration controller.
`profile: DISCOVERY` instantiates `DiscoveryUSB`, which consumes transport events
without linking its behaviour to a PAC report. Only one component instance and
one event/trace consumer are allowed. No runtime protocol registry or equipment
autodetection is introduced.

Transport implementation and descriptors remain shared. The trace-formatting
function formerly inside AldesUSB is now a shared helper; its content and bounded
USB instrumentation remain available to T.One. T.One's raw-frame logging and
tracing gates are unchanged. Discovery always enables transport instrumentation.

Application transmission is fail-closed at compile time: T.One code generation
explicitly defines `USE_ALDES_USB_APPLICATION_TX`; without it `usb::submit` and
its deferred callback refuse. `USE_ALDES_USB_DISCOVERY` always overrides that
permission. This lock has no runtime setter and survives USB stop/start/reset.
Enumeration/control EP0 responses remain available. Discovery has no T.One NVS
load, command API, framer, acquisition or K1 reconciliation path.

RX events already carry timestamp, generation and up to64 raw payload bytes.
Discovery logs them directly, retaining queued old generations and invalid
application data instead of applying T.One's conservative gap/generation filters.
Neither adapter logs or parses inside the timing-sensitive USB callback.
See [Discovery capture limits and export](discovery.md).
