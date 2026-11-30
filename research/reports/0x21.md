# Report 0x21: complete byte inventory and differential analysis

Analysis of 27 November 2026; offsets in the complete frame, zero-based.
Constants are observations, not reserved bytes. This audit itself was passive;
subsequent owner experiments are identified separately.

## Corpus and method

**H:**245 complete checksum-valid90-byte `FF FD 5A FF 21` frames from 26 November.
[Public frames](../captures/frames.jsonl) are the same reconstructed/deduplicated
corpus with calendar redaction and recomputed checksum, not extra evidence.
Logs have gaps and separated sequences. **W:**56 complete valid RAW RX entries
23:53:10.590–00:11:10.593 in the private write log; nearby entries can represent
the same physical report. Fragments, invalid frames and TX are excluded.
[Published write pairs](../captures/writes-2026-11-27.json) are an anonymized subset,
not56 more independent reports. Fixtures, synthetic readbacks and golden commands
check implementation but add no hardware observations. IHM photographs are not
millisecond-synchronized with USB. Later reported trials lack a complete raw corpus.

`n` counts entries, Δ adjacent-entry changes **within** each corpus, never a
physical-event rate; no Δ is calculated across the H/W join. LE by default;
zero can be a value, sentinel, inapplicable field or part of a wider word.

## Developer entities and hypotheses

`unknown_sensor_75_76` exposes the unsigned LE16 raw value at offsets 75–76,
without a unit. The observed 0→200→0 sequence is consistent with a possible
Eco setback encoded in hundredths of a degree; that interpretation is not
assigned to the entity and needs independent values and controlled observations.

`unknown_sensor_83` exposes the raw unsigned byte at offset 83. The value 2
was constant on the observed AIR installation. Valve routing is a hypothesis
suggested by external Modbus/community mappings; no USB routing transition was
observed. Candidate labels from those external mappings are 0 initialization,
1 domestic hot water, 2 Air, 3 standby, 4 safety standby and 5 switching; the old
Modbus register 0x0064 and TOUG register 6021 do not prove equivalent USB encoding.
Validation needs simultaneous USB and independent routing observations, ideally
on AquaAIR during DHW/heating transitions. The entity does not assign these labels
or affect command admission. Both entities
belong exclusively to the developer package.

## Complete 90-byte map

| Offsets | Meaning / encoding | Evidence / limitations |
|---|---|---|
| 0–1 | FF FD local RX signature | Confirmed; unknown-shaped FA FD21 is not this layout |
| 2 | 5A=90 total length | Constant H/W |
| 3 | FF header | Exact meaning unknown, not proven reserved |
| 4 | 21 report | Constant by corpus selection |
| 5–8 | Vacation departure FAT LE32 | Zero H/W; later owner date/clear checks, public redaction |
| 9–12 | Vacation return FAT LE32 | Same limitations; each field validated independently |
| 13–14 | K1 target LE16 /100 °C | Local writes/readback confirmed; zero special OFF, not ambient0°C |
| 15–16 | K2 target LE16 /100 | Local writes/readback confirmed |
| 17–18 | K3 target LE16 /100 | Local writes/readback confirmed |
| 19–20 | K4 target LE16 /100 | Community mapping; absent/zero locally |
| 21–22 | K5 target LE16 /100 | Community mapping; absent/zero locally |
| 23–24 | K6 target LE16 /100 | Community mapping; absent/zero H/W; historical write did not establish21 readback |
| 25–26 | Hypothetical K7 target, LE16 /100 | Low confidence; zero H/W, requires an independently identified channel and controlled readback |
| 27–28 | Hypothetical K8 target, LE16 /100 | Low confidence; same evidence requirement |
| 29–30 | Hypothetical K9 target, LE16 /100 | Low confidence; same evidence requirement |
| 31–32 | Hypothetical K10 target, LE16 /100 | Very low confidence; slot/physical identity unproven, including numbering ambiguity |
| 33–52 | Unknown20 bytes | Each zero H/W; no reserved-field inference |
| 53–54 | K1 measured-temperature candidate S16 /100 | Approximate independent room-sensor agreement; not qualified for every variant |
| 55–56 | K2 measured-temperature candidate S16 /100 | Same |
| 57–58 | K3 measured-temperature candidate S16 /100 | Zero sometimes observed; later became available after radio battery replacement |
| 59–60 | K4 temperature candidate S16 /100 | Zero H/W, unused channel |
| 61–62 | K5 temperature candidate S16 /100 | Community mapping, zero H/W |
| 63–64 | K6 temperature candidate S16 /100 | Community mapping, zero H/W |
| 65–66 | Hypothetical K7 temperature, LE16 /100 | Low confidence; sign and physical sensor unproven; needs independent contemporaneous temperature variation |
| 67–68 | Hypothetical K8 temperature, LE16 /100 | Low confidence; same evidence requirement |
| 69–70 | Hypothetical K9 temperature, LE16 /100 | Low confidence; same evidence requirement |
| 71–72 | Hypothetical K10 temperature, LE16 /100 | Very low confidence; independently establish channel existence/numbering and sensor identity |
| 73 | U8 ECS gauge | Zero on AIR; community IHM scale, not locally qualified ECS |
| 74 | Unknown, zero | Not established as gauge extension |
| 75–76 | Probable active Eco setback LE16 /100 °C | 0/200 with one-report lag; further independent values needed |
| 77–80 | FAT LE32 PAC local clock | Corroborated decoding; public redaction; not proof of writing |
| 81 | U8 Air mode | H:0/1; W:0/1/2; external changes possible |
| 82 | U8 ECS mode | Zero on AIR; community mapping |
| 83 | Valve-routing candidate, constant02 | Agrees with Modbus Air, no AIR transition; unconfirmed USB mapping |
| 84–85 | Unknown, zero | May belong to larger field |
| 86 | Unknown,09 H /0A W | Session association, not established damper mask |
| 87 | Unknown, zero | Not the command10 checksum |
| 88 | FE terminator | Confirmed |
| 89 | Additive-complement checksum | Dependent on every byte, not autonomous PAC parameter |

H target sets (centidegrees): K1 `{0,1600,1800}`, K2
`{0,1600,1700,1800,1900,2000}`, K3 `{0,1700,1800,1900,2000}`. These are
observations, not accepted target bounds. K1/K2/K3 measured-temperature candidates
have 14/12/9 distinct values; K3 is zero11 times. Validate actual resolution and
sentinels by field; no universal zero/FFFF rule follows for unknown bytes.

## Exhaustive unknown-byte distributions

Each byte of a range individually has the stated distribution. `value:count`;
Δ denominator244 for H,55 for W.

| Offset | H n=245, Δ | W n=56, Δ | Interpretation |
|---|---|---|---|
| 3 | FF:245,0 | FF:56,0 | Constant despite settings changes |
| 25–52 | Each 00:245,0 | Each 00:56,0 | Targets/modes change while these remain zero |
| 65–72 | Each 00:245,0 | Each 00:56,0 | AIR without ECS |
| 74 | 00:245,0 | 00:56,0 | Unknown |
| 75 | 00:245,0 | 00:37,C8:19,2 | Delayed setback candidate |
| 76 | 00:245,0 | 00:56,0 | Pair75–76 is 0/200 |
| 83 | 02:245,0 | 02:56,0 | Neither direct mode nor target |
| 84–85 | Each 00:245,0 | Each 00:56,0 | Unknown |
| 86 | 09:245,0 | 0A:56,0 | Corpus/session confounds |
| 87 | 00:245,0 | 00:56,0 | Unknown |

Contained aligned LE16/LE32 in25–52 and65–72 are zero. Across74–77,
overlap with the clock prevents independent wider-field interpretation.
LE16(83)=2, LE16(85)=2304 H /2560 W, LE32(83)=09000002 H /0A000002 W.
`09 XOR0A=03` changes two bits, not proof of a counter or one bit per damper.
No FF/FFFF/negative value occurs in these unknown ranges; absence does not define
sentinels, signedness, units or boundaries.

### Probable active setback at 75–76

In W, Air1→2 occurs00:03:10.598–00:03:30.685 while75 stays00; C8 first appears
00:03:50.599, the only change outside clock/checksum in the bracketing valid pair.
Air2→0 occurs00:09:30.619–00:09:50.603 while75 staysC8, then00 at 00:10:10.591.
C8 occurs17 Eco and2 Off entries;00 occurs31 Comfort,2 Eco and4 Off. This is
not exact equality with mode. A correlated delayed event remains possible.

A separate owner-reported controlled USB sequence (not H/W raw evidence):

| Time | Air81 | 75–76 |
|---|---|---|
| 03:49:11 | 01 Comfort | 00 00 |
| 03:49:31 | 02 Eco | 00 00 |
| 03:49:51 | 02 Eco | C8 00 |
| 03:50:11 | 02 Eco | C8 00 |
| 03:50:31 | 01 Comfort | C8 00 |
| 03:50:51 | 01 Comfort | 00 00 |
| 03:51:11 | 01 Comfort | 00 00 |

Targets unchanged;0 and2°C support effective setback with one-cycle delay.
Two values alone do not prove scale/semantics. All 14 local22 frames also have
C800 at 39–40; equality is a candidate configuration link, not proof. A third
independently compared value would discriminate it.

### Unknown86:09 versus0A

H stays09 across14 target/mode configurations including Air Off. W is 0A from
the first available report, **before** its first USB write, and stays0A through
K1/K2/K3 and mode writes. Exact transition/trigger is missing. Session, setting,
non-universal counter or composite remain possible. Different damper combinations
across sessions are confounded, not a mask proof. Later K1 18→20 and natural K2
opening left86=0A with zero then two dampers open. A direct mask fails for these
cases, without excluding other reports/encodings. Do not publish/write86 as vent state.

## Comparison with settings command0x10

The88-byte `FD FA58 FF10` is not a copied21. Dates5–12 areFF except clear;
one target 13–24 changes, othersFFFF;25–52 areFF versus observed read zeros;
53–72 retain20 zeros despite RX temperatures53–64.73–80 (including clock) areFF;
81/82 modes only if targeted, otherwiseFF;83–85 FF;86 is **FE terminator** and
87 **checksum**, unlike RX21 unknown data there. The tested masks do not establish
safe unknown-field writes on all devices or all states.

## Independent leads and useful experiments

User-Modbus and TOUG remote-control spaces are different. TOUG lists channels5029,
faults, versions, clock16–17, currency31015 and tariff31013; no simultaneous series
with 75/86 is available. ECS cannot be qualified on an AIR without a tank.
HP changes appeared in22[87–88], not an established USB write. Do not derive TX
offsets from RX offsets or use counter resets/safety settings as navigation probes.

Useful passive evidence: synchronous complete21 plus independently sourced mode,
channels, fan/compressor and naturally changing dampers; multiple Eco transitions
in both directions to separate lag from direct mode; raw same-session86 while
physical states change; equipped AquaAIR to investigate25–52/65–76. For an already
wanted nonthermal operation, capture the official native command and21/22 before/
after with independent confirmation. A transition only to 22 does not prove a21
return. K1 variation from 24 is an actual regulation change with explicit restoration,
not a nonthermal workaround; its guarded implementation is documented separately.

Sources: [pinned protocol provenance](../../docs/references.md), [TOUG](https://github.com/djtef/toug/blob/main/doc/telecommande.md),
[user Modbus gateway](https://github.com/guix77/esphome-aldes-tone),
[captures](../captures/README.md), [write pairs](../captures/writes-2026-11-27.md).

## Hypothetical extra slots K7–K10, 28 November 2026

The regular spacing of the six known target and temperature-candidate words
suggests the following continuation. These are **hypothetical ordinal slot names**,
not newly supported physical thermostats.

| Candidate slot | Presumed setpoint bytes | Presumed temperature bytes |
|---|---|---|
|K7|25–26|65–66|
|K8|27–28|67–68|
|K9|29–30|69–70|
|K10|31–32|71–72|

Rechecking all 245 valid historical 0x21 entries and the six valid 0x21 entries in the
published write subset found **zero in every one of these eight words**. The
subset is not six new independent installations or a complete additional capture
campaign. The original W audit also records zero in these ranges across 56 valid
entries. No overlap with the known gauge at 73, setback at 75–76 or clock at 77–80 occurs.
This is compatible with unused slots, but cannot distinguish them from reserved,
optional, differently encoded or unrelated fields. Scaling, signedness, sentinels
and physical identity are unqualified; zero is not proof of an absent thermostat
or a real 0 °C reading.

The pinned [community decoder](https://github.com/kikisarem/aldes-pilot-community/blob/17f6ae941552a4dd8db7d1866445fdb7361c05a8/report21.py)
only decodes K1–K6, and its [validation record](https://github.com/kikisarem/aldes-pilot-community/blob/17f6ae941552a4dd8db7d1866445fdb7361c05a8/VALIDATION.md)
explicitly leaves K7–K9 unqualified. [HACF post 316](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/316)
lists remote-control Modbus channels K1a/K1b followed by K2–K9: ten listed slots
need not mean a physical K10. That is a different interface and numbering, not
evidence for these USB offsets. **K10 is especially speculative**, based only
on extending the spacing and remaining payload space. No consulted source
establishes this USB mapping, and no examined bytes contradict it.

These offsets are documented hypotheses only: v0.1.0 creates no K7–K10 sensors,
climates or controls and does not decode them into application entities. The
existing six configured zone slots, command builders and restoration inputs are
unchanged. Zero alone does not establish an absent thermostat, a physical0°C
reading, signedness or a sentinel. Independent nonzero values, exact installed
thermostat numbering, simultaneous IHM readings and controlled changes on each
candidate channel are needed. K10 especially needs independent evidence of both
the slot's existence and its physical identity before an entity is justified.
