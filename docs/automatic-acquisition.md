# Energy acquisition and on-demand technical reports

Normal operation remains on **0x21**, with periodic **0x26** energy acquisition
at 15 minutes in the packages. Technical excursions and temporary K1 changes are
not automatically enabled. Spontaneous secondary reports are always decoded.

## User actions

Five optional Diagnostic buttons are usable without developer mode and enabled
by default when created: `refresh_system_information` (20),
`refresh_tariffs_and_limits` (22), `refresh_weekly_schedules` (23),
`start_technical_monitoring` (24), `resume_normal_operation` (return).
Requests seek a **new reception**, not a cached value. `Last message` reports
progress, complete/partial results and return to normal operation.

A manual request on valid but not yet stabilized 21 may wait up to six minutes;
it never leaves before three valid reports and the ACK spacing requirement.
Mode, K1, limits, permissions and transport are rechecked before submission.
Another acquisition is refused. A setting request cancels a waiting acquisition
or a resume request on 21; settings retain their own guards and are never queued.
A fault or USB generation change cancels a waiting request.

ACK21 from 21 can lead to 20, 22 or 23. ACK20/22/23 follow the page actually
received. An immediate 20→21 pair is handled after queue draining and one-second
stabilization. Navigation is bounded by six controls / six minutes; USB delivery
retains its 90-second bound and ACK observation its 180-second bound.

A request for one page can enter 24 instead. Departure therefore requires a
usable authorized exit: AIR, settings writes, temporary-return permission,
configured active K1, known current mode and an admissible 0.5 °C variation.
Otherwise it is refused with feedback. Automatic K1 return is not qualified for
AquaAIR; its decoding and guarded individual research primitives are separate.

## Monitoring and permissions

Monitoring receives 24 at its native cadence, without repeated ACKs.
`technical_monitoring_duration` defaults to 10 min (1–60 min), measured from the
session's first valid 24, not the button press. The access-navigation budget
no longer cuts monitoring short once 24 is received. At the selected duration,
a 90-second exit-initiation window is allowed; an engaged K1 transaction and
journal retain their own confirmation/reconciliation guards. **Resume normal
operation** requests exit without interrupting an in-flight transfer. A maximum
duration triggers a return attempt, not a guarantee that the PAC obeys it.
A spontaneous return also ends monitoring.

```yaml
aldes_usb:
  model: AIR
  allow_writes: true
  energy_poll_interval: 15min
  secondary_polling:
    enabled: false
    allow_temporary_setpoint_return: false
  technical_monitoring_duration: 10min
```

This daily configuration refuses excursions needing K1 return. For a deliberate
technical session, set `allow_temporary_setpoint_return: true`. With
`enabled: false`, this permits guarded manual excursions without periodic technical
polling. Developer mode is not required and does not grant either permission.

Experimental periodic polling uses `enabled: true`, `technical_interval: 15min`
(minimum 5 min) and `configuration_interval: 6h` (minimum 15 min). Spontaneous
reports postpone due times. At 15-minute technical intervals, up to 96 temporary
K1 changes plus restoration (192 writes/day) are possible. Missing initial reports
retry after the interval measured from the previous departure, never in a tight loop.

## Limits and transactional K1 return

Built-in limits are heating 16–24 °C and cooling 22–31 °C, from the
[shared Aldes manual](https://assets.aldes.fr/assets/docsFR/t.one-aquaair-t.one-air-notice-d-utilisation.pdf).
They do not make a heating-only installation reversible or define ECS bounds.
Priority is coherent 22 → explicit identity/model-bound cache → YAML fallback →
built-in limits. The optional fallback values only validate commands locally;
they never reconfigure the PAC. Effective limits/source are diagnostic entities.

To leave 24, reread K1 in a **fresh 24**. Prefer −0.5 °C in heating and +0.5 °C in
cooling, choosing the opposite direction at a limit if admissible. Thus 16 °C in
heating may use 16.5 °C. Persist the restoration journal **before transmission**;
confirm with a new matching 21 after USB completion. Restore only while the current
value is still the temporary value and the mode matches. A different observed
value is preserved as an external modification.

USB events received during NVS commit defer submission until queue draining and
evidence rechecking. They are not treated as a permanent refusal. Other refusals
retain their reason. A restoration engaged before reboot is not blindly replayed;
uncertainty stays visible and requires checking the IHM. There is no conditional
write in the protocol: an external change during transmission, or to exactly the
temporary value, cannot be distinguished reliably.

## Invariants and refusal feedback

One controller serializes energy, manual/periodic acquisition, user commands and
restoration. No reset is used as a neutral return from 24. No ordinary setting
is retried automatically. The K1 journal is a constrained reconciliation mechanism,
not a desired-state queue. Faults, generation changes, mode changes, stale evidence,
NVS errors and exhausted budgets fail closed.

`Last message` identifies the first obstacle: return authorization, write permission,
model, K1, mode, limits, USB, persistence, competing operation or stabilization.
Several can be false at once. `Writes available` describes setting aptitude;
acquisition additionally needs three valid 21 reports. No 22 excursion is required
for ordinary settings: fallback limits already exist. Fresh 24 is required at
return, not as a prerequisite to departure.

## Validation before publication

Native tests exercise slow 20, partial acquisition, K1 at the minimum, NVS-commit
race deferral, return/restore, reboot/no replay, timed/explicit exit, limits and
invalidation. Schema/package cases and the T.One reference firmware builds complement them.
Hardware evidence includes successful AIR energy cycles and owner-reported manual
actions and 10-minute monitoring with K1 16→16.5→16. The latter has no complete
raw trace and does not qualify AquaAIR, cooling, arbitrary concurrent external
writers or abrupt power loss. See [compatibility](compatibility.md) and
[validation](validation.md) for the exact evidence.
