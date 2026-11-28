# Implemented protocol

For an implementation-independent summary of observed navigation, evidence and
open questions, see [USB navigation findings](usb-navigation-findings.md).

Offsets are zero-based within a **complete** frame. Layouts and masks follow
the pinned Aldes Pilot sources, not Modbus. Binary captures and command vectors
are facts from the cited sources; no proprietary PAC firmware is included.

## Framing

PAC to device: `FA FD LEN FF OPCODE ... FE CHECKSUM`, or the local reply
signature `FF FD`. `LEN` is the total byte count,7–255, including the checksum.
The sum of every byte including the checksum is zero modulo 256. The checksum
is the two's complement of the preceding sum, not CRC8-DARC.

Device to PAC uses `FD FA`. Every write is built from the captured 88-byte
template. An IN completion means the PAC USB host received the transfer; it
does not establish that its settings changed.

USB packets have at most64 bytes. A short packet or ZLP ends a transfer. A
partial frame at that boundary is discarded. Bus reset, loss, RX error and
fragment expiry also discard assembly. A complete valid outer frame consumes
its payload without scanning nested signatures. An invalid complete frame is
discarded as a unit so nested payloads cannot masquerade as live reports.

The Pico firmware's internal FA-only parser is not copied blindly: upstream
Python `raw_audit.py` recognizes FF-FD as well, and `report21.py` requires that
signature for the local 90-byte layout. This implementation follows that
distinction. A FA-FD21 of unknown shape is not decoded as a known local report.

## Main report 0x21

For a byte-by-byte inventory, corpus counts, unknown fields and differential
investigations, see [the report 21 reverse-engineering audit](report21-reverse-engineering.md).

The decoder requires exactly 90 bytes, `FF FD 5A FF 21`, FE at 88 and a valid
checksum. The report's calendar may be unset or wrong without invalidating
otherwise valid settings. There is no automatic calendar correction.

| Offset | Type | Meaning |
|---|---|---|
| 5–8 /9–12 | LE32 FAT date/time | Vacation departure / return; zero means absent |
| 13–24 | Six LE16 /100 | K1–K6 setpoints |
| 53–64 | Six signed LE16 /100 | Zone temperature values |
| 73 | U8 | ECS gauge0–100;24/25 is reported as the lowest IHM bar |
| 75–76 | LE16 /100 | Active temperature setback candidate in °C, published from the report |
| 77–80 | LE32 FAT date/time | PAC local clock, retained by decoder |
| 81 | U8 | Global air mode |
| 82 | U8 | ECS mode |
| 83 | U8 | Experimental valve routing candidate, unconfirmed |

FAT dates use year 1980+(bits 25–31), month 21–24, day 16–20, hour 11–15,
minute 5–10, second=(bits0–4)×2. Impossible dates, including leap-day errors,
are reported as invalid. These are PAC-local timestamps, not Unix time.

Zero is a special individual-OFF setpoint, not ambient 0 °C or proof of damper
position. The climate shows OFF with its valid remembered target when available;
FFFF is missing. Candidate measured temperatures 0/FFFF are suppressed as
startup/missing values. K1/K2 agree approximately with nearby independent sensors;
K3 became available after radio-thermostat battery replacement. Other zones
remain unqualified. See [individual OFF](individual-zone-off-plan.md).

| Air value | Select option |
|---|---|
| 0 | Off |
| 1 /2 | Heating comfort / Heating eco |
| 3 /4 | Heating program A / Heating program B |
| 5 /6 | Cooling comfort / Cooling boost |
| 7 /8 | Cooling program C / Cooling program D |

ECS values0/1/2 map to Off/On/Boost. Unknown modes do not become invented select
options. The ECS entities are opt-in, especially on a T.One AIR.

## Settings 0x10

`FD FA 58 FF 10 ... FE checksum`,88 bytes. Unchanged controllable fields are
FF; offsets 53–72 retain the captured twenty zeros. This is not a copy of a
report 21 and not a fully FF-filled frame with an arbitrary changed byte.

- Setpoint: one LE16 at 13+2×(zone−1). Every other K1–K6 field remainsFFFF.
- Air: only 81 changes, ECS remainsFF.
- ECS: only 82 changes, air remainsFF.
- Clear vacation:5–12 become eight zeros, all setpoints and modes remain masked.

The normal temperature encoder rejects nonfinite/out-of-range/off-grid values
and unknown zones. Individual OFF uses a separate zero-setpoint command.
T.One AIR/AquaAIR use mode-specific limits: report 22, bound persistent cache,
local YAML fallback, then Aldes defaults 16–24 heating / 22–31 cooling, step0.5°C.
See [acquisition](automatic-acquisition.md) for manufacturer references and limits.
There is no multi-field group write or command queue. Ordinary settings are never
automatically reconciled; temporary K1 return alone has a constrained durable journal.

## Recovery controls

With `automatic_recovery: true`, only the following recovery allowlist is used,
and only after a fresh complete report of the corresponding page. This narrow
recovery mechanism is distinct from deliberate acquisition and periodic energy:

| Current page | Exact bytes |
|---|---|
| 20 | `FD FA 08 FF 40 20 FE A4` |
| 25 | `FD FA 08 FF 45 25 FE 9A` |
| 26 | `FD FA 08 FF 46 26 FE 98` |
| 27 | `FD FA 08 FF 47 27 FE 96` |
| 28 | `FD FA 08 FF 48 28 FE 94` |

This is an evidence-driven response to the page actually received, never a
timer-based five-command list. The next page need not be the numerically next
one. Each control is reserved durably once per episode. A fresh 21 stops all
recovery transmission; three 21 frames clear the recovery episode and restore
recovery readiness. Write readiness after clean startup follows the rule below.
An unsupported
page, stale evidence, an exceeded budget or transport failure blocks recovery.
There is no speculative ping/pong, Modbus initialization, `41 21`,43/23 or44/24.

## Experimental 0x23–0x28

Reports 20/22/23/24/26 now supply optional native entities, with model-specific
24 decoding and explicit lifetime rules. Energy is polled every 15 min in the
packages; other reports are requested on demand. The component default energy
interval is zero. Experimental periodic secondary polling requires explicit
configuration and is not part of the daily default. The narrow recovery path
still stops on 23/24; the acquisition controller is separately authorized.

| Page | Length | Interpretation and limits |
|---|---|---|
| 20 | 41 | TOP/BOT LE16 at 5/9; remaining identity/capability fields mostly unknown |
| 22 | 112 | Four LE16 /100 mode limits at 9/11/13/15; tariffs /1000 at 87/89 |
| 23 | 119 | Four programs × seven LE32 day words from 5; low24 bits hourly Comfort, bit0=00h; upper byte unknown, Monday-first not universally qualified |
| 24 AIR | 87 | Outside45 /100; fan 39 /10; compressor target 41/actual 43 /10; Th5/Th6/Th3/ThoR1 at 51/53/59/67 /100; unknown55 /100 without physical unit |
| 24 AquaAIR | 87 | Community mapping: outside45, DHW47/49, gas57, outside exchanger61, compressor outlet75 /100; fan 39 /10; not AIR identities |
| 25 /26 | 175 | Seven 24-byte blocks of six LE32 values from 5; 26 final block starts149, three energy totals kWh then three costs milli-EUR |
| 27 | 151 | Six raw 24-byte blocks; archival chronology not verified |
| 28 | 127 | Five raw 24-byte blocks; no invented month labels |

Only the 26 final cumulative block is published as energy/cost entities. Other
blocks stay raw; no archive dates are inferred. Costs use statistical class
`total` because tariff changes can lower the estimate; energies use
`total_increasing`. Live 24 becomes unavailable immediately on exit/staleness,
whereas cumulative 26 and observed settings remain retained. See [catalogue](entities.md),
[data policy](data-policy.md) and the [0x24 audit](report24-reverse-engineering.md).
Each decoder rejects wrong lengths/opcodes/checksums. Community sources include
[RD13, HACF #619](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619).

## Report 21 Home Assistant exposure

| Field | Native ESPHome entity / configuration |
|---|---|
| Setpoints 13–24 | K1–K6 climate target (°C), the supported zone control |
| Temperatures 53–64 | Zone climate current; optional `temperature` sensor (°C, temperature class, measurement state class, normal category) |
| Departure 5–8 | Optional `vacation_departure` timestamp text sensor |
| Return 9–12 | Optional `vacation_return` timestamp text sensor |
| Clock 77–80 | Optional `pac_clock` text sensor (timestamp class, Diagnostic), with required `time_id` |
| Air 81 | Optional `air_mode` native select, all nine reference values 0–8 |
| ECS 82 | Optional `ecs_mode` native select, Off/On/Boost = 0/1/2 |
| ECS gauge 73 | Optional `ecs_level` sensor, %, 0–100 including raw 24 |

Verified against Alexandre's `report21.py` and `report_clock.py`: byte offsets,
little-endian order, signed centidegree zone temperatures, mode ordering and FAT
calendar fields agree. Zero/FFFF measured temperatures remain unavailable;
a zero setpoint now represents individual Climate OFF on the reference AIR.
Unsupported mode and
gauge values are unavailable, not clamped or inferred. Invalid FAT clock dates
do not discard otherwise valid report 21 data. Clock conversion uses ESPTime's
standard configured timezone and emits UTC; spring DST gaps are rejected by
round-trip verification, ambiguous fall times use ESPHome's standard-time rule.

This audit concerns semantic report fields. Reference metadata such as frame
hashes and validation commentary are not PAC fields and are not added as entities.

Vacation timestamps share the clock conversion and timezone. Last dates are retained
between pages and PAC loss; a newly received zero/invalid date clears that field.
Neither is a writable date entity.

<a id="observations-de-navigation-sur-la-tone-air"></a>
## Navigation observations on T.One AIR

Owner reports on one AIR, with incomplete raw logs for several trials:

- ACK21 from 21 led to 20,22 or23; ACK22 from 22 to 23 or24; ACK23 from 23 to 24.
- ACK24 from 24 led to exact Ping4A. Pong13 returned to 24, or21 when a setting
  had changed. 24→ACK24→4A→ACK21 stayed on 4A for >3 min; Pong returned to 24.
- ACK25 from 24 led to 26 twice; ACK26 returned to 21 or24 depending on prior page.
  ACK27 from 24 led to 28; ACK28 from 28 returned24. ACK20/21/22/23/26/28 on 24
  did not leave24 during those observation windows.
- The 21→ACK25→26→ACK26→21 loop was subsequently checked manually and
  automatically without setpoint change. ACK23/22 on 21 separately delivered
  but yielded 21 after recognized interruptions. ACK21 yielded 20; ACK20 delivered
  after 67.8 s then20 immediately21; another ACK21 yielded 23, ACK23 yielded 24.

This does not establish pure acknowledgements or deterministic selectors.
Delivery delay and subsequent application reaction are different intervals.
The [navigation synthesis](usb-navigation-findings.md) includes a Mermaid graph.

### Actual changes versus neutral-return experiments

An unchanged-K1 USB rewrite from 24 did not return21. An actual Modbus K1 change
preceded21 by13.5 s; interface and value both changed, so causation was not isolated.
HP tariff22[87–88], LE16 milli-EUR/kWh, changed `0E01`→`0F01` (0.270→0.271)
with the independent tariff change. A tariff change from 20 preceded22 without
ACK20; 22→ACK22→20 was also reported. This is compatible with category-dependent
notifications, not a general navigation rule or a USB tariff-write implementation.

Two actual **USB-only** K1 changes from 24 returned21:

| Request | USB completion | First valid21 | Target |
|---|---|---|---|
| 03:42:36 | 03:42:51.141 | 03:42:51.293 | 18→18.5 °C |
| 03:47:15 | 03:47:31.124 | 03:47:31.273 | 18→17.5 °C |

Both had a rejected hybrid containing the first 64 bytes of 24 and a21 suffix
before the valid21. Restore to 18 was reported confirmed with other targets and
Air mode preserved. These are actual regulation changes, not official navigation.
Complete raw logs are not published for these trials; receipt alone is not readback.

Soft reconnect, full TinyUSB reset and ESP32 restart did not guarantee21.
Historical K6-to 16 from 24 (request03:26:18.750, delivered03:26:31.446) yielded
24 at 03:26:31.452 and03:26:51.443, with no confirmed21/K6 readback. K4–K6 were
reported absent/zero; this neither establishes safe writes to missing zones nor
that the PAC ignores them. Those K6 and unchanged-K1 tools have been removed.

### Current manual K1 primitives

`experimental_k1_plus` / `experimental_k1_minus` now require developer mode **and**
`allow_writes`, configured active K1, ≤60 s same-generation 21/24 setting and
known active heating/cooling mode from 21 on that generation. Current/requested
values must fit effective mode limits and exact half-degree steps; USB, persistence
and serialization guards apply. Evidence is rechecked immediately before admission.
They send once, have no automatic undo/journal, and need a newer matching21 for
confirmation. The [developer reference](development.md) replaces historical,
now-obsolete descriptions of stale or permission-independent debug writes.

A passive trial received41 report 24 s then21 without gateway TX. First 24→first 21
was13min39.977 s; last 24→21 was20.010 s, targets18.5/18/16 and Heating comfort
unchanged. It contradicts a universal six-minute timeout, not every possible
internal notification hypothesis. Later spontaneous returns occurred after 4 min,
2min20 s and60 s. A ten-minute monitoring session did **not** spontaneously return
despite changed temperatures; see [evidence](validation.md#reported-follow-up--manual-acquisitions-and-technical-monitoring).
The journaled automatic K1 return is a different mechanism described in
[acquisition](automatic-acquisition.md).

The 26 final block matched IHM heating3145 kWh /849.15 EUR, cooling119 kWh /32.13 EUR,
total 3264 kWh /881.28 EUR. Byte evidence is in [captures](captures/README.md).

## Secondary entities implemented from the AIR capture set

`model: AIR` (default) and `model: AQUAAIR` select different 24 mappings.
Stable secondary information, configuration and cumulative counters retain their last
observation in RAM. Instantaneous 24 data is invalidated immediately on leaving
24, communication loss or freshness expiry; see [data policy](data-policy.md). Nothing is
published before a complete checksum-valid report. Unchanged values are suppressed.

| Report | Exposed fields | Evidence / limits |
|---|---|---|
|20|TOP/BOT version words, LE16 offsets 5/9|Raw version numbers; no invented model or serial number|
|22|Heat min/max and cool min/max, LE16 offsets 9/11/13/15 /100; peak/off-peak tariff offsets 87/89 /1000|HP confirmed by 0.270 → 0.271 controlled change; HC later corroborated by owner-reported 0.207→0.208 change|
|23|Program A/B/C/D, seven LE32 day words from 5|Text: seven six-digit hexadecimal masks, Monday first, bit0=00h; only low24 bits interpreted; upper bits unknown|
|24 AIR|Outside temperature45 /100; compressor target 41 and actual 43 /10|IHM photo at 20:52 confirms15 Hz and34.7 Hz versus15/35 in nearby capture; not millisecond-synchronous|
|24 AquaAIR|Outside45, DHW47/49, gas57, outside exchanger61, compressor outlet75 /100|Community mapping; not transferred to AIR|
|26|DHW/cooling/heating energies and summed total; same costs|Final block149: six LE32; kWh then milli-EUR. Captured119/3145 kWh and32.13/849.15 EUR match rounded IHM|

Numeric technical fields are diagnostic. Energies use kWh/energy/total_increasing;
costs use EUR/monetary/total. AIR omits all DHW entities. Zero energy
is valid. -40C in technical fields is treated as unavailable. No damper/action
state is derived. No runtime reset of an energy counter is invented.

On AIR, offsets 39 (/10 fan rpm),51/53 (Th5/Th6),59 (Th3),67 (ThoR1)
are confirmed against the IHM; this validation does not extend to AquaAIR. Offset 75 is not compressor-outlet temperature on
AIR: the heating capture remains near30C while IHM shows about 59C. Offsets 25/37,
pressure, current, EEV and other undocumented values stay unexposed. AIR
offsets55–56 remain documented numerical observations with provisional /100
scaling, without an entity or a physical unit attributed to them. The 22
word at 87 was 270 in the local capture; the owner subsequently confirmed its
HP tariff association through a 270 → 271 variation (see above). The read-only
tariff entities are diagnostic and enabled by default; no USB tariff write is
implemented. They retain the last observations across page changes without a fixed expiry.

`active_temperature_setback` exposes 21 offsets 75–76 LE16 /100 °C as a
read-only diagnostic sensor. It publishes the actual received value, not a
value derived from Air mode or an adjustment to Climate targets. On T.One AIR,
0 °C in Comfort and 2 °C in Eco with a one-report delay strongly support the
interpretation; the scale has not been checked with a third value. Like other
21-derived observations it becomes unavailable when 21 is not active/fresh.

`valve_routing` is an optional read-only, diagnostic text sensor, disabled by
default and independent of developer mode. It maps 21 offset 83: 0 Initialization,
1 Domestic hot water, 2 Air, 3 Standby, 4 Safety standby, 5 Switching; other
values are shown as `Unknown (N)`. The mapping is **unconfirmed**: on the
reference T.One AIR, 83 has consistently been 2 while the independent Modbus
sensor indicates Air. The older gateway's Modbus register 0x0064 and TOUG's
register 6021 provide semantic clues, not proof that the USB field has the same
meaning or encoding. No transition has been observed on the AIR without DHW.
Community validation on an AquaAIR, with simultaneous USB and independent
observations across routing transitions, is requested. The value does not gate
writes, Climate availability or any internal decision. As with other 21 data,
it becomes unavailable when 21 is not active/fresh.
No historical month/date/period is assigned to 25/27/28.

`energy_poll_interval: 0s` disables periodic acquisition. An explicitly enabled
interval must be at least15 min. Energy acquisition starts only
from three fresh21 reports, submits ACK25 once, waits for 26 and USB delivery,
submits ACK26 once after the shared5 s minimum, then ends on a valid fresh21.
The owner observed fast write availability after a manual `21 → 26 → 21`
cycle; automatic-cycle hardware validation is documented in the afternoon session. See the
[hardware record](validation.md#return-from-24-and-write-readiness27-november).
One cycle lasts at most180 s; unexpected pages/refusals stop it without retries.
The daily packages enable energy acquisition every 15 min; repeated AIR cycles
were checked. Technical24 excursions remain on demand by default, with explicit
K1-return authorization. Manual ACKs cannot overlap an active periodic cycle.

## Individual dampers: findings and unknowns

No direct individual vent state was identified in21/24 on the reference AIR.
All closed, K1 only, K3 only and K1+K3 combinations did not establish a mapping.
24[25–26] was0 stopped and3 in all tested heating combinations, so it is neither
a direct count nor mask in these cases. Unknown21 fields did not change with
opening independently of target changes. In a reported K1 18→20 trial, K1/K2
opened (K2 naturally) while21[86] remained 0A with zero then two dampers open.

| Time | Open dampers | 25–26 | 37–38 | 39–40 | 41–42 | 43–44 | 83–84 |
|---|---|---:|---:|---:|---:|---:|---:|
| 03:47:11 | none | 0 | 0 | 0 | 0 | 0 | 0 |
| 04:00:51 | K1 K2 | 3 | 290 | 3320 | 391 | 390 | 134 |
| 04:01:11 | K1 K2 | 3 | 289 | 3251 | 391 | 387 | 131 |
| 04:15:11 | K1 K2 K3 | 3 | 296 | 3592 | 545 | 542 | 30 |
| 04:15:31 | K1 K2 K3 | 3 | 296 | 3592 | 545 | 542 | 30 |
| 04:16:11 | K1 K2 K3 | 3 | 296 | 3598 | 545 | 542 | 30 |
| 04:22:51 | K2 K3 | 3 | 284 | 3064 | 195 | 195 | 195 |

These are owner-provided LE16 values, not a complete raw trace. 39/10 rpm is now
corroborated as indoor fan speed on AIR, but TOUG remote-control register 61 /10
has no simultaneous equality measurement here. 37 does not directly equal fan
target or flow. 83 is the low byte of 43, not a second full frequency. Fan/probes
are enabled diagnostics on AIR; AquaAIR's fan mapping remains unconfirmed and
disabled by default. Live24 invalidation does not change navigation.

The old Modbus gateway's accessible inventory was eventually14 entities, with
numeric statistics only for its main temperature. Its damper signals come from
GPIO, not Modbus registers; reference debounce/polling delays are not proof of
the installed configuration. Last-changed times cannot reconstruct binary history.
At one consultation K2/K3 last turned on 03:55:17/04:11:44, K1 last turned off04:18:42;
main-temperature aggregates were18.18 for 04:00–04:05 and18.18–18.31 for 04:10–04:15.
These are not second-level simultaneous USB comparisons.

Research leads include TOUG remote-control channel register 5029 (`0x13A5`),
[HACF #580](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/580) .hst decoding,
and unknown USB reports/commands. The remote-control and user Modbus address
spaces are different. No direct match in these reports/windows does not prove
that USB lacks the information. No vent position or climate action is inferred.

## Write validation and availability update

The owner validated the read-only entities on AIR after OTA, and the energy
loop twice, including increasing energy/cost values. Package energy polling is
15 min; periodic technical polling is disabled in the daily reference configuration. Native tests remain separate from the hardware write evidence recorded below.

Settings writes keep the observed masked88-byte template: only the targeted
setpoint/mode or vacation dates change. No RX frame is copied into a write.
AIR rejects ECS writes; AquaAIR accepts configured ECS entities. Valid22 bounds, bound persistent cache, optional YAML limits and finally
mode-specific Aldes fallback are applied, with half-degree steps. USB completion only starts readback
waiting; only a newer matching21 can confirm the setting. Consultations and
writes are serialized; no automatic retry occurs on uncertain delivery.

The former unchanged-K1 rewrite and experimental K6 write tools have been
retired, along with the three Advance buttons. Manual Debug K1 ±0.5 °C remain
available with explicit write permission, fresh K1 evidence and mode-specific
effective limits. See [current developer tools](development.md) for their guards
and the distinction between elementary commands and acquisition orchestration.
Historical experiments below retain their original observations.

USB mounted, recent valid PAC communication, fresh21, and write readiness
are separate diagnostics. Report age is now labelled Report 21 age; last valid
report age includes secondary pages. Valid communication never bypasses the
21 readiness requirement for writing.

A spontaneous 24→21 return with unchanged observed setpoints has now been
reported after about 13 min 40 s (see the hardware validation). Its trigger and
repeatability remain unknown, including the possibility of a same-value internal
notification. Earlier spontaneous setpoint changes also predate the USB gateway.
No automatic navigation or corrective heuristic is justified by this occurrence.

## Report 21 offset 86 investigation after first hardware write

All 245 historical21 frames in the original local capture set contain09 at 86,
across14 distinct setpoint/air/ECS configurations, including Air OFF. In the
20:59–21:00 window documented as K1/K2 open, K3 closed, it remains09. The owner
now reports K1/K3 open, K2 closed; the corrected post-write frame contains0A.
09 XOR0A =03, so two bits changed. There is no demonstrated bit-to-zone mapping.
The historical capture set does not timestamp all physical damper states, and
setpoints cannot substitute for them. A universal counter incrementing on every
parameter modification is not supported by the historical constant09 despite
multiple setting changes. A counter specific to some USB writes, or another
operating/session state, remains possible. One09→0A observation does not prove
any interpretation. No entity or control behaviour is derived from this byte.

## Write readiness and diagnostic refinements after the 27 November trials

A clean initial connection earns session-local transport stabilization on its
first valid fresh21 report. A genuine transport fault, disconnect or subsequent
USB reset revokes it and requires three fresh21 reports.
After normal navigation, it survives valid secondary reports and recognized
interruptions: the first new valid, fresh21 restores write availability. A
secondary page never itself authorizes a write. The separate recovery readiness and its budgets retain
their three-report rule. Admission is also snapshotted across a settings write,
so a matching readback can restore aptitude after an isolated checksum rejection.
The rejected frame is never accepted or repaired: TX_DONE and a newer, valid,
matching21 are still required.

The initial enumeration reset is distinguished from later USB resets. Native
tests exercise this distinction. Fast startup and a confirmed write before the
third report were validated on the reference hardware; recovery after an actual
disconnect remains to be validated. See the [hardware record](validation.md#fast-startup-and-feedback-hardware-check).
No configuration option changes these rules.

Only one checksum rejection after TX_DONE qualifies for fast restoration. A
second rejection, another framing fault, stale origin report, timeout, transport
fault, reset or disconnect revokes eligibility. A secondary report during a
pending write revokes pending restoration eligibility; it cannot confirm a
write. A recognized interruption is not treated as a transport fault. The
energy loop finishes on the first fresh21 after its return command, while the
normal transaction and USB-idle guards continue to apply. No retry or command
replay is added, and write aptitude does not reset recovery budgets or blocks.

Writes available, actual settings admission, and Protocol status use a shared
readiness predicate covering write enable, persistence, live USB/generation,
queued events, shutdown/reset/reconnect, freshness and all concurrent operations.
`ready` means writes are available, including through the readback aptitude;
while pending, status is `usb_pending` or `awaiting_readback`. Active manual or
energy transactions report `protocol_transaction`. `Last command result` still
reports application confirmation separately. Ordinary diagnostics retain their
one-second cadence; age publication does not delay them.

Diagnostic counters are cumulative since boot and do not change frame acceptance:

| YAML key / entity name | Meaning |
|---|---|
| `invalid_frames` / Invalid frames | Existing aggregate, invalid + truncated, including recognized interruptions. Key, name and entity generation remain unchanged to preserve HA identity/history. |
| `recognized_interruptions` / Recognized report interruptions | Partial reports replaced by a complete, length/terminator/checksum-valid frame at a USB packet boundary. |
| `frame_errors` / Frame errors | Existing aggregate minus recognized interruptions: checksum, framing and incomplete-frame errors. |

The captured energy/write sequence therefore yields5 /2 /3 respectively. An
unverified prefix or mere header resemblance never counts as a recognized
interruption. Existing rejected-frame logs, validation and resynchronization
rules remain in effect.

Report 21 age (`report_age`) and Last valid report age (`last_report_age`) are
sampled for publication initially and at most once per10 seconds thereafter,
including diagnostic publications triggered by buttons/settings requests.
Unchanged values are suppressed as before. Internal clocks, the60-second
freshness threshold, transaction deadlines and binary availability checks are
unchanged; age display can lag the internal state by up to one sampling period.
All elapsed-time calculations retain unsigned rollover handling.

The owner subsequently validated successive K2 and K3 writes, rapid readiness,
the two error counters and 10-second age publication on the T.One AIR. See the
[hardware results](validation.md#hardware-validation-of-successive-writes-and-diagnostics).
Hardware validation of the recognized-interruption counter remains pending a
future energy cycle.


The noon27 November session corroborates four AIR probes and a spontaneous
24→21 return without an established cause, plus roughly80 s report 20 intervals;
see [validation](validation.md#noon-ihm-session27-november). Grouped log timestamps
do not guarantee actual receive times.


## Automatic acquisition implementation

See [automatic-acquisition.md](automatic-acquisition.md) for the opt-in shared controller, page-specific 0x20 freshness, durable AIR K1 return, concurrency limits and pending hardware qualification. The acquisition controller follows observed pages, including spontaneous returns, rather than assuming ACK destinations.

## Hypothetical additional report21 words

Possible continuations K7(25/65), K8(27/67), K9(29/69) and K10(31/71), with
two-byte target/temperature words, remain documentation-only. No K7–K10 entity,
climate or write is implemented. See the confidence and validation requirements
in the [exhaustive byte map](report21-reverse-engineering.md#complete-90-byte-map)
and [hypothesis evidence](report21-reverse-engineering.md#hypothetical-extra-slots-k7k10-28-november-2026).
The unknown55–56 word in24 likewise has no HA entity; its observations and
pressure/temperature hypotheses remain in the [report24 audit](report24-reverse-engineering.md).
