# Using the gateway

This guide covers the standard T.One AIR and AquaAIR entities in Home Assistant,
whether the gateway was installed from the browser or with ESPHome. Entity names
can differ if you renamed or customized them. The optional developer package adds
[technical readings and actions](#technical-readings-and-actions).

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
Requests outside the current effective limits are refused. Change
the zone mode and target separately; a combined request is refused. A climate's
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

Without an explicit or remembered target, a mode-only request is refused with a
message asking for a temperature in HA. No fallback temperature is chosen: a room
measurement or a limit is not a user-selected target. An out-of-limits remembered
target is not clamped; supply a valid temperature explicitly instead. A change of
global mode does not automatically reactivate an individually stopped zone.
Global Off also makes climates display Off, but does not by itself mean each
zone was individually stopped.

The gateway keeps a confirmed nonzero target for each zone so a deliberate
reactivation can restore it. A sudden loss of power can lose a recent saved value;
renaming a climate can affect its saved target. No target is sent automatically
when the gateway restarts.

### Heating setback

**Heating setback** is a read-only diagnostic sensor included in all AIR and
AquaAIR profiles, including Web firmware. It is disabled by default; enable it in
HA if needed. It uses the temperature icon and displays one decimal; internal
decoding retains hundredths of a degree. The value comes directly from report
`0x21` offsets 75–76 (unsigned little-endian, divided by 100) and is shown in °C.
Like other P21 measurements,
it becomes unavailable on page changes, stale data or communication/trust loss;
it is not retained during periodic energy acquisition.

On 3 December 2026, repeated Heating eco/Heating comfort alternations on AIR,
with unchanged targets, confirmed 2 °C in Eco and 0 °C in Comfort. The field can
update one report after the mode change; it is not calculated from the selected
mode. The PAC applies this setback itself: climate targets remain unchanged.
The standard entity has also been hardware-validated on AIR. AquaAIR, programmed
modes and cooling behavior still need hardware qualification.
See the [field validation](../research/reports/0x21.md#heating-setback-at-7576).

Custom developer configurations using `unknown_75_76` must replace that removed
key with `heating_setback`; the old raw value 200 is now published as 2 °C.

## Domestic hot water on AquaAIR

The standard AquaAIR configuration provides **DHW mode** and **DHW level**.
Use **DHW mode** to select **Off**, **On** or **Boost** for domestic hot water.
The request follows the same confirmation and availability rules as other controls;
check **Last message** after making a change. The displayed mode may change before
the PAC confirms it.

**DHW level** is the PAC-reported hot-water gauge as a percentage. It is not a
water temperature or a measured volume of hot water available. The mode and gauge
need current PAC data and can become unavailable if communication is interrupted.
The gateway does not provide a domestic-hot-water temperature setting. The AquaAIR
implementation, including these controls, has not received equivalent hardware
validation to the reference AIR installation.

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
normal availability rules then resume. Optimistic values are never saved.

During the normal periodic energy cycle, climates and global mode selects keep
their last observed state briefly so automations can continue issuing settings.
The displayed PAC temperatures are held observations until report `0x21` returns;
separate PAC temperature sensors still follow their normal availability rules.
The controls become unavailable if the last `0x21` becomes older than 60 seconds,
the cycle takes 60 seconds, USB fails, or unexpected navigation occurs. Settings
are sent only after fresh normal observations authorize them.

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

Only a target or mode submitted for USB delivery gets the provisional display;
a merely waiting request does not change it. The submitted target may appear in HA while the
gateway waits for delivery and confirmation. This display is provisional:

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
settings. Its status codes include `usb_pending` (waiting for delivery),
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

Live zone temperatures, targets and modes become unavailable when the gateway no
longer has sufficiently fresh and trusted PAC data. Technical navigation also
makes them unavailable until normal observations resume. Only a healthy periodic
energy cycle gets the short control-display retention described above. An
external temperature sensor follows its own source.

Energy, cost and vacation values may instead retain the last valid observation
across a PAC disconnection or report change. These retained values are not restored
from the gateway after its restart; they appear again after new PAC data arrives.
Home Assistant may still show its own previous history. Use the connection
diagnostics alongside retained values when deciding whether information is current.

## Technical readings and actions

The developer package includes **Unknown 86**, enabled by default, to record the
raw unsigned byte at offset 86 of report `0x21` in HA history. It has no unit or
assigned meaning and follows the same P21 availability as the other unknown
readings, including unavailability during energy acquisition. It does not initiate
acquisitions or change controls. A counter or internal-event index is only a
hypothesis; this byte may also belong to a larger field. See the
[existing observations](../research/reports/0x21.md#report-21-offset-86-investigation-after-first-hardware-write).

The optional [developer package](configuration.md#developer-package) adds system
information, tariffs, limits, schedules, technical measurements and acquisition
buttons. These additions are intended for a user who understands their effect on
the installation. They are not included in the standard Web firmware. Technical
measurements require the corresponding PAC data and can become unavailable when
monitoring ends; retained configuration values may instead show the last reading.

The developer actions can request system information, tariffs and limits, weekly
schedules or technical monitoring. Monitor **Last message** for progress and use
**Report: Switch to normal monitoring (0x21)** to end technical monitoring and request a return. A request can be refused,
produce only partial data or temporarily make normal controls unavailable; a
return is attempted, not guaranteed by the PAC.

On AIR, an acquisition may need a temporary 0.5 °C change to K1 to return to
normal operation, followed by restoration of its original target. The gateway
checks the observed state before doing so. If the result or restoration is
uncertain, inspect K1 on the physical thermostat or PAC interface before another
operation. Automatic temporary return is not supported on AquaAIR. Technical monitoring stays on 0x24 without a duration limit until explicitly
ended or interrupted by changed/stale reports or USB loss. Periodic energy is
suspended during the session and resumes after normal operation stabilizes. Read the [acquisition architecture](architecture.md#acquisition-and-return-to-normal-operation) before using these features.

## Hardware validation limits

Standard AIR zone readings and selected controls have been checked on one
installation with three thermostats. Individual Off and restore were checked on K1
in heating, including a software restart. The 3 December command-queue campaign
also validated rapid changes, multizone commands with immediate or approximately
20-second USB delivery, three commands during energy acquisition, retained control
usability and Heating comfort to eco followed by three targets. A physical change
observed after confirmation was preserved; cancellation of a still-waiting
conflicting request was not exercised on hardware. The owner subsequently validated
immediate optimistic waiting targets, replacement without intermediate visual
rollback, multizone targets and thermostat modes, and optimistic display during
energy acquisition on the same three-zone AIR. See the
[optimistic-display follow-up](../research/validation/validation.md#queued-settings-optimistic-display--3-december-2026).
Reactivation by restoring a remembered target and by directly changing an off
thermostat's temperature were also validated on hardware. The strictly
no-remembered-target case and the combined mode + temperature call remain covered
by automated tests only. See the
[reactivation follow-up](../research/validation/validation.md#zone-reactivation--3-december-2026).
See the [campaign record](../research/validation/validation.md#user-command-queue-hardware-validation--3-december-2026).
Cooling, K4–K6 and AquaAIR have not had
equivalent hardware validation. The technical acquisition and K1 return behavior
has software tests and owner-reported AIR observations; this does not establish
behavior for every installation. See [compatibility](../README.md#hardware-and-compatibility) and the
[validation record](../research/validation/validation.md) for their scope.
