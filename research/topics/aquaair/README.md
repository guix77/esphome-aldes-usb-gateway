# AquaAIR field feedback and open investigations

## Evidence and scope

The owner supplied the 6 December 2026 v0.3.2 field report in the
[T.One discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/1)
context and opened [issue #6](https://github.com/guix77/esphome-aldes-usb-gateway/issues/6).
The discussion's public page did not expose that comment when checked; the field
record uses the account supplied to the maintainer, while the issue was checked
on GitHub. No raw incident logs accompany either account. See the
[hardware record](../../validation/validation.md#aquaair-field-feedback--6-december-2026)
for installation details and independently compared readings.

## K1 confirmation investigation

**Reported:** 21 → 21.5 °C was announced confirmed, but the IHM stayed at 21
with the manual override icon. 21 → 22 °C worked. 22 → 21 °C was announced
confirmed at 08:25:11 CET; the icon disappeared but the IHM stayed at 22.
The next reported `0x21` at 08:25:51 read 22 again. The owner restored 21 on
the room thermostat; the IHM setpoint menu was read-only. This installation's
IHM accepts whole degrees. These observations establish a reported discrepancy,
not its USB cause.

**Code observation:** `setpoint_command` previously accepted exact half degrees.
The current command builder rejects fractional degrees for AIR and AquaAIR,
without rounding; measured/readback temperatures retain their precision.
`Session::observe` only confirms a setting while awaiting readback, after USB
completion, from a later valid decoded `0x21` whose zone word equals the command
value exactly. `matches` compares K1 at full-frame offsets 13–14 (UInt16 LE,
/100 °C). The adapter also publishes optimistic intentions; displayed target,
last result text and raw PAC readback must be distinguished. Confirmation does
not require the value to persist in later reports or an independent IHM match.

**Hypotheses, not fixes:** a transient matching report followed by a PAC/thermostat
reassertion could satisfy that rule. A mismatch in event/status correlation,
report assembly or the hardware's meaning of the word would require different
evidence. Neither icon behavior nor a later value identifies which occurred.
The whole-degree restriction addresses command validity; it does not explain the
failed integer 22 → 21 change. Confirmation logic is deliberately unchanged.

### Capture request for issue #6

Ask for a reproduction with the developer package's DEBUG/raw RX/TX logging,
not only HA history or the final status. Record the exact gateway revision,
ESPHome/PAC versions, global mode, schedules/vacation state and energy polling.
Capture at least three stable `0x21` reports before a single integer-degree K1
change the owner actually wants (for example 22 → 21), its complete TX, USB
completion, every complete/partial/invalid RX and command-status message, then
at least three `0x21` reports after the claimed confirmation. Include timestamps
for HA action, IHM value/icon and room-thermostat value, and any physical changes.
Keep other controls idle during this observation. Do not reproduce half-degree
writes with the revised firmware. Restore the intended setting on the thermostat
if needed and record the independently verified final state.

Preserve frame boundaries, byte lengths and checksums; redact credentials,
network identifiers, device identifiers and private calendar data using the
[capture guidance](../../reports/README.md#reproduce-and-contribute-evidence).
A redacted frame must say whether its checksum was recomputed. The maintainer
should compare the actual TX value, first eligible matching RX, publication
text and subsequent RX before proposing any confirmation change.

## Developer acquisition validation

The existing navigation/controller and durable K1 return are enabled on AquaAIR,
with the same serialization, freshness, effective-limit, USB-generation,
persistence, timeout, external-change and uncertain-delivery protections as AIR.
The temporary change is now exactly 1 °C in both models. Entry refuses a
fractional original K1, an inactive K1 or limits leaving no whole-degree move;
the controller prefers −1 °C in heating and +1 °C in cooling, using the other
direction only within effective limits. Fresh `0x24` K1 evidence is required
before the temporary write. Legacy half-degree return journals remain readable
after upgrade: restoration may send an admissible whole-degree original target;
a fractional original is refused and requires manual attention. An already-submitted
restore is never replayed. Restoration remains conditional on the observed
temporary target and mode, with no blind replay of uncertain restoration.

**Not hardware validated:** Edtech will validate report acquisition (`0x20`,
`0x22`, `0x23`, technical `0x24` and explicit return), actual temporary K1 and
restoration on IHM/thermostat, unchanged other zones and stable final `0x21`.
Compare tariffs/limits/versions only when reports are actually obtained.
The v0.3.2 refusal and no visible `0x24` action do not prove that the PAC lacks
these reports. The former AquaAIR guard ran before navigation; both refusals
and transport activity need logs if the new actions fail. Earlier AIR half-degree
return experiments do not hardware-validate the revised 1 °C operation.

## Unexposed DHW settings

No additional entity or write command is implemented from these leads.

| Setting | Independent information | USB identification leads and limits |
|---|---|---|
| DHW temperature setpoint | Not supplied in this report; obtain the IHM value, units and any automatic adjustment behavior. | Compare unknown `0x22` configuration words and `0x21`/`0x24` during normal operation. Existing `0x24` tank temperatures are measurements, not proof of a setpoint field. No candidate offset or write mask is established. |
| Household composition | IHM value reported as 4. | Look for a stable configuration field in `0x20`/`0x22`; compare equipped installations or an owner-intended change and restoration. One occurrence of 4 is insufficient. |
| Anti-legionella | IHM reported Off. | Unknown configuration bits/words in `0x22` or status fields in `0x21`/`0x24` are search areas only. Disabled configuration and an inactive cycle cannot be distinguished from zero alone; observe a naturally scheduled cycle if available. |
| All-electric mode | No setting/state observation supplied. | Compare independently identified mode with `0x21`/`0x24`; separate configured all-electric mode from a temporarily running resistance heater, Boost and routing. No bit mapping is established. |
| Anode status/maintenance/reset | Anode reset exists in the IHM; no USB behavior supplied. | Distinguish status/counter from a reset action. Unknown `0x20`/`0x22` metadata or `0x24` status are possible search areas, with no identified field. Observe legitimate maintenance only; do not trigger resets to search for bytes. |

These report families are hypotheses about where to look, not known parameter
locations. `unknown_83 = 2` and `unknown_86 = 9` at heating idle/full tank do
not identify DHW configuration. Record both across natural heating/DHW changes;
do not assign routing labels from Modbus without USB evidence. Likewise the
experimental T.Flow setpoint and other community Modbus mappings concern other
protocols/models and cannot supply AquaAIR USB offsets or command templates.

## Software validation of the changes

On 6 December 2026, `scripts/test.sh` passed with host address/undefined-behavior
sanitizers. It checks fractional-request rejection across both models, six zones
and heating/cooling, queued-request preservation, whole-degree acquisition return
and restoration safety on both models, and reconciliation of legacy half-degree
journals. Original hardware captures and upstream golden vectors remain unchanged;
obsolete fractional TX timelines are checked for rejection rather than claimed
as successful historical replay.

The pinned ESPHome 2026.11.0 Docker environment passed `scripts/check-config.sh`,
Web schema validation and generated entity-registration checks for standard,
developer and distribution profiles. `tests/check_release.py` checks metadata,
internal links and entity coverage only; running it does not create a release.
No firmware was uploaded and no new hardware validation is claimed.
