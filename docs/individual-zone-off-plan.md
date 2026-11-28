# Individual zone OFF and restore

This document records the implemented design, not a pending feature proposal.
It changes one zone's special zero setpoint; it does not change global Air mode
or establish the physical position of a damper.

## Native climate semantics

ESPHome climate traits are static. The native integration can display HEAT and
COOL even when the current global mode does not permit one. Requests incompatible
with the actual global Air mode are refused rather than silently changing the
whole installation. Use `air_mode` to change the PAC's global mode.

| Fresh report 21 | Climate mode / target | Interpretation |
|---|---|---|
| Zone target zero | OFF / remembered valid nonzero target if available | Individual stop, never ambient 0 °C |
| Nonzero target, global heating | HEAT / observed target | Active zone in global heating |
| Nonzero target, global cooling | COOL / observed target | Active zone in global cooling |
| Nonzero target, global Off | OFF / observed target | Global stop; do not infer individual stop |
| FFFF, invalid mode or stale report | Missing/unknown fields as appropriate | Never convert to zero or remember it |

OFF sends a masked zero only for the requested configured zone. Reactivation
restores the remembered confirmed nonzero target after normal write readiness
and current mode/range checks. Missing, invalid or now-out-of-range memory causes
refusal. While individually OFF, changing the temperature is refused. A global
mode change does not implicitly turn an individually OFF zone back on.

The ordinary transaction rules remain: explicit `allow_writes`, one command,
no replay, USB completion distinct from a newer matching report 21 readback,
and bounded optimistic display with rollback. An external Modbus/IHM zero or
nonzero change is reflected from actual reports. No `hvac_action`, fan mode or
vent-position state is inferred.

## Preferences and restore

Each climate stores its last valid nonzero confirmed target on change, using
ESPHome preferences and its existing identity. Unconfirmed optimistic values,
zero, NaN/FFFF and out-of-domain values cannot replace it. Keeping climate names
stable preserves that identity. Restore validates against effective heating or
cooling limits (PAC22/cache/YAML/built-in), not an old generic 16–30 interval.

ESPHome can defer flash synchronization. A software restart was checked; sudden
power loss was not qualified. Restoring local memory does not issue a command at
boot and does not restore global Air mode. Re-enabling requires a deliberate
user action against fresh current observations.

## Evidence and limits

Native tests exercise zero masks on all six zones, invalid restore values,
external changes, global mode compatibility, preferences and reboot. AIR K1 in
heating was independently checked through USB and Modbus: 17.5→0 at 10:39:31,
restore at 10:41:51, OFF again, ESP32 software restart at 10:43:42 and restore
confirmed at 10:45:31 on 27 November 2026. The owner also reported Modbus→USB
state reflection. This does not qualify cooling, K2–K6 individual OFF, arbitrary
PAC variants or abrupt power loss. See [validation](validation.md).
