# Architecture and operating invariants

This document describes the current component and the constraints that changes
must preserve. For installation and user-visible behavior, see [installation](installation.md)
and [usage](usage.md). For byte-level mappings, observations and their evidence,
start with the [protocol research guide](../research/reports/README.md).

## System boundaries

The PAC is the USB host. An ESP32-S3 acts as the Connect Box USB device, decodes
the PAC's messages and exposes observations and controls through ESPHome's native
API. Home Assistant is an API client; it is not in the USB data path. USB startup,
reception and command handling do not depend on a Home Assistant connection or log
subscriber. The reference board uses ESP-IDF and owns native USB on GPIO19/20;
serial flashing uses the separate USB/UART connection.

The component has three mutually exclusive build-time profiles:

| Profile | Adapter | Responsibility |
|---|---|---|
| `TONE` | `AldesUSB` | T.One AIR/AquaAIR session, decoding, entities, commands, acquisition and bounded recovery. Model selection is explicit. |
| `DISCOVERY` | `DiscoveryUSB` | Raw transport observation and diagnostics for exploring other equipment. It does not instantiate the T.One session or application controls. |
| `TFLOW` | `TFlowUSB` | Experimental passive T.Flow capture/decoding and readings; no T.One session or application TX. Hardware unqualified. |

All profiles share the USB transport and device descriptors. Discovery does not
provide automatic model detection or establish compatibility with another device.
See [Discovery](discovery.md) for capture and export behavior.

```text
PAC USB host
    ↕ native USB
TinyUSB class driver and bounded event queues       shared transport
    ↕
T.One session/controller OR Discovery adapter OR T.Flow reader (build-time selection)
    ↕                                   ↕
ESPHome entities / native API       ESPHome diagnostics and capture logs
    ↕
Home Assistant
```

Key implementation files:

| File | Role |
|---|---|
| `components/aldes_usb/__init__.py` | ESPHome schemas, validation, entity registration, build flags and USB dependencies. |
| `usb_descriptors.h`, `usb_transport.cpp` | USB identity, class driver, transport, event and trace queues. |
| `protocol.h`, `protocol.cpp`, `secondary.h`, `schedule_format.h` | T.One framing, decoding, command construction and session state. |
| `aldes_usb.h`, `aldes_usb.cpp` | ESPHome adapter, entity publication, acquisition, persistence and recovery. |
| `discovery.h`, `discovery.cpp`, `usb_diagnostics.cpp` | Discovery adapter and shared USB diagnostics. |
| `tflow_protocol.h/.cpp`, `tflow.h/.cpp` | Experimental passive T.Flow framing, decoding and publication. |
| `packages/`, `firmware/` | Reusable configurations and published model/zone variants. |

Paths in the table are relative to the repository's `components/aldes_usb/`
directory except where a top-level directory is named. See [development](development.md)
for building and testing.

## USB transport and ownership

The component uses ESP-IDF's `esp_tinyusb` and a custom application class driver.
The USB descriptors and CDC behavior reproduce the expected device personality;
the generic ESPHome USB components do not provide all required identity and class
behavior. TinyUSB owns standard control handling, PHY and task lifecycle; the
project supplies its class callbacks and application transport. It does not fork
the ESPHome or TinyUSB stack. The driver opens the control and data interfaces
separately so both are associated with the class driver. The implementation and
the [USB investigation](../research/topics/usb-enumeration/README.md) provide the
descriptor details and evidence.

The TinyUSB callback copies received packets and transport events into a bounded
32-entry queue and rearms reception. It does not run the application parser,
ESPHome callbacks, network logging or persistent storage. The ESPHome loop drains
events, processes frames, advances the controller and publishes entities. USB IN
submission is deferred to the USB task; only one transfer owns its staging buffer.
USB tracing uses a separate bounded queue, so losing diagnostic traces does not
itself invalidate received PAC data.

Events carry a receive timestamp and USB generation. A reset changes the generation:
old events and deferred sends cannot authorize new-session actions. Queue loss,
receive errors, invalid frames and disconnects invalidate the relevant session
evidence. A suspended device is treated as unmounted. Timers use the same monotonic
millisecond clock as receive events and use rollover-safe unsigned differences.

For Discovery, application transmission is disabled at both transport submission
and deferred submission. `USE_ALDES_USB_DISCOVERY` overrides the T.One transmission
define. Standard USB enumeration and class-control responses still occur; Discovery
is an emulated device, not a passive electrical tap. It preserves packet boundaries
and observed old-generation events in capture output and does not load T.One
recovery or restoration journals.

## Framing, reports and session state

The experimental [T.Flow profile](tflow.md) has its own `tflow_protocol` framer,
decoder and `TFlowUSB` adapter, independent of T.One sessions and NVS journals.
It shares transport/capture helpers with Discovery but does not change Discovery's
generic capture contract. `USE_ALDES_USB_TFLOW` overrides application TX in both
submission paths. Events also carry a pre-enqueue continuity number. T.Flow checks
RX/rearm/overflow counters even without new events, invalidates on loss, and logs
the queued backlog without decoding until it drains. Diagnostic trace loss alone
does not invalidate readings. See [availability](tflow.md#freshness-and-transport-losses).

The T.One framer assembles USB packets into bounded application frames. It checks
signature, declared length, terminator and additive checksum before decoding. A
short packet or zero-length packet ends a USB transfer: an incomplete frame is
discarded at that boundary. Incomplete frames also expire after 1.5 seconds. The
framer handles a new valid frame at a packet boundary without treating arbitrary
header-like bytes inside an invalid payload as a separate observation.

`Session` holds real observations, the active report, write readiness and the
current transaction. Report `0x21` supplies the ordinary zone and mode state;
other reports supply energy and optional technical data. A mounted bus alone is
not enough to authorize writes. A current, trusted `0x21`, transport readiness,
healthy persistence, valid mode and limits, and absence of conflicting work are
also required. Detailed report layouts and confidence levels belong in
[research/reports](../research/reports/README.md), not in a second mapping here.

At a clean startup, a fresh `0x21` can establish write readiness. After a genuine
fault, fresh observations must re-establish stability; the recovery path uses three
valid `0x21` reports. Normal navigation on a stabilized connection and an
acquisition departure have their own readiness checks. `Data available` reports
recent valid traffic, while `Writes available` also includes the write and
transport guards; neither should be substituted for the other.

## Settings transactions

One controller arbitrates ordinary settings, recovery, acquisitions, manual
controls and K1 restoration. It does not queue or automatically replay ordinary
user settings. Commands are constructed for the requested field and admitted
only against current state. The settings path distinguishes:

1. **USB pending:** the command is admitted and awaits USB completion, with a
   90-second delivery deadline.
2. **Awaiting readback:** USB completion is not application confirmation. A newer
   matching `0x21` after delivery is required, with a 60-second readback deadline.
3. **Confirmed or uncertain:** a matching report confirms the setting; timeout,
   transport failure or disconnect can leave it unconfirmed or delivery unknown.
   No ordinary setting is automatically resent.

The adapter may project an accepted target or mode into the affected climate or
select while the transaction is pending. This is presentation only: real reports
remain separate and alone govern admission, limits and confirmation. Failure or
expiry publishes the real observation or a cached rollback, then normal freshness
rules apply. Sensor measurements are not optimistic. **Last message** provides
human-readable feedback; **Last command result** exposes transaction status.

Zone Off uses the zone's special zero setting. Reactivation is an explicit request
to restore a confirmed nonzero target saved in ESPHome preferences, subject to
current mode and limits. It never sends a target at boot. An incompatible global
mode, missing memory or an out-of-range target causes refusal. Preferences can be
flushed later, so a software restart test does not establish abrupt-power-loss
durability.

## Acquisition and return to normal operation

T.One packages request energy at a 15-minute interval. Technical reports are
available through developer actions; periodic technical acquisition is opt-in.
The controller follows the report actually received rather than assuming an ACK
selects a specific destination. It serializes navigation with ordinary settings
and limits manual access to six controls or six minutes. Technical monitoring has
a configurable duration and attempts a return; the PAC's response is not
guaranteed. See [technical readings](usage.md#technical-readings-and-actions) for
the exposed actions.

A manual request can wait up to six minutes for a stable `0x21` before departure;
it needs three valid reports and the shared five-second ACK spacing. Setting
requests can cancel a waiting acquisition when safe. Navigation uses at most six
controls or six minutes, and each ACK has a 90-second USB delivery and 180-second
observation deadline. The energy excursion has a 180-second overall limit and
stops on an unexpected page. These are client limits, not PAC timing guarantees.

Technical monitoring starts its configurable 1–60 minute interval on the first
valid `0x24`. An exit attempt follows the interval or an explicit resume request;
the 90-second exit-initiation window does not override the transaction and journal
guards. Periodic technical polling is opt-in and can cause frequent real K1
changes: a 15-minute interval allows up to 96 variations plus 96 restorations per
day. Acquisition results can be partial and the return is not guaranteed.

An AIR technical excursion may require a temporary K1 variation to return to
ordinary observations. Before submission, the controller requires suitable
current K1, global mode, effective limits, transport and persistence, and commits
the original and temporary targets to a journal. It rechecks evidence after the
commit. Restoration is conditional on fresh observations still matching the
temporary target and mode; a different observed target is preserved. An uncertain
already-submitted restoration is not blindly replayed, including after reboot.
The protocol has no conditional write, so an external change during transmission
or to the exact temporary value cannot always be distinguished. AquaAIR automatic
temporary return is not supported.

## Availability and persistence

Live zone, mode, clock and technical readings depend on the appropriate current
report, freshness and trusted USB session. For `0x21` and `0x24`, freshness is
60 seconds; technical values also become unavailable on exit. Energy, costs,
vacation dates and selected configuration observations retain their last valid
value across page changes and connection loss while the gateway runs. They are
not restored from Home Assistant history after a gateway restart. The
[entity catalogue](entities.md) lists the detailed publication rules.

`Data available` uses 100 seconds for the slower report `0x20` and 60 seconds
for other reports; it is not the write-readiness predicate. Observed PAC limits
are persisted only when a configured identity and model bind them; YAML fallbacks
and built-in limits are not cached as observations. ESPHome preferences can defer
flushing remembered climate targets. `0x24` measurements and retained energy,
cost, date, schedule and tariff values are not periodically stored in device flash.

Persistent data has distinct purposes:

- Confirmed nonzero zone targets support explicit individual reactivation.
- Coherent PAC temperature limits may be cached only with the configured
  `pac_identity` and model; it is an installer-provided identity, not automatic
  serial verification. Effective limits use PAC observations, the bound cache,
  YAML fallbacks and built-in limits in that order.
- Recovery and USB restart reservations limit retries across restarts. An
  unfinished recovery episode cannot be extended by rebooting.
- The K1 journal supports constrained reconciliation of a temporary return; it is
  not a persistent desired-state queue.

Home Assistant Recorder manages its own history. The component does not delete it
or periodically persist raw telemetry as a replacement for Recorder. Wi-Fi and API
credentials are managed by ESPHome separately from the Aldes controller data.

## Recovery and update boundaries

Automatic application recovery is limited to fresh reports `0x20`, `0x25`, `0x26`,
`0x27` and `0x28`, with durable reservations before sending: at most one per page,
five per episode, ten per hour and a ten-minute episode limit. Unsupported pages, stale evidence, persistence failure or a
transport fault block the relevant action. After an uncertain transfer, the
component stops the USB stack rather than clearing only a software busy flag. A
bounded restart can follow; it never replays the uncertain setting. A failed stack
shutdown marks the component failed. Manual developer reset has a separate
cooldown and does not consume the automatic restart budget.

The Web firmware's HTTP update entity is provided by ESPHome's updater, outside
the Aldes command arbiter. It does **not** check for an active command,
acquisition or K1 restoration. A restart during an operation can leave its result
uncertain; the K1 journal remains subject to the reconciliation rules above.
Native OTA and manual restart likewise must not be assumed to serialize with Aldes
operations.

## Verification boundaries

Native tests exercise protocol/session behavior, the USB driver and the ESPHome
adapter with test doubles. Schema, package and firmware build checks cover the
configuration boundaries; see [development checks](development.md#checks-without-device-access).
These tests establish behavior within their simulated or build scope, not physical
USB timing, power behavior or compatibility on every PAC. Hardware observations
and their limits are recorded in [compatibility](../README.md#hardware-and-compatibility) and
[research validation](../research/validation/validation.md).
