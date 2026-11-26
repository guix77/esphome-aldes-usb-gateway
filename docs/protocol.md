# Implemented protocol

Offsets are zero-based within a **complete** frame. Layouts and masks follow
the pinned Aldes Pilot sources, not Modbus. Binary captures and command vectors
are facts from the cited sources; no proprietary PAC firmware is included.

## Framing

PAC to device: `FA FD LEN FF OPCODE ... FE CHECKSUM`, or the local reply
signature `FF FD`. `LEN` is the total byte count,7–255, including the checksum.
The sum of every byte including the checksum is zero modulo256. The checksum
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

The decoder requires exactly 90 bytes, `FF FD 5A FF 21`, FE at88 and a valid
checksum. The report's calendar may be unset or wrong without invalidating
otherwise valid settings. There is no automatic calendar correction.

| Offset | Type | Meaning |
|---|---|---|
| 5–8 /9–12 | LE32 FAT date/time | Vacation departure / return; zero means absent |
| 13–24 | Six LE16 /100 | K1–K6 setpoints |
| 53–64 | Six signed LE16 /100 | Zone temperature values |
| 73 | U8 | ECS gauge0–100;24/25 is reported as the lowest IHM bar |
| 77–80 | LE32 FAT date/time | PAC local clock, retained by decoder |
| 81 | U8 | Global air mode |
| 82 | U8 | ECS mode |

FAT dates use year 1980+(bits 25–31), month 21–24, day 16–20, hour 11–15,
minute 5–10, second=(bits0–4)×2. Impossible dates, including leap-day errors,
are reported as invalid. These are PAC-local timestamps, not Unix time.

Zero setpoint means no setpoint in one confirmed K2 reading; it does not prove
physical zone shutdown. The climate target shows missing data
for zero. Candidate temperatures0 andFFFF are suppressed as startup/missing
values; their meaning across all firmware versions is not established. The user reports that K1 and K2 agree approximately with nearby Aqara sensors;
K3 also became available after replacing its Aldes radio thermostat batteries. Other zones remain unconfirmed.

| Air value | Select option |
|---|---|
| 0 | Off |
| 1 /2 | Heating Comfort / Heating Eco |
| 3 /4 | Heating Program A / Heating Program B |
| 5 /6 | Cooling Comfort / Cooling Boost |
| 7 /8 | Cooling Program C / Cooling Program D |

ECS values0/1/2 map to Off/On/Boost. Unknown modes do not become invented select
options. The ECS entities are opt-in, especially on a T.One AIR.

## Settings 0x10

`FD FA 58 FF 10 ... FE checksum`,88 bytes. Unchanged controllable fields are
FF; offsets 53–72 retain the captured twenty zeros. This is not a copy of a
report21 and not a fully FF-filled frame with an arbitrary changed byte.

- Setpoint: one LE16 at13+2×(zone−1). Every other K1–K6 field remainsFFFF.
- Air: only 81 changes, ECS remainsFF.
- ECS: only 82 changes, air remainsFF.
- Clear vacation:5–12 become eight zeros, all setpoints and modes remain masked.

The encoder rejects nonfinite/out-of-range/off-grid temperatures, unknown
zones/modes and zone OFF. Range16–30°C, step0.5°C follows upstream's supported
guard, not a claim that the IHM accepts every value in every air mode. Reported
IHM bounds16–24 heating and22–31 cooling from RD13 are installation-specific;
they are not silently substituted for the upstream validated write range.
There is no multi-field group write, command queue or automatic reconciliation.

## Recovery controls

Only the following allowlist can be emitted automatically, and only after a
fresh complete report of the corresponding page:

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
recovery transmission; three 21 frames establish readiness. An unsupported
page, stale evidence, an exceeded budget or transport failure blocks recovery.
There is no speculative ping/pong, Modbus initialization, `41 21`,43/23 or44/24.

## Experimental 0x23–0x28

These are **prepared passive decoder functions**, tested with synthetic layouts.
They are not Home Assistant energy entities or a refresh service. Nothing
navigates from21 to fetch them. If encountered at boot, recovery may advance
25–28 using the allowlist above;23/24 stop that recovery instead of using a
settings write to escape. Raw logging can preserve received frames for analysis.

The layout source is [RD13, HACF #619](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619),
also reviewed in upstream COMMUNITY_PROTOCOL.md. Reproduction on this target
and robust refresh are pending.

| Page | Length | Passive interpretation |
|---|---|---|
| 23 | 119 | Four programs×seven days, LE32 words from 5; low 24 bits are hourly Comfort flags, bit 0=00h. Upper 8 bits retained without interpretation. Day alignment needs verification. |
| 24 | 87 | Signed LE16 raw centidegrees at 45(outside),47/49(ECS top/bottom),57(gas),61(outside exchanger),75(compressor outlet). Pressure at 63 remains a raw candidate; valve angle at 29 remains raw. |
| 25 /26 | 175 | Seven 24-byte blocks of six LE32 values from 5. Page26 block6 starts149. |
| 27 | 151 | Six raw 24-byte blocks; archival interpretation has no verified dates. |
| 28 | 127 | Five raw 24-byte blocks; no invented month labels. |

RD13 identifies the first three energy values as ECS/cooling/heating kWh and
the next three as tariff-weighted milli-euros. Only the raw integers are
returned here. No universal money scale, archive chronology or total-increasing
HA state class is inferred. Page24 offset 65 reported−40°C with an absent probe;
that is not generalized to all temperature fields. Unknown offsets stay unknown.

Each decoder rejects wrong lengths, opcodes and checksums. Future publication
must add receive timestamps per page and truthful age/availability. RD13's
three-hour expiry is not permission to present startup data as current.

## Report21 Home Assistant exposure

| Field | Native ESPHome entity / configuration |
|---|---|
| Setpoints 13–24 | Zone climate target (°C), the only setpoint entity |
| Temperatures 53–64 | Zone climate current; optional `temperature` sensor (°C, temperature class, measurement state class, normal category) |
| Departure 5–8 | Optional `vacation_departure` timestamp text sensor |
| Return 9–12 | Optional `vacation_return` timestamp text sensor |
| Clock 77–80 | Optional `pac_clock` text sensor (timestamp class, Diagnostic), with required `time_id` |
| Air 81 | Optional `air_mode` native select, all nine reference values 0–8 |
| ECS 82 | Optional `ecs_mode` native select, Off/On/Boost = 0/1/2 |
| ECS gauge 73 | Optional `ecs_level` sensor, %, 0–100 including raw 24 |

Verified against Alexandre's `report21.py` and `report_clock.py`: byte offsets,
little-endian order, signed centidegree zone temperatures, mode ordering and FAT
calendar fields agree. Existing zero/FFFF temperature and zero setpoint
suppression is preserved for this validated installation. Unsupported mode and
gauge values are unavailable, not clamped or inferred. Invalid FAT clock dates
do not discard otherwise valid report21 data. Clock conversion uses ESPTime's
standard configured timezone and emits UTC; spring DST gaps are rejected by
round-trip verification, ambiguous fall times use ESPHome's standard-time rule.

This audit concerns semantic report fields. Reference metadata such as frame
hashes and validation commentary are not PAC fields and are not added as entities.

Vacation timestamps share the clock conversion and timezone. Zero, invalid or
stale dates are unavailable independently; neither is a writable date entity.
