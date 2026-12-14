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

The component has four mutually exclusive build-time profiles:

| Profile | Adapter | Responsibility |
|---|---|---|
| `TONE` | `AldesUSB` | T.One AIR/AquaAIR session, decoding, entities, commands, acquisition and bounded recovery. Model selection is explicit. |
| `DISCOVERY` | `DiscoveryUSB` | Raw transport observation and diagnostics for exploring other equipment. It does not instantiate the T.One session or application controls. |
| `INSPIRAIR` | `InspirAIRUSB` | Experimental, bounded read-only FC03 polling; no T.One session or application controls. |
| `TFLOW` | `TFlowUSB` | Experimental T.Flow capture/decoding, readings and explicit native commands; no T.One session or automatic TX. Limited community hardware feedback; see [T.Flow limits](tflow.md). |

All profiles share the USB transport and device descriptors. Discovery does not
provide automatic model detection or establish compatibility with another device.
See [Discovery](discovery.md) for capture and export behavior.

```text
PAC USB host
    ↕ native USB
Native CDC or hardware UARTComponent              ESPHome transport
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
| `native_usb.h`, `packages/usb.yaml` | Native CDC configuration and optional USB link-state binding. |
| `protocol.h`, `protocol.cpp`, `secondary.h`, `schedule_format.h` | T.One framing, decoding, command construction and session state. |
| `aldes_usb.h`, `aldes_usb.cpp` | ESPHome adapter, entity publication, acquisition, persistence and recovery. |
| `discovery.h`, `discovery.cpp`, `stream_capture.h` | Byte-stream capture and export logging. |
| `tflow_protocol.h/.cpp`, `tflow.h/.cpp` | Experimental T.Flow framing, decoding, command encoding, transactions and native entities. |
| `packages/`, `firmware/` | Reusable configurations and published model/zone variants. |

Paths in the table are relative to the repository's `components/aldes_usb/`
directory except where a top-level directory is named. See [development](development.md)
for building and testing.

## USB transport and ownership

All four adapters are native ESPHome `uart::UARTDevice` consumers. Their
`uart_id` references an existing `UARTComponent`, either CDC-ACM or a hardware
UART. The protocol implementations do not install drivers or access endpoints.
Only one consumer may read the selected stream; disable any UART dummy receiver.

The reference-board packages use ESPHome `tinyusb` and `usb_cdc_acm`, one CDC
interface, RX/TX buffers 1024/256 and DWC2 DMA mode. USB identity and line coding
are ESPHome defaults: `303A:4001`, manufacturer/product `ESPHome`, MAC serial and
initial 115200/8N1. TinyUSB owns CDC control handling, buffers, tasks and lifecycle.
The project neither modifies ESPHome nor patches TinyUSB.

An optional `tinyusb_id` supplies the native configuration descriptor through
ESPHome's public setter before driver installation. The small `native_usb.h`
helper verifies the supported single-CDC descriptor and changes only the control
interface's `bInterfaceProtocol` from `00` to `01`. Other fields remain native.
Unexpected descriptor layouts fail explicitly instead of silently reusing offsets.
`packages/usb.yaml` binds the native transport; a shared link monitor reports
mount/suspend availability to the configured consumer instance. A hardware UART
omits this package and `tinyusb_id`; protocol freshness then determines
communication availability.

Native CDC DMA hardware evidence currently concerns one T.One AIR: reception,
page navigation, energy acquisition, one cold start, Off → Heating comfort, a K1
setpoint write, nominal journaled K1 restoration and OTA. The revised recovery
retry allowance, remaining commands, repeated cold starts and endurance still
need qualification. See the [integrated AIR feedback and evidence limits](../research/topics/usb-enumeration/README.md#integrated-native-cdc-air-feedback--14-december-2026).
AquaAIR and T.Flow have no hardware qualification of this new transport; their
earlier feedback used the custom driver. InspirAIR has no hardware validation.

Hardware UART composition is experimental and has compilation coverage only,
including TOUG AquaAIR. Integration requirements and hardware limitations are
specified in [configuration](configuration.md#usb-and-timezone-constraints).

The ESPHome loop consumes bounded batches of stream bytes and runs parsers,
controllers and entity publication. Read boundaries have no USB or protocol
meaning. Timestamps record consumption, not physical receipt. The UART interface
does not expose all native RX/TX drops, bus resets or queue generations; no fake
transport counters or continuity guarantees are synthesized. Mount callbacks and
periodic suspension checks can also miss a reset completed between loop passes.

`write_array()` is a request with no acceptance result. `flush()` success reports
local buffer progress, not physical USB receipt or application success. Its failure
or assumed-success result cannot establish delivery. One request remains serialized
while buffers drain and application readback is awaited. Native bytes already
submitted cannot be withdrawn through UART. On uncertain pending TX, active
profiles stop further transmissions until an explicit gateway restart; they do
not reset/reinstall the native USB stack or replay commands. A late application
of the already-submitted request remains possible before restart.

Discovery only logs consumed bytes. It has no application TX, USB event queue,
packet reconstruction, EP0/IRQ instrumentation or protocol state machine.

## Framing, reports and session state

T.One session behavior is described below. T.Flow uses a separate framer and
adapter; see [T.Flow transport](#tflow-transport),
[transactions](#tflow-transactions) and [availability](#tflow-availability-and-errors).

The T.One framer reconstructs bounded application frames from a byte stream.
It checks signature, declared length, terminator and additive checksum, handles
fragmented and concatenated reads, and expires incomplete data after 1.5 seconds.
A valid outer frame takes precedence over header-like bytes in its payload.
A validated successor crossing a rejected frame's declared end can recover an
interruption. At expiry, the framer scans the expired buffer for complete,
checksum-valid successors, discards only their preceding fragments and delivers
them without waiting for another report. A recovered prefix counts as a recognized
interruption rather than a frame error. Missing or corrupt successors do not qualify.
Recovered reports retain the last buffered-byte consumption timestamp; expiry
must not refresh their age or make them confirm a later local TX drain.
Short reads and zero-byte reads never terminate an application frame.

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
The single known checksum race after local TX drainage may retain waiting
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

1. **TX pending:** the command is admitted and awaits local buffer drainage, with a
   90-second drain deadline.
2. **Awaiting readback:** Buffer drainage is not delivery or application confirmation. A newer
   matching `0x21` after drainage is required, with a 60-second readback deadline.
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
Navigation ACKs have no imposed minimum interval: the next eligible ACK can be
requested in the loop that finishes receiving, validating and decoding the report,
after RX processing and local TX drainage. Partial/unread RX and transaction
exclusions still block submission. RX validation, decoding, safety state and
acquisition ownership are processed before ACK admission. Routine report
publications, formatting and raw dumps follow admission; ACK transmission logs
follow the actual UART request. Received frames are retained in a bounded
presentation batch (64 events), preserving each observation and raw trace.
If the batch fills under excessive input, it is published synchronously before
RX continues; safety guards remain active and latency is no longer minimized.
Temperature-limit cache persistence is deferred; K1 transaction journals are not.
Recovery runs before terminal UI publication, with the old settings projection
resolved in RAM and queued-setting priority retained. Loop cadence is unchanged.
Hardware validation of this scheduling covers the energy route on one T.One AIR,
with and without RAW logging. Other paths/models,
long-term reliability and the receive-window duration remain
unqualified. See the [timing evidence](../research/topics/report-transitions/README.md#navigation-ack-timing-experiment).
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
a new window. Normal RX fragmentation and temporary transport occupancy do not
reset stability of the last fresh matching observations. Restoration and journal
completion still wait for transport readiness with no unread or partial RX.
The [native CDC AIR trial](../research/topics/report-transitions/README.md#native-cdc-air-k1-stability-correction--14-december-2026)
validates this separation of observed stability and emission readiness on one AIR.
The [AIR hardware run](../research/validation/validation.md#air-k1-restoration--7-december-2026)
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
A navigation episode ends after three fresh valid normal `0x21` reports, using
the existing stabilization rule. The first automatic ACK of each page in an
episode is free; revisiting an already acknowledged page consumes one retry
only when TX is requested. Preparation, stale-evidence cancellation and immediate
transport refusal consume nothing. TX request, buffer drainage and the next observed report are separate events;
only subsequent observations establish a page change.

Application recovery limits are RAM-only. The obsolete NVS `budget` key is
neither read nor changed; it cannot inhibit recovery after an OTA update.
Recovery limits enforce thirty seconds between automatic ACKs of a particular
page and ten retries per ten-minute window starting with its first retry.
A new page in the episode remains eligible even when retries are exhausted;
alternating previously acknowledged pages still consumes retries. Normal startup
navigation through five distinct pages consumes none. The window renews
automatically without requiring `0x21`. Stabilization resets episode membership,
but does not replenish retry debt; neither page changes nor transport/RX faults
reset the episode or debt. Window renewal does not reset episode membership or
the per-page cooldown. These are client policies, not measured PAC constants;
the revised accounting still awaits hardware qualification. There is no permanent
lock or episode deadline. After a fault, cooldown or allowance renewal,
a newly received valid report is required; old commands are never replayed.
Unsupported pages suspend automatic navigation only while they are active. A
suspended acquisition remains stopped, but no longer inhibits recovery once its
transactions have ended. A pending K1 journal permits existing recovery navigation
on supported non-normal pages so reconciliation can regain fresh `0x21` evidence;
it continues to block ordinary settings and new acquisitions.

Manual developer ACK/Pong controls retain ownership until three fresh normal
`0x21` reports release it, or the gateway restarts. There is no automatic timeout
of this hold: experimenting on `0x26`, for example, never authorizes an automatic
ACK `0x26`. Controlled acquisitions use their own transaction ownership rather than
this manual hold. Recovery cannot compete with an active acquisition, except for
K1 reconciliation waiting on supported non-normal pages (`0x20`, `0x25`–`0x28`).
In that state, manual ACKs may acknowledge only the active supported page.
Automatic recovery retains its enable switch, freshness guards, cooldowns and
retry budget. Neither path clears the journal, bypasses transaction/transport
guards, nor relaxes restoration stability or the prohibition on replaying a
previously submitted restoration.

After uncertain pending TX, further transmissions stop until explicit gateway
restart. There is no automatic USB stack restart budget. Native bytes cannot be
cancelled through UART; see [transport limits](#usb-transport-and-ownership).
Application recovery budgets, write/readback checks and durable K1 restoration
remain independent. A return-journal error still disables transmissions.

**Last message** presents significant connection events and automatic pauses in
plain language. It does not publish per-ACK progress or retry counters. Technical
status and concise logs distinguish waiting reasons, pre-submission cancellation,
TX requests, local drainage, subsequent observations and rearming.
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

Native tests exercise protocol/session behavior and the ESPHome adapters with
UART test doubles. Schema, package and firmware build checks cover the
configuration boundaries; see [development checks](development.md#checks-without-device-access).
These tests establish behavior within their simulated or build scope, not physical
USB timing, power behavior or compatibility on every PAC. Hardware observations
and their limits are recorded in [compatibility](../README.md#hardware-and-compatibility) and
[research validation](../research/validation/validation.md).

## T.Flow transport

`TFlowUSB` and `tflow_protocol` are independent of T.One sessions and journals.
The reference USB package uses the shared native CDC configuration. T.Flow logs
raw consumed bytes through the same stream capture helper as Discovery. Neither
profile preserves USB packets, ZLPs or low-level lifecycle traces.

T.Flow sends only explicit commands: no startup request, automatic restoration,
periodic application TX, report request or T.One ACK/Pong.

## T.Flow transactions

Admission requires an available link, no pending local TX or unread/partial
stream, a valid report at most 60 seconds old, and no active transaction.
Additional requests are rejected rather than queued. Accepted Number/Select
requests publish optimistically, independently of observed telemetry.

Local drainage has a 30-second deadline. A separate 30-second readback deadline
starts after successful local drainage. A newer matching report can confirm the
requested field; drainage alone never confirms delivery. Mode readback never
confirms a duration. Unknown mode codes do not invent a select value.

Failure, expiry or observed link loss ends the transaction and resynchronizes
controls to observations. An uncertain undrained request halts further TX until
explicit gateway restart, without withdrawing native bytes or replaying commands.
Neither commands nor duration drafts are persisted.

## T.Flow availability and errors

A complete valid report establishes internal data availability for 60 seconds
from stream consumption. Functional native entity states retain their last valid
values after expiry or link loss. Corrupt/unknown data is logged without publishing
an invented observation; valid telemetry ages normally. Partial reconstruction
expires after 1.5 seconds. Native USB drops and resets are not all observable
through UART; the transport limitations above apply.
