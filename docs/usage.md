# Using the gateway

This guide covers the standard T.One AIR and AquaAIR entities in Home Assistant,
whether the gateway was installed from the browser or with ESPHome. Entity names
can differ if you renamed or customized them. The optional developer package adds
[technical readings and actions](#technical-readings-and-actions).

For T.Flow controls and readings, use the separate [T.Flow guide](tflow.md).

Before using a control, check that the gateway is online, **USB mounted** and
**Data available** indicate a connection and received data, and the zone readings
are current. These diagnostics are on the gateway's device page under **Settings →
Devices & services → ESPHome**. If the device or its readings are unavailable, see
the [hardware checks](troubleshooting.md).

## Zones and global air mode

Each configured thermostat has a climate entity and, in the standard packages, a
separate PAC temperature sensor. The climate shows the current temperature, the
requested temperature and an Off, Heat or Cool mode. Its current temperature is
normally the PAC's zone reading; an ESPHome configuration can instead use an
[external sensor](configuration.md#select-zones-and-an-external-temperature-sensor).

Use **Global air mode** to choose the mode for the whole installation: Off,
heating comfort, eco or program A/B, or cooling comfort, boost or program C/D.
Only select modes your equipment supports. Changing it affects all zones; it is
not a per-room setting. An individual climate follows the global heating or
cooling mode. Home Assistant may display both Heat and Cool as choices, but a
request that conflicts with the current global mode is refused rather than changing
the whole installation. Select the appropriate global mode first.

To change a room's target, select its climate entity and set a temperature in
1 °C steps, in both heating and cooling, on all AIR and AquaAIR profiles.
This follows the Aldes thermostat specification
([ATec 14.5/17-2271_V9, §2.2.3.2](https://assets.aldes.fr/assets/docsFR/t.one-aquaair-t.one-air-avis-technique-14.5-17-2271_v9.pdf#page=18)).
Measured-temperature precision and USB encoding are unchanged.
Fractional-degree requests and requests outside the current effective limits are refused.
A matching Heat/Cool mode and explicit target can be submitted together when
the global air mode is active; see [zone reactivation](#stop-and-restart-one-zone).
Off combined with a temperature is refused. A climate's
mode and target do not tell you whether a damper is physically open or whether the
PAC is actively heating or cooling that room.

### Stop and restart one zone

Choose **Off** on the zone's climate entity. This stops that individual zone without
changing **Global air mode** or the other zones' settings. While it is individually
off, its displayed target is the last valid nonzero target remembered by the
gateway, if one is available; it is not a request for a room temperature of 0 °C.

To turn the zone back on, check that **Global air mode** is in the desired
heating or cooling mode, then choose one of these paths:

- Select the matching **Heat** or **Cool** mode on the zone to restore its last
  confirmed target, provided it is still within the current effective limits.
- Supply a temperature explicitly from HA, either on its own or together with
  the matching mode using `climate.set_temperature`. A temperature alone also
  reactivates an individually stopped zone in the active global air mode.

For example, replace the entity ID and choose your own suitable temperature:

```yaml
action: climate.set_temperature
target:
  entity_id: climate.thermostat_k3
data:
  hvac_mode: heat
  temperature: 23
```

This becomes one zone-setting intention; it never changes the global air mode.
Mode compatibility and effective limits are checked again before sending. Off
combined with a temperature is refused. When the global air mode is Off, select
heating or cooling globally before reactivating an individually stopped zone.

Without an explicit or remembered target, a deliberate Heat/Cool activation uses
19 °C for heating or 26 °C for cooling, clamped to the current effective limits.
This default is remembered only after confirmation by the PAC. An out-of-limits remembered
target is not clamped; supply a valid temperature explicitly instead. A change of
global mode does not automatically reactivate an individually stopped zone.
Global Off also makes climates display Off, but does not by itself mean each
zone was individually stopped.

The gateway keeps a confirmed nonzero target for each zone so a deliberate
reactivation can restore it. A sudden loss of power can lose a recent saved value;
renaming a climate can affect its saved target. No target is sent automatically
when the gateway restarts.

### Active heating setback

**Active heating setback** (`heating_setback`) is a read-only diagnostic sensor,
disabled by default in AIR/AquaAIR and Web profiles. It reports the PAC's active
setback in °C, rather than the configured Eco setback. It can lag a mode change
by one report; the gateway does not subtract it from climate targets. AquaAIR
Eco transitions, programmed modes and cooling remain unqualified. See the
[field analysis](../research/reports/0x21.md#heating-setback-at-7576).

## Domestic hot water on AquaAIR

The standard AquaAIR configuration provides **DHW mode** and **DHW level**.
Use **DHW mode** to select **Off**, **On** or **Boost** for domestic hot water.
The request follows the same confirmation and availability rules as other controls;
check **Last message** after making a change. The displayed mode may change before
the PAC confirms it.

**DHW level** shows the hot-water gauge as five discrete levels, from **1 /5**
to **5 /5**, with no decimals. See the [entity catalogue](entities.md) for the
raw-code mapping. Unrecognized codes are ignored; the sensor starts unknown and
keeps its last recognized level across report changes and communication loss.
The level is not an exact percentage, water temperature or measured volume.
Use availability and report-age diagnostics to assess freshness; **DHW mode**
commands still require current trusted PAC data.

**Household composition** is an AquaAIR diagnostic text sensor showing `2`, `3`,
`4`, `5` or `5+` people. Enable it in Home Assistant if needed. Unknown codes
are ignored and the last recognized value is retained under the native retention
policy. Reading is supported; writing remains unexplored.

DHW temperature setpoint, anti-legionella, all-electric
mode and anode maintenance/reset are not exposed; their USB mapping is unknown.

## Check the result of a command

The gateway sends one ordinary command at a time and waits for PAC confirmation
before sending another. During normal contention, requests can wait for up to
90 seconds from their reception. There is one waiting slot per zone, plus one
each for global air mode, DHW mode and vacation programming/clearing. A newer
request for the same field replaces its waiting predecessor; an already submitted
command is never replaced or replayed. Each new request has its own fixed deadline.

Climates and Air/DHW mode selects immediately show the latest accepted intention,
even while it waits. A newer waiting intention remains displayed when its
predecessor is confirmed. This display does not confirm PAC application. Expiry,
cancellation or failure restores another valid request, or the real observation;
the last valid observation then remains displayed. Optimistic values are never saved.

Functional entities keep their last valid states during all report acquisitions,
freshness expiry and PAC disconnection. Optimistic intentions still expire or are
cancelled under their normal rules. Retained displays do not confirm PAC
application or authorize writes: settings are sent only after fresh trusted
observations and transport checks permit them. See the
[native retention policy](architecture.md#availability-and-persistence).

Waiting is not an execution guarantee. Invalid settings are refused, and waiting
requests can expire or be cancelled when the connection or data becomes unsafe,
a relevant physical setting changes, or a previous result is uncertain. Requests
do not wait through prolonged recovery, technical monitoring or K1 restoration,
and they do not survive restart. A multizone automation is not an atomic operation.
An explicit temperature can also reactivate an individually stopped zone in the
active global air mode, as described above; a matching mode and target can be
submitted together as one intention.
Consult **Last message** on the
gateway's device page for human-readable feedback: it identifies the request and
can explain a refusal or report a connection or acquisition event. It shows the
latest relevant message, which can later be replaced by another event.

Only a target or mode requested through the stream gets the provisional display;
a merely waiting request does not change it. The submitted target may appear in HA while the
gateway waits for buffer drainage and report confirmation. This display is provisional:

- **Request accepted** or **Sent** means the operation is in progress.
- **Queued** means waiting for a compatible state; **Expired** or **Cancelled**
  means that waiting request will not be sent.
- **Change confirmed** means a later PAC report matched the requested setting.
- **Not sent** means the request was refused or could not be submitted; read the
  message, correct the cause and retry when appropriate.
- **Sent but not confirmed** or **Delivery uncertain** means the result is
  unknown. Check the physical thermostat or PAC interface before requesting another
  change. The gateway does not automatically retry ordinary settings.

For a more detailed view of the current or most recent transaction, consult
**Last command result**. It is a diagnostic entity disabled by default in the
standard configuration; enable it on the device's entity page if needed. The
developer package enables it by default, subject to existing Home Assistant entity
settings. Its status codes include `tx_pending` (waiting for local buffer drainage),
`awaiting_readback` (delivered, waiting for confirmation),
`confirmed_by_readback`, `rejected`, `unconfirmed_no_retry` and
`delivery_unknown_no_retry`. These are transaction states, not explanations of
connection or acquisition events. A new request can change the displayed result.

The native ESPHome climate API has no per-command success/failure response for
the PAC result. A successful HA service call therefore does not guarantee that a
queued change was sent or confirmed; use the observed state and feedback above.

If a command fails or times out, the provisional display is rolled back to the
last observed value when available. Do not treat the initial display change as
confirmation. A later external change through the PAC or another controller can
still change the setting after confirmation.

## Energy and costs

The standard gateway exposes PAC-provided heating, cooling and total energy and
cost values; AquaAIR additionally exposes domestic hot water energy and cost.
The standard packages request energy data every hour. A request can be delayed
by other activity, so this interval is not a guarantee of an exact update time.

Energy values are cumulative PAC readings. Costs are PAC estimates and can change
when tariffs change, including decreasing; they are not historical bills. A total
may remain visible after communication is interrupted: it is the last received
value, not proof of a current connection. Home Assistant's history and retention
are controlled by Home Assistant; the gateway does not delete that history.

The PAC also provides monthly and annual archives, documented in the
[energy-history mapping](../research/topics/energy-history/README.md). These
archives are not exposed as gateway entities.

## Vacation dates and device clock

**Vacation departure** and **Vacation return** show the dates received from the
PAC. They are read-only and can retain the last observed values during a connection
interruption. Use **Clear vacation** only when you want to clear both dates on the
PAC. It is a command subject to the same availability and confirmation rules as
other settings. Edit **Vacation departure draft** and **Vacation return draft**, then press **Program vacation** to send both dates atomically. The fields show prepared dates until submission, not a confirmed PAC change. **Last message** and **Last command result** distinguish preparation, delivery and readback confirmation. Drafts are RAM-only; restart discards them. Failure resynchronizes the fields from the latest PAC observation. Seconds are set to zero; ambiguous or nonexistent local times are rejected. Departure must be in the future, return after departure. The configured ESPHome timezone must match the PAC. The historical read-only sensors keep their identities and only reflect PAC reports. Draft values never update them. AIR write readback is hardware validated; AquaAIR still requires hardware validation.

**Device clock** shows the PAC's reported clock; it does not set or synchronize
it. The configured timezone must match the PAC's local clock for clock and vacation
dates to be interpreted correctly. See the [installation guide](installation.md)
and [timezone configuration](configuration.md#usb-and-timezone-constraints).

## Understand missing or retained readings

Functional entities keep their last valid observations across report changes,
freshness expiry and PAC disconnection. Climates, mode selects, setpoint numbers,
measurements and identity readings follow the same
[retention policy](architecture.md#availability-and-persistence).
Use connection, report-age and write-readiness diagnostics to judge whether
communication is current and commands can be admitted. Displayed settings alone
do not establish availability. An external temperature sensor follows its own
source; a missing sample does not erase the climate's last valid temperature.

## Technical readings and actions

The developer package includes **Unknown 0x21 86**, enabled by default, to record the
raw unsigned byte at offset 86 of report `0x21` in HA history. It has no unit or
assigned meaning and follows the same retention policy as the other numeric
readings. It does not initiate
acquisitions or change controls. A counter or internal-event index is only a
hypothesis; this byte may also belong to a larger field. See the
[existing observations](../research/reports/0x21.md#report-21-offset-86-investigation-after-first-hardware-write).

The optional [developer package](configuration.md#developer-package) adds system
information, tariffs, limits, schedules, technical measurements and acquisition
buttons. These additions are intended for a user who understands their effect on
the installation. They are not included in the standard Web firmware. Technical
measurements update only from the corresponding valid PAC data and keep their
last valid readings after monitoring ends.

The developer actions can request system information, tariffs and limits, weekly
schedules or technical monitoring. Monitor **Last message** for progress and use
**Report: Switch to normal monitoring (0x21)** to end technical monitoring and request a return.
From P24, the gateway waits for the next valid report: P21 finishes without a
write; another P24 allows the guarded temporary K1 change and restoration. A request can be refused,
produce only partial data or temporarily prevent normal commands; a
return is attempted, not guaranteed by the PAC.

The developer-only **Continuous technical monitoring (0x24)** switch keeps
collecting technical data across spontaneous returns to P21. It starts the
existing acquisition and requests P24 again from the first valid P21, without
normal stabilization or the inter-acquisition delay. Successful cycles have no
quota. Transport readiness, pending settings/transactions and K1 journal
ownership still take priority. Technical recording has gaps during navigation;
it is not a lossless capture mode.

Turning the switch off requests the existing normal return; the normal-monitoring
button also stops continuous mode. The switch always starts off after reboot.
Transient admission refusals leave it on. Each acquisition retains its existing
six-control budget and deadlines; incomplete or suspended acquisitions pause
automatic relaunches. Check **Last message**, resolve the cause, then toggle off
and on to resume. Navigation recovery retains its existing budgets. No automatic
replay of uncertain writes is introduced. Continuous mode remains experimental.
Automatic resumption after spontaneous
returns has scoped AIR and AquaAIR hardware evidence; this does not establish
uninterrupted recording or endurance across all installations. See the
[monitoring validation record](../research/validation/validation.md#continuous-monitoring-on-air-and-aquaair--1516-december-2026).

On AIR and AquaAIR, an acquisition may need a temporary 1 °C change to K1 to return to
normal operation, followed by restoration of its original target. The gateway
waits for at least 60 seconds of matching fresh normal reports before restoring
the target. This experimental delay does not guarantee lasting restoration.
For 60 seconds after restoration is confirmed, the gateway passively watches K1.
A return to the temporary target produces a log warning and **Last message**;
it does not trigger an automatic rewrite. A new gateway K1 write ends this watch.
If the result or restoration is
uncertain, inspect K1 on the physical thermostat or PAC interface before another
operation. AquaAIR acquisitions and the 1 °C return remain experimental.
Technical monitoring stays on 0x24 without a duration limit until explicitly
ended or interrupted by changed/stale reports or USB loss. Periodic energy is
suspended during the session and resumes after normal operation stabilizes. Read the [acquisition architecture](architecture.md#acquisition-and-return-to-normal-operation) before using these features.

## Hardware validation limits

See [compatibility](../README.md#hardware-and-compatibility) for supported equipment
and the [validation record](../research/validation/validation.md) for tested
scenarios and their scope.
