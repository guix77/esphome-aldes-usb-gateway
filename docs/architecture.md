# Architecture and operating invariants

This document describes the current component and the constraints that changes
must preserve. For installation and user-visible behavior, see [installation](installation.md)
and [usage](usage.md). For byte-level mappings, observations and their evidence,
start with the [protocol research guide](../research/reports/README.md).

## System boundaries

The PAC is the USB host. An ESP32-S3 acts as a USB device, decodes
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
| `TFLOW` | `TFlowUSB` | Experimental T.Flow capture/decoding, readings and explicit native commands; no T.One session or automatic TX. Limited community hardware feedback; see [T.Flow limits](tflow.md). |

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
| `tflow_protocol.h/.cpp`, `tflow.h/.cpp` | Experimental T.Flow framing, decoding, command encoding, transactions and native entities. |
| `packages/`, `firmware/` | Reusable configurations and published model/zone variants. |

Paths in the table are relative to the repository's `components/aldes_usb/`
directory except where a top-level directory is named. See [development](development.md)
for building and testing.

## USB transport and ownership

The component uses ESP-IDF's `esp_tinyusb` and a custom application class driver.
All profiles and models use ESPHome's standard USB identity: VID/PID `303A:4001`,
manufacturer and product `ESPHome`, and the ESP32 MAC address as a 12-character
lowercase hexadecimal serial number without separators. The custom CDC descriptor
layout, endpoints, `bcdDevice` (`0200`) and Slave/IRQ mode (DMA disabled) remain
in use. The generic ESPHome CDC components are not loaded.
Reception with this identity has been confirmed by the owner on one T.One AIR;
AquaAIR, T.Flow, InspirAIR and other equipment remain to be qualified with it.
On that AIR installation, USB identity changes by OTA also resumed reception
without restarting the PAC; this does not qualify cold-start behavior.
See the [identity validation record](../research/validation/validation.md#esphome-usb-identity--13-december-2026).

All profiles start with TinyUSB's standard LINE_CODING, `00 C2 01 00 00 00 08`
(115200 baud, one stop bit, no parity, eight data bits). A class
`SET_LINE_CODING` request with `wLength == 7` updates the retained seven bytes
only at `CONTROL_STAGE_ACK`; subsequent `GET_LINE_CODING` replies return them.
SETUP and DATA do not update the reply. USB reset/reinstallation does not reset
this RAM value; an ESP32 reboot restores the initial value. No YAML option or
nonvolatile storage is involved. Standard control replies do not authorize
application commands. See the [LINE_CODING evidence and limits](../research/topics/usb-enumeration/README.md#line-coding-standardization--13-december-2026).

TinyUSB owns standard control handling, PHY and task lifecycle; the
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

T.One session behavior is described below. T.Flow uses a separate framer and
adapter; see [T.Flow transport](#tflow-transport),
[transactions](#tflow-transactions) and [availability](#tflow-availability-and-errors).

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
controls and K1 restoration. A bounded RAM-only intention layer covers ordinary
settings during normal contention: six zone slots (temperature or individual
Off/restore), one Air slot, one DHW slot and one vacation slot (program or clear).
The newest valid intention for a field replaces only its unsent predecessor,
keeping that field's position among other waiting fields. Every new intention
expires absolutely 90 seconds after reception; loops, reports and confirmation of
other settings never renew it. An explicit replacement has its own reception time.
Already-observed and already-in-progress settings do not create duplicate writes.

Waiting is allowed behind ordinary transactions, queued USB events and the normal
periodic energy excursion, not through recovery, technical monitoring/navigation
or K1 restoration. Existing safe acquisition-wait interruption remains available.
Waiting settings take priority over starting a new periodic acquisition. An
engaged energy cycle keeps its existing return sequence; waiting never changes
navigation, recovery budgets or K1 handling. USB loss/reset, receive discontinuity,
stale context, recovery needs and uncertain ordinary results cancel unsent work.
The single known checksum race after confirmed USB delivery may retain waiting
intentions only while the original transaction can restore aptitude by readback.
Neither intentions nor their deadlines survive reboot.

Each intention retains an observation baseline. A relevant external target, mode
or vacation-date change cancels it, even if a later report returns to the old value.
Confirmed changes from our own predecessor are accounted for separately, including
an Air-mode command followed by zone targets. Unrelated external zone changes do
not cancel independent requests. Matching values cannot prove who changed them;
the protocol has no conditional write or origin identifier.

Frames are reconstructed at dispatch, with fresh `0x21`, current transport,
generation/events, persistence, mode, zone state, effective limits and vacation
date checks. A queued mode may inform initial target validation but never authorize
dispatch before that mode is observed. Off/restore remains an explicit semantic
request; it does not save an optimistic target for later restoration. A combined
zone mode + explicit target is one intention in the same zone slot: the target
wins over remembered values, while the requested Heat/Cool mode must agree with
the global mode. An explicit target alone can reactivate an individually stopped
zone when the global air mode is active. Global mode is never changed by a zone
request. Mode-only restoration still requires a valid observed/remembered target;
without one, the user must supply a target in HA. Off + target is refused. All
paths retain dispatch revalidation against observations and effective limits.
There is still only one active transaction, including its application
confirmation wait:

1. **USB pending:** the command is admitted and awaits USB completion, with a
   90-second delivery deadline.
2. **Awaiting readback:** USB completion is not application confirmation. A newer
   matching `0x21` after delivery is required, with a 60-second readback deadline.
3. **Confirmed or uncertain:** a matching report confirms the setting; timeout,
   transport failure or disconnect can leave it unconfirmed or delivery unknown.
   No ordinary setting is automatically resent.

The adapter immediately projects accepted targets and modes into climates and
selects, including unsent waiting intentions. For each field, the latest valid
waiting intention takes precedence over the pending transaction, then the real
observation. Confirmation of a predecessor never flashes its intermediate value
while a successor remains valid. Replacements and removals refresh the display;
expiry, cancellation or failure falls back to another valid intention/transaction,
or restores the last valid observation, which remains in the native entity. This is presentation only: real reports remain separate
and alone govern admission, limits, confirmation and remembered targets. The
projection also applies during report acquisition, without extending protocol
freshness or waiting deadlines. No optimistic value is saved.
Sensor measurements are not optimistic. **Last message** provides
human-readable queued/expired/cancelled/refused feedback; **Last command result**
exposes current/last transaction status, not a result for each waiting intention.
No additional diagnostic entity or request-history mechanism is introduced.

ESPHome 2026.11.0's native
[`climate_command` RPC](https://github.com/esphome/esphome/blob/2026.11.0/esphome/components/api/api.proto)
returns `void`; its
[handler](https://github.com/esphome/esphome/blob/2026.11.0/esphome/components/api/api_connection.cpp)
calls `ClimateCall::perform()` without an application-result response. The
component cannot directly turn a later PAC refusal into a failed HA climate
service call. Available controls and request reception are not proof of execution.

Zone Off uses the zone's special zero setting. Reactivation is an explicit request
to restore a confirmed nonzero target saved in ESPHome preferences, subject to
current mode and limits. It never sends a target at boot. An incompatible global
mode, missing memory or an out-of-range target causes refusal. Preferences can be
flushed later, so a software restart test does not establish abrupt-power-loss
durability.

## Acquisition and return to normal operation

T.One packages request energy hourly (configurable). Energy is the only periodic
acquisition. Reports 0x20, 0x22 and 0x23 are requested once using developer
buttons; every recognized report is also decoded opportunistically. The controller
follows received reports rather than assuming an ACK selects a destination.
Navigation is serialized with settings and limited to six controls or six minutes;
each ACK retains its 90-second delivery and 180-second observation deadlines.
Waiting for stable 0x21 is bounded to six minutes; an energy excursion to three
minutes. These bounds do not guarantee a PAC response.

A requested valid 0x24 starts an indefinite monitoring session. Periodic energy
and application recovery cannot deliberately leave this session. The normal
monitoring button starts a bounded return attempt (90 seconds to initiate), followed
by the existing guarded K1 transaction and journal reconciliation where needed.
Transaction safety can leave an unresolved journal requiring fresh evidence or
manual attention; deadlines never authorize replay or overwriting external changes.

A spontaneous valid 0x21 ends monitoring, then normal stabilization permits energy
acquisition again. A different report, stale 0x24, or USB loss suspends monitoring
without initiating further navigation. Normal 0x21 control availability still
requires fresh reports.
A reboot does not resume monitoring; a pending K1 journal still takes precedence.
No initial or periodic 0x22 acquisition is introduced. See
[technical readings](usage.md#technical-readings-and-actions).

An AIR or AquaAIR technical excursion may require a temporary K1 variation to return to
ordinary observations. Before submission, the controller requires an active
whole-degree K1 target, room for a 1 °C variation within effective limits, fresh
`0x24` K1 evidence, a suitable global mode, transport and persistence, and commits
the original and temporary targets to a journal. It rechecks evidence after the
commit. Before restoration, fresh `0x21` observations must show the temporary
target and original mode over at least 60 seconds. Stale data, a report or mode
change, or a receive/USB fault resets this observation window; a reboot starts
a new window. The [AIR hardware run](../research/validation/validation.md#air-k1-restoration--7-december-2026)
validates the nominal delayed restoration on one AIR installation. The
[AquaAIR validation record](../research/validation/validation.md#aquaair-v040-validation-sample--78-december-2026)
includes nominal readbacks and the maintainer's confirmation of the v0.4.0 fixes.
Restoration is
conditional on fresh observations still matching the temporary target and mode;
a different observed target is preserved. An uncertain
already-submitted restoration is not blindly replayed, including after reboot.
The protocol has no conditional write, so an external change during transmission
or to the exact temporary value cannot always be distinguished. The temporary
variation is 1 °C on both models. AquaAIR acquisitions and the 1 °C return remain
experimental. A pending legacy journal can restore a whole-degree original target;
a fractional original requires manual attention.

After the restoration command is confirmed, an independent, RAM-only watch checks
valid `0x21` K1 readings for the next 60 seconds. A return to the temporary target
produces a warning in the logs and **Last message**, without rewriting K1 or
changing the command's confirmed result. The watch neither blocks controls nor
extends its deadline when reports are unavailable. A new gateway K1 write
supersedes it; a reboot discards it. It reports an observed value, not its cause,
and cannot distinguish a physical user change to the temporary target from a
delayed reversion.

## Availability and persistence

Functional entities across T.One, T.Flow and InspirAIR keep their last valid
states in their native ESPHome entities: measurements, climates, mode selects,
setpoint numbers, functional binary readings, clocks, software and identity text.
PAC-derived states start unknown until valid data is received. Report changes, freshness expiry,
invalid samples and transport loss do not clear or republish those observations.
Later valid observations update them. There is no acquisition-specific retention
window, additional display cache, entity or persistence. State is not restored
from Home Assistant history after reboot. Existing remembered climate targets,
local drafts and safety journals retain their separate purposes below.

Home Assistant's native `last_updated` timestamp indicates the last state change,
not the age of the source report: unchanged values can accompany fresh reports.
Use availability, report-age and write-readiness diagnostics to assess current
communication and command admission. A disconnected ESPHome API can still make
entities unavailable in HA. External climate temperature sources update independently;
a missing temperature sample leaves the last valid current temperature displayed.

Optimistic commands and waiting intentions remain bounded by their existing
transaction and waiting deadlines. Confirmation, failure, cancellation or expiry
resolves their display to another valid intention or the last valid observation.
The existing command observations support that correction; optimistic values never
become protocol evidence or persisted observations. Explicit semantic changes,
such as clearing vacation dates, still clear the corresponding date fields.
Malformed nonzero dates and loss of clock synchronization keep the last valid
timestamp; they do not prevent an explicit observed date clear.

Holding displayed states does not change `Session::available`, write readiness,
confirmation, observation sequence/age, remembered targets, vacation dispatch or
ACK pacing/deadlines. Commands still require fresh trusted protocol evidence;
a displayed setting is not a command-admission check. The
[entity catalogue](entities.md) lists the report sources and supported behavior.

`Data available` uses 100 seconds for the slower report `0x20` and 60 seconds
for other reports; it is not the write-readiness predicate. Observed PAC limits
are persisted with the configured model; YAML fallbacks
and built-in limits are not cached as observations. ESPHome preferences can defer
flushing remembered climate targets. `0x24` measurements and retained energy,
cost, date, schedule and tariff values are not periodically stored in device flash.

Persistent data has distinct purposes:

- Confirmed nonzero zone targets support explicit individual reactivation.
- Coherent PAC temperature limits are cached by model, not individual device.
  Effective limits use PAC observations, the model-bound cache,
  YAML fallbacks and built-in limits in that order.
- The K1 journal supports constrained reconciliation of a temporary return; it is
  not a persistent desired-state queue.

Home Assistant Recorder manages its own history. The component does not delete it
or periodically persist raw telemetry as a replacement for Recorder. Wi-Fi and API
credentials are managed by ESPHome separately from the Aldes controller data.

## Recovery and update boundaries

Automatic application recovery follows fresh received reports `0x20`, `0x25`,
`0x26`, `0x27` and `0x28`; it never sends a blind sequence, acknowledges another
page or changes a setpoint. Evidence must be at most 1.5 seconds old at submission.
An accepted USB submission consumes one attempt: preparation, stale-evidence
cancellation and immediate transport refusal do not. USB acceptance, USB delivery
and the next observed report are separate events; delivery does not prove that the
PAC changed page.

Recovery and USB restart limits are RAM-only. The obsolete NVS `budget` key is
neither read nor changed; it cannot inhibit recovery after an OTA update.
Recovery limits enforce five seconds between submissions, thirty seconds
before retrying a particular page, and ten submissions per one-hour window starting
with its first submission. The allowance renews automatically without requiring
`0x21`; page changes and transport faults do not replenish it. There is no permanent
lock or ten-minute episode deadline. After a fault, cooldown or allowance renewal,
a newly received valid report is required; old commands are never replayed.
Unsupported pages suspend automatic navigation only while they are active. A
suspended acquisition remains stopped, but no longer inhibits recovery once its
transactions and any K1 restoration have ended.

Manual developer ACK/Pong controls retain ownership until three fresh normal
`0x21` reports release it, or the gateway restarts. There is no automatic timeout
of this hold: experimenting on `0x26`, for example, never authorizes an automatic
ACK `0x26`. Controlled acquisitions use their own transaction ownership rather than
this manual hold. Recovery cannot compete with an active acquisition or K1 journal.

After an uncertain transfer, the component stops the USB stack rather than clearing
only a software busy flag. An automatic restart can follow after thirty seconds,
limited to three per hour in RAM with automatic renewal; it never replays an
uncertain setting. Failed stack installation or shutdown marks the component failed.
Write admission, readback requirements and durable K1 restoration remain independent
of the recovery allowance. A genuine return-journal error still disables transmissions.

**Last message** presents significant connection events and automatic pauses in
plain language. It does not publish per-ACK progress or retry counters. Technical
status and concise logs distinguish waiting reasons, pre-submission cancellation,
accepted submissions, USB delivery, subsequent observations and rearming.
Community feedback confirms resolution of the reported recovery lockups in
v0.4.2; see the [validation scope](../research/validation/validation.md#automatic-recovery-lockups-resolved--v042).
Complete startup-sequence and fault-scenario coverage remain separate from that
confirmation. The manual navigation evidence is in
[research](../research/topics/report-transitions/README.md#manual-startup-navigation-on-30-november-2026).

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

## T.Flow transport

`TFlowUSB` and `tflow_protocol` are independent of T.One sessions and NVS journals.
The heater is the USB host; this gateway emulates a device, not an electrical tap.
T.Flow shares descriptors and capture helpers with Discovery without changing its
capture contract. Unknown payloads, ZLPs and old-generation events are logged
before decoding filters. `CAPTURE`/`CAPTURE_LOSS` use the shared exporter, which
preserves boot-log replay duplicates; see [capture export](discovery.md#collect-and-export-a-capture).

T.Flow uses the [shared CDC line-coding behavior](#usb-transport-and-ownership).
The [community CDC evidence](../research/topics/tflow/README.md#first-community-hardware-feedback--10-december-2026)
describes the initial local fix; later [v0.5.0 feedback](../research/topics/tflow/README.md#v050-community-control-feedback)
reports stable USB and basic controls on one Hygro+ B200-FAN.

`USE_ALDES_USB_TFLOW_TX`, generated only for T.Flow, authorizes native commands in
both immediate and deferred submission paths. A T.One TX define alone cannot
authorize T.Flow; Discovery takes precedence over either define and blocks
application TX. Standard USB enumeration and CDC responses remain enabled and
do not authorize commands. T.Flow sends no startup command, automatic restoration,
periodic TX, report request, application ACK/Pong or debug command.

## T.Flow transactions

Admission requires a mounted, idle, healthy transport, no undrained USB events
and a valid report at most 60 seconds old. One active transaction is allowed;
additional requests are rejected rather than queued. Accepted Number/Select
requests publish optimistically, independently of observed telemetry. Reports
received before delivery or still showing the previous value do not undo optimism.

A 30-second delivery deadline bounds deferred/armed requests. A separate
30-second confirmation deadline starts **after USB delivery**. Only a complete
post-delivery report matching the requested field can confirm it. Mode readback
never confirms a duration; unknown mode codes leave the Select unknown rather
than inventing a mapping. The [command research](../research/topics/tflow/README.md#native-command-provenance)
contains encodings and the provisional readback mapping.

Failure or timeout ends the transaction and resynchronizes controls to valid
observations, or makes them unknown if transport trust is lost. No command is
resent. Deferred TX rejects changed generation, RX/rearm/overflow/reset counters
or an expired lifetime. If cancellation still owns a USB transfer, the controller
is stopped and enumeration restarted, requiring a new mount so a later host poll
cannot deliver the abandoned request. No application recovery or restoration
command is sent. Neither commands nor duration drafts are persisted in NVS.

## T.Flow availability and errors

All readings start unknown. A complete valid report establishes internal data
availability for 60 seconds from its USB receive timestamp; identical reports
refresh freshness.
After expiry, disconnect/suspend, reset/generation change, RX/rearm error or queue
overflow, internal data availability is revoked and pending commands are cancelled.
Functional entity states follow the native retention policy above. No telemetry
is restored from flash or HA history.

Transport counters are checked on every loop even with no incoming event, during
queue draining and before/after publication. A pre-enqueue continuity number also
identifies gaps. On receive loss, reconstruction is abandoned and the queued
backlog logged without decoding until drained. A newly completed report is
required; a queued pre-loss report cannot republish old measurements. No USB
recovery or application request is sent for receive loss.

Trace loss affects capture diagnostics without invalidating correctly received
measurements. Corrupt or unknown application data is logged without publication;
the last valid report ages normally. Partial reconstruction expires after
1.5 seconds between fragments. Short USB packets and ZLPs are not application
delimiters. Accepted framing and field-specific unknown-value rules are documented
in the [protocol research](../research/topics/tflow/README.md#format-and-fixtures).
Diagnostic states and counter meanings are listed in the
[entity catalogue](entities.md#tflow-diagnostics).
