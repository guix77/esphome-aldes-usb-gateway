# Data availability, retention and persistence

## Three different stores

1. **Current state:** ESPHome may retain a last observation in RAM between
   acquisitions. It is not necessarily a live measurement. API disconnection
   independently makes entities unavailable in Home Assistant.
2. **Home Assistant Recorder:** history follows HA configuration and retention.
   Publishing unknown/unavailable does not erase older observations. This component
   changes no Recorder rule and never deletes history.
3. **ESP32 NVS:** only the functional safety/restore needs below are persisted.
   Retaining a value in HA does not require periodic flash writes.

Nonpersistent last observations survive a PAC disconnection while ESP32 stays
running, but not an ESP32 restart. They await a new report; HA history is not
silently imported to restore them.

## Policies by entity family

The [complete catalogue](entities.md) identifies every entity, its source and
visibility. These policies apply even when an entity is disabled in the HA registry.

| Family | Availability and invalidation | Local persistence |
|---|---|---|
| Zone climate, PAC room temperature, Air/ECS mode, ECS level, setback, valve candidate, Device clock | Only active/fresh 21, ≤60 s, mounted USB, trusted current generation; faults/page changes invalidate. Invalid clock/temperature also invalidates its field. External climate temperature follows its own sensor. | Only a confirmed nonzero climate target for individual OFF restore; never actual temperatures or global modes |
| Vacation departure/return | Retain last dates across page changes and PAC loss; a newly observed zero/invalid date clears that field | None; PAC stores its settings |
| Versions, raw PAC limits, tariffs, schedules | Retain last valid observation without arbitrary expiry; incoherent limit set ignored | Limits alone may enter identity-bound functional cache |
| Effective limits / source | Locally available using resolution priority; sources `report_22`, `persistent`, `yaml`, `builtin` | Cache only observed PAC limits, never YAML/built-ins |
| All 24 measurements: outside, fan, compressor frequencies, technical temperatures, unknown 55–56 | NaN immediately on another page, explicit monitoring exit, trust/communication loss or USB stop; also >60 s without valid 24. New valid reception restores them. Zero fan speed is valid; −40 °C sentinel invalidated where defined. | Never |
| 26 energy and costs | Retain last totals across pages/PAC loss; age available separately; costs may decrease after tariff changes | None; counters reside in PAC and history in HA |
| Last message | Last relevant local event until replaced, not a freshness measurement | None |
| Status, page, transaction and binary diagnostics | Recomputed current state; data availability uses ≤100 s on slow 20, ≤60 s on other pages; setting readiness still needs 21 | No published diagnostic state restored |
| Ages | Monotonic elapsed time, NaN before first observation; report ages distinguish stale live telemetry from retained totals | None |
| RX/framing/USB/descriptor/CDC counters | Current session/transport counters, not persistent history | None |
| Recovery attempts | Current safety-budget status, not energy or lifetime usage | Existing safety reservations survive restart |
| Buttons | One consumed request, no durable desired action | Only an engaged temporary K1 return has a constrained journal |

Optimistic display overlays **only** the accepted setting's climate/select fields
while one transaction is pending. The real report remains separate for all guards,
limits and readback. Failure/cancellation/expiry immediately publishes real values
or cached rollback, then resumes freshness invalidation. No optimistic value is
persisted or replayed. Measurements are never optimistic.

## NVS scope and limitations

- **PAC limits:** a coherent observed 22 is cached on change only when `pac_identity`
  (1–63 characters) and model bind it. Different identity/model ignores it. Without
  identity, use YAML/built-in fallback after reboot. This identity is declared by
  the installer, not verified from a decoded PAC serial number. Change it when
  replacing the PAC; another PAC under the same identity is indistinguishable.
- **Nonzero climate target:** one valid confirmed value, written on change using
  ESPHome preferences, enables deliberate reactivation of an individually OFF zone.
  It must remain valid and in the applicable range. Preferences can flush later;
  abrupt power loss may lose recent changes. Preserve climate names to retain the
  preference identity. No startup mode/target is sent automatically.
- **Recovery/restart budgets:** reserve before an application recovery send or
  automatic stack restart. Commit failure blocks transmission. Restored hourly
  reservations remain charged for one new uptime hour; an unfinished episode is
  blocked until fresh 21 stabilization. Reboot cannot renew a budget.
- **Temporary K1 journal:** original/temporary target and transaction evidence
  permit bounded reconciliation. Restore only when matching current observations
  and mode allow it; never replay a restoration blindly after reboot. An external
  change is preserved; ambiguous outcomes require IHM inspection.

No tariff, schedule, energy, cost, clock, telemetry, log or user-request queue is
periodically persisted. ESPHome standard entities (for example an external sensor)
retain their own component rules. No vent-position or climate-action measurement
is fabricated from setpoint/mode. See [individual OFF](../research/protocol/individual-zone-off-plan.md)
and [acquisition safety](automatic-acquisition.md).

Discovery publishes only USB status and counters; raw events go to logs with a bounded volatile boot buffer. It never loads T.One journals, restores equipment settings or stores a packet archive in NVS. See [capture lifetime and loss limits](discovery.md#record-format-and-limits).
