# Report 0x24: USB, IHM and Home Assistant analysis

Passive analysis on 27 November2026 of one T.One **AIR**, three thermostats, no
ECS. All offsets are zero-based within the complete87-byte frame. No additional
Modbus reads, HA actions, navigation or setting changes were made for this audit.
Later implemented sensors and owner observations are distinguished from analysis.

The best-supported mappings are actual indoor fan 39/10 rpm, compressor target 41
and actual 43 /10 Hz, outside45/100°C. AIR Th5/Th6/Th3/ThoR1 at 51/53/59/67 were
corroborated by the noon IHM session. AquaAIR mappings must not be substituted.
**83=43 and84=0 in all 70 historical frames:**83–84 is not another complete
frequency measurement. Fan target, EEV1, current and compressor outlet remain
unidentified. The old user-Modbus device does not expose those technical readings.

<a id="validation-ihm-complémentaire--27-novembre-midi"></a>
## Additional IHM validation at noon,27 November

[27 complete24 frames](../captures/report24-ihm-2026-11-27.jsonl) form a separate
corpus, not part of the historical70. At 12:00:31, `9A08 D809 900B 7003` at
51/53/59/67 decode22.02/25.20/29.60/8.80°C; the IHM around 12:00 showed
22/25/29–30/9°C. Displays are coarser and not perfectly synchronized; AIR only.

| IHM quantity | 11:48 | 11:50–51 | 11:54 | 11:58–59 | 12:00 |
|---|---:|---:|---:|---:|---:|
| Compressor target/actual Hz | 28.5/28.5 | 28.5/28.2 | 28.5/28.5 | 0/0 | 0/0 |
| Indoor fan target/actual rpm | 290/294 | 290/290 | 290/294 | 0/277 | 0/0 |
| Outdoor fan level | 4 | 4 | 4 | 0 | 0 |
| Th5/Th6/Th3 °C | 46/46/46 | 45/46/48 | 47/45/47 | 24/26/32 | 22/25/29–30 |
| Compressor outlet/ThoR1 °C | 47/4 | 50/5 | 47/5 | 37/9 | 36/9 |
| EEV1 pulses | 102 | 101 | 96 | 250 | — |
| Compressor ON/OFF time | 4:32/0 | 6:53/0 | 10:50/0 | 0/3:32 | 0/4:52 |
| Current A | 2.4 | 2.4 | 2.4 | 0 | 0 |
| Air target speed m/s | 4 | 4 | 4 | 0 | 0 |
| Target static pressure Pa | 12 | 12 | 12 | 10 | — |
| Target airflow m³/h | 230 | 230 | 230 | 0 | 0 |

11:50–11:54 lacks contemporary24 frames; other pairings are approximate.
55–56, provisionally S16/100 without unit, was22.40 before heating,11.92–12.37
in heating,17.03 at 11:58:51,18.46 at 12:00:31 and19.68 at 12:02:51. Temperature
and pressure remain hypotheses without a preferred physical interpretation.
37–38 was281 heating,277 post-ventilation, then0, not exactly fan target 290 rpm.
83–84 was26–29 heating then0; dividing by10 does not independently establish
current2.4A, especially because it copies43. After compressor stop, actual fan
was276.8 rpm at 11:58:51,135.8 at 11:59:11, then0 at 11:59:31. ON/OFF duration
format needs confirmation; it is not arbitrarily converted to a counter.

## Corpus and provenance

- **L:**58 complete valid87-byte 24 frames on 26 November17:21:52.887–21:31:22.707,
  reconstructed from private logs; signature `FA FD57 FF24`, FE85, sum modulo 256=0.
- **P:**same 58 in [frames.jsonl](../captures/frames.jsonl), unchanged24 bytes; no new observations.
- **A0:**stopped IHM18:04–18:05, compared to 18:05:12.630; photographs in [capture index](../captures/README.md).
- **A1:**heating IHM20:52–20:53, compared to 20:52:02.726; not millisecond-synchronous.
- **A2:**owner IHM09:28–09:29 on 27 November, raw frame 09:29:01.199 below.
- **Morning:**12 full frames 09:25:21.212–09:29:01.204 in [morning JSONL](../captures/report24-2026-11-27.jsonl).
  Last frame is A2 (5 ms timestamp difference), counted once. Total 58+12=**70**.
- **R:**owner partial readings03:47–04:22 in [protocol](../../docs/protocol.md#individual-dampers-findings-and-unknowns), not extra full frames.
- **H:**HA read-only snapshots09:35–09:38, [JSON](../captures/report24-home-assistant-snapshot.json)
  and [statistics CSV](../captures/report24-home-assistant-statistics.csv).
- **U:**USB [decoder](../../components/aldes_usb/secondary.h) and [publication](../../components/aldes_usb/aldes_usb.cpp),
  establishes USB entity provenance, not independent Modbus evidence.
- **M:**[user Modbus reference](https://github.com/guix77/esphome-aldes-tone/tree/26d9831b84075c555bbf35ef14734e37141b211e),
  configuration example rather than readout of the actually flashed firmware.
- **T:**[TOUG remote-control register table](https://github.com/djtef/toug/blob/main/doc/telecommande.md),
  examined blob `da50b34e5aafa276ab7ca12fe743a96571e49d5c`; different address space.
- **C:**[pinned community mapping](https://github.com/kikisarem/aldes-pilot-community/blob/17f6ae941552a4dd8db7d1866445fdb7361c05a8/COMMUNITY_PROTOCOL.md),
  some AquaAIR interpretations contradicted by AIR observations.

Historical private L-file SHA256:
`08fa6287e291cf72ec174c675da48940cde8bcb6950d889708e4f177a405157c`.
Public P whole-file SHA256:
`c3bcb82f8f1ac570b1ebc8eb8e1657fef95602116b8cd1432e9fba2c41ecbf02`.
The private write log yielded no complete valid24, only interrupted prefixes.
Among70 frames 32 have fan/compressor zero and38 active; in L,52/57 intervals
are19–21 s, median20.000 s, min19.905 s, max9830.125 s. Gaps and changed-only
publication forbid treating this as continuous recording or70 independent IHM checks.
Morning Th5:33.37→46.64, Th6:32.71→45.76, Th3:33.85→47.31, ThoR1:−0.10→4.50°C
support the interpretation but only final IHM readings were supplied.

### A2 complete frame

```text
FA FD 57 FF 24 08 07 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 03 00 00 00 00 00 5A
00 00 00 5A 00 1A 01 79 0B DB 00 D7 00 BC 02 60 F0 60 F0 38 12 E0 11 97 04 60 F0 7B 12 87 C6 4B
FD 60 F0 C2 01 13 09 25 09 E4 04 02 0C 91 13 31 35 D1 66 D7 00 FE 69
```

Length 87, FE85, checksum valid. Assumed log timezone Europe/Paris;27 November
09:29:01.199CET=08:29:01.199UTC. Later Aldes/phone/HA clocks agreed in winter time.

A2 IHM: indoor fan target/actual 290/293 rpm, compressor 21.9/21.5 Hz, outdoor level4,
Th5/Th6/Th3=47/46/47°C, EEV1=68 pulses, outlet/desuperheat48/0°C, ThoR1/outside5/7°C,
ON/OFF6:21/0 (format unknown), current1.6–1.9A, air4m/s, static12 Pa, flow230m³/h,
defrostOFF, protection00, outdoor fault00. HA displayed293.7 rpm and those same
frequencies because the entities derive from USB, not another independent instrument.

## Exhaustive accessible old-gateway inventory

The old `esphome-aldes-tone` device exposes14 entities in both device and integration
inventory. Earlier12 omitted version and IHM ID. Snapshot09:36:36.323201+01:00;
three HA timestamps per row were identical; UTC last publication below. Scope is
the accessible registry, not internal/deleted sensors or the installed source.
ID values are redacted; entity prefixes in public exports are neutral examples.

| Domain/suffix | State | Reference source / independence | Last publication UTC27 November |
|---|---|---|---|
| sensor/temperature_principale | 17.0599994659424°C | M:user120/0x0078 S16/100, main temperature only; physical identity not refrigerant/outdoor proven | 08:23:29.725613Z |
| sensor/aiguillage_vanne | Air | M:user100/0x0064, routing not damper position | 03:42:33.618103Z |
| sensor/version_logiciel | 33076 | M:user1/0x0001 U16 | 03:42:33.616940Z |
| sensor/identifiant_ihm | redacted | M:user14–15/0x000E–0x000F U32, identifier not temperature | 03:42:33.617367Z |
| select/mode_air | heat | M:user122/0x007A, reference optimistic:true, not physical demand | 08:21:29.863672Z |
| binary_sensor/changer_filtre | off | M:user130/0x0082 diagnostic | 03:42:33.614797Z |
| binary_sensor/bouche_k1a | on | M:GPIO electrical control, not Modbus or mechanical measurement | 08:21:42.460438Z |
| binary_sensor/bouche_k2 | off | Same GPIO source | 05:57:15.677508Z |
| binary_sensor/bouche_k3 | off | Same GPIO source | 08:28:45.358593Z |
| number/thermostat_1 | 16°C | M:target 150/0x0096 /100; actual installed name mapping not proven | 08:34:30.178663Z |
| number/thermostat_3 | 0°C | Target, installed register inaccessible; name suffix not USB mapping | 06:20:16.057795Z |
| number/thermostat_4 | 0°C | Target; HA number bounds0–31, not some examples'16–31 | 03:42:33.643677Z |
| number/tarif_hp | 0.214 | M:user160/0x00A0 /1000 tariff | 08:16:04.899319Z |
| number/tarif_hc | 0.159 | M:user161/0x00A1 /1000 tariff | 08:16:19.837564Z |

09:36 state is not09:29 state: thermostat1 changed09:34:30CET and cannot be
projected backward onto A2 target 18°C. No Th5/Th6/Th3/ThoR1/outlet/current/EEV/fan/
frequency/pressure/flow sensor is registered on this old device. The reference GPIO
filters delayed_on100 ms /delayed_off50000 ms were not verified in flashed firmware.
Three other climates without a device showed 17.1/17.1/15.3°C and16/0/0 targets;
they could be helpers using external sensors/mode/GPIO, but definitions are not
available. They are not extra demonstrated Modbus measurements or independent
`hvac_action` evidence.

### HA evidence limits

Numeric statistics were requested26 November11:00+01→27 November09:35+01 with
5-minute periods. CSV has 632 rows:271 old main-temperature rows (15.87–20.25°C,
last bucket09:30),58 USB fan and101 each for target frequency, actual frequency
and outside. Fan statistics begin04:45 on 27; others22:50 on 26, with gaps; they
cannot cover A0/A1. The other13 old entities and three climates returned
`No statistics are recorded for this entity.` This does not prove Recorder lacks
raw history. The tool supplies completed numeric aggregates, not second-level
states, logbook, binary transitions or original samples. Stated usual statistics
retention does not audit this installation's actual retention.

Current-state templates expose attributes and last_changed/updated/reported, not
arbitrary earlier Recorder states. Last_changed is not complete history, and
last_reported times HA publication rather than PAC sampling. Targeted queries
avoided the16384-character response limit. Installed Modbus polling/filtering,
skip_updates, sensor precision and clock offsets were not retrieved; defaults
cannot fill these gaps.

The USB device snapshot09:38:53.789202CET had fan 293.7 rpm (39/10), target 21.9 Hz
(41/10), actual 21.5 Hz (43/10), outside7°C (45/100). UTC publication times were
08:29:01.260022,08:26:01.265010,08:29:01.259462,08:27:21.262865 respectively.
Fan/actual followed A2 by about 61/60 ms subject to clocks: evidence of USB→HA,
not independent Modbus equality. Float representations293.700012207031 and
21.8999996185303 do not add physical precision beyond 0.1 rpm/Hz.

At the historical capture stage secondary states could be retained24h, producing
flat fan 328.2 rpm statistics04:50–09:20 then289.9–328.2 at 09:25–09:30 and293.7 at
09:30–09:35 without a raw report for that last bucket. Similar plateaus occur for
27.7/27.2 Hz and7°C. These do not prove physical constancy. **Current v0.1.0**
live24 invalidates immediately on exit and >60 s freshness loss; see [data policy](../../docs/data-policy.md).

## Temporal comparisons

USB/IHM values; rounded displays, 20 s cadence and asynchronous polling limit
precision. Do not invent an affine scale to force a match.

| Candidate | A0 stopped | A1 heating | A2 heating | Result |
|---|---|---|---|---|
| 37/1 fan target? | 0/0 | 275/290 | 282/290 | No direct equality; instantaneous target not fully excluded |
| 39/10 actual fan rpm | 0/0 | 290.1/290 | 293.7/293 | Strong |
| 41/10 compressor target Hz | 0/0 | 15/15 | 21.9/21.9 | Strong |
| 43/10 compressor actual Hz | 0/0 | 35/34.7 | 21.5/21.5 | Strong;0.3 Hz timing difference plausible |
| 45/100 outside°C | 11/11 | 8.3/8 | 7/7 | Strong |
| 51/100 Th5°C | 22.18/22 | 56/56 | 46.64/47 | Noon corroboration on AIR |
| 53/100 Th6°C | 23.04/23 | 55.52/56 | 45.76/46 | Noon corroboration on AIR |
| 59/100 Th3°C | 22.49/22 | 56.84/57 | 47.31/47 | Noon corroboration on AIR |
| 67/100 ThoR1°C | 10.6/11 | 6.3/6 | 4.5/5 | Noon corroboration on AIR |
| 75/100 outlet?°C | 31.62/30 | 30.18/59 | 30.74/48 | Contradicted on AIR |

51/53 separate in A0/A2; A1's two56°C displays are not two discriminating proofs.
Th3/outlet are close in A2 but A0/A1 differentiate them. A synchronized series is
needed to fully exclude timing-based target 37 interpretations.

Old main-temperature buckets:17:20–25=16.56,18:05–10=16.43,20:50–55=17.87,
21:15–20=18.31 on 26;09:25–30=17.06 on 27 (min=max each). None matches the
technical probes. Search of every payload two-byte S16LE/100 window across70
frames, paired with HA bucket min/max ±0.15°C, found no non-target window
matching even once. Target 5/7 each match19/70, already identified as parameters.
This exploratory threshold is not certified accuracy; it excludes an obvious
fixed direct mapping, not every encoding or unknown lag.

## Exhaustive87-byte map

Each byte 0–86 appears exactly once. Grouping is proven only for identified fields;
unknown LE16 boundaries are hypotheses. S16 uses two's-complement. Ranges are
raw 70-frame observations, not manufacturer limits. Confidence: confirmed/strong
requires independent comparisons; structural means byte property only.

| Bytes | A2 hex | Format / observed raw range | Interpretation and confidence |
|---|---|---|---|
| 0 | FA | U8 constant | RX signature; structural70/70. |
| 1 | FD | U8 constant | RX signature; structural70/70. |
| 2 | 57 | U8 = 87 | Total length 87; structural70/70. |
| 3 | FF | U8 constant | Header purpose unknown, not proven reserved. |
| 4 | 24 | U8 constant | Report identifier24; structural70/70. |
| 5–6 | 08 07 | U16 LE /100 ; 1600–1800 | K1 target 18°C; strong AIR, not measured temperature. |
| 7–8 | 00 00 | U16 LE /100 ; {0,1600,1800,1900} | K2 target 0; strong AIR, no remote-Modbus K1b renumbering inferred. |
| 9–10 | 00 00 | U16 LE /100 ; {0,1800} | K3 target 0; strong AIR. |
| 11–12 | 00 00 | Possible word = 0, 70/70 | Unknown extra zone/parameter; not qualified. |
| 13–14 | 00 00 | Possible word = 0, 70/70 | Unknown; do not copy21 layout here. |
| 15–16 | 00 00 | Possible word = 0, 70/70 | Unknown; K4–K6 not qualified. |
| 17–18 | 00 00 | Possible word = 0, 70/70 | Unknown, neither unused nor reserved proven. |
| 19–20 | 00 00 | Possible word = 0, 70/70 | Unknown. |
| 21–22 | 00 00 | Possible word = 0, 70/70 | Unknown. |
| 23–24 | 00 00 | Possible word = 0, 70/70 | Unknown. |
| 25–26 | 03 00 | U16 LE ? {0,3} | 0 stopped/3 active:32 zeros38 threes; no direct damper count/mask. |
| 27–28 | 00 00 | Possible word = 0 | Unknown; zero fault/protection equality insufficient. |
| 29–30 | 00 00 | U16 LE ? = 0 | Community valve-angle candidate, not AIR validated. |
| 31–32 | 5A 00 | U16 LE ? = 90 | Possible adjacent angle; no local IHM comparison. |
| 33–34 | 00 00 | U16 LE ? = 0 | Unknown. |
| 35–36 | 5A 00 | U16 LE ? = 90 | Unknown; constant equality with 31 is not dynamic duplication proof. |
| 37–38 | 1A 01 | U16 LE ? {0,274,275,276,282} | Ventilation-related unknown;282 is neither target 290 rpm nor230m³/h. |
| 39–40 | 79 0B | U16 LE /10 ; 0–2963 | Actual indoor fan 293.7 rpm; strong A0/A1/A2, derived H and reported R consistent. |
| 41–42 | DB 00 | U16 LE /10 ; {0,150,210,219,225,600} | Compressor target 21.9 Hz; strong. High byte 2 for raw 600 in morning proves width. |
| 43–44 | D7 00 | U16 LE /10 ; 0–400 | Compressor actual 21.5 Hz; strong, high byte required beyond 25.5 Hz. |
| 45–46 | BC 02 | S16 LE /100 ; 700–1100 | Outside ThoA7°C; strong, negative physical readings not qualified. |
| 47–48 | 60 F0 | S16 LE /100 = −40 | Probable absent upper-DHW probe sentinel−40 on AIR70/70; not physical temperature. |
| 49–50 | 60 F0 | S16 LE /100 = −40 | Probable absent lower-DHW probe sentinel, same limit. |
| 51–52 | 38 12 | S16 LE /100 ; 2191–5608 | Th5 air coil46.64°C; confirmed on AIR by noon follow-up. |
| 53–54 | E0 11 | S16 LE /100 ; 2302–5556 | Th6 capillary45.76°C; confirmed AIR. |
| 55–56 | 97 04 | S16 LE ? ; 901–2164 | Unknown; provisional /100 gives11.75 without unit; temperature/pressure unproven. |
| 57–58 | 60 F0 | S16 LE /100 = −40 | Probable absent-probe sentinel on AIR; community Th3 here contradicted by AIR IHM47°C. |
| 59–60 | 7B 12 | S16 LE /100 ; 2240–5688 | Gas line Th3 47.31°C, confirmed AIR. |
| 61–62 | 87 C6 | S16 LE ? ; −14736 to −14690 | Unknown; /100=−147.13 is not ThoR1 at 5°C. Coupled to 63, not transferable AquaAIR mapping. |
| 63–64 | 4B FD | S16 LE ? ; {−694,−693,−692} | Unknown; no validated DHW pressure/temperature on AIR; coupled to 61. |
| 65–66 | 60 F0 | S16 LE /100 = −40 | Probable absent-channel marker; probe identity unknown. |
| 67–68 | C2 01 | S16 LE /100 ; −10–1060 | ThoR1 4.5°C, confirmed AIR; do not shift to 61 by analogy. |
| 69–70 | 13 09 | U/S16 LE ? ; 2267–2388 | Unknown; /100=23.23, no airflow/speed/pressure/main-temperature match. |
| 71–72 | 25 09 | U/S16 LE ? ; 2286–2402 | Unknown; /100=23.41, correlated69 does not establish independent probe. |
| 73–74 | E4 04 | U/S16 LE ? ; 1218–1287 | Unknown; /100=12.52 not enough to identify12 Pa; A0/A1 contradict fixed mapping. |
| 75–76 | 02 0C | U/S16 LE ? ; 2999–3170 | Unknown; /100=30.74, outlet contradicted AIR A1/A2. |
| 77–78 | 91 13 | U/S16 LE ? ; 5004–5012 | Unknown; /100=50.09 or /1000=5.009; no independent voltage evidence. |
| 79–80 | 31 35 | U/S16 LE ? ; 12729–14239 | Unknown raw 13617; no EEV/duration proven; also consider79–82 grouping. |
| 81–82 | D1 66 | U/S16 LE ? ; 26258–26592 | Unknown raw 26321, nonmonotonic, no counter/date established. |
| 83–84 | D7 00 | Copied U8 + zero or truncated U16 | Structural70/70:83=43,84=0; LE16(83)=LE16(43) modulo 256. Intent unknown. |
| 85 | FE | U8 constant | FE terminator, structural70/70. |
| 86 | 69 | U8, variable | Additive complement checksum, all 87 bytes sum modulo 256=0. |

## Systematic encoding and dependency search

All payload positions5–84 were examined without odd-alignment assumptions:
signed/unsigned8/16/24/32 bit, LE/BE, IEEE754float32LE/BE, packedBCD1–4 bytes
both orders. Integer scales:1,1/10,1/100,1/1000,1/2,1/4,1/8,1/16,1/32,1/64,
1/128,1/256,1/65536,1/60,1/3600; BCD1…1/1000. Windows stop beforeFE.
One fixed position/encoding/scale had to fit A0/A1/A2, without free affine fitting.
Exploratory tolerances: fan±1 rpm; target compressor±0.05 Hz, actual±0.4 Hz;
outside±0.6°C, other probes±0.8°C, outlet±1°C; EEV±2 pulses; current±0.4A
around 0/4.1/1.75A; outdoor level exact; flow±1m³/h, static±0.5 Pa, air±0.1m/s.
A0 air speed assumed0 only for this filter, weakening that negative conclusion.
These are neither certified sensor accuracy nor synchronization bounds.

Only LE16 thermal windows45/51/53/59/67 fit;39 fits fan,41/43 frequencies.
Signed/unsigned cannot be discriminated from positive points alone. Shifted
BE16 at 60/100 also gives21.60/57.44/47.43°C within Th3 tolerance: a false candidate
not excluded by three numbers alone. LE-grid consistency and thermal series favor59
without proving all absolute boundaries. U8at41/10 fits three points but R raw 391/545
excludes it as the full target frequency. No fixed tested encoding fits fan target,
outlet, EEV1, current, outdoor level, target flow or static pressure on all three
points; no useful newBCD/float mapping. Nonlinear, multiplexed, bitfield or delayed
representations remain possible. Zero defrost/protection/fault/desuperheat/OFF-time
states cannot distinguish their numerous zero candidates. ON 6:21 is not arbitrarily
converted to h:min or min:s.

### 83 duplicates the low byte, not a full frequency

All 30 frames with 43–44>255 show truncation at 83; the other40 have equal words and
would hide it. Examples: A1 raw 350(015E)→94(005E), R390(0186)→134(0086),
R542(021E)→30(001E), R195→195, A2 215→215, stopped0→0.
Using83/10 would produce9.4 Hz instead of 35, or3 Hz instead of 54.2.
No second frequency sensor is justified. Padding, deliberateU8, truncation bug or
internal copy remain unknown intentions; another equality does not identify them.

### Sentinels, linked values and misleading correlations

- `60F0`=0xF060=−4000 signed, /100=−40°C; unsigned gives615.36°C, signedBE248.16°C.
 47/49/57/65 are constant70/70 on AIR without ECS; absent/unusable probe is probable,
 but absence versus fault not separated. Do not impose a universal−40 filter on unknown fields.
-61–64 is different:70/70 satisfy `S16LE(61)=23*S16LE(63)+1226`, only pairs
 (−14736,−694),(−14713,−693),(−14690,−692). This suggests conversion/grouped data,
 not proven independent negative temperature or pressure. Wider integer/float forms lack physical support.
-69/71 differ13–21 raw; Pearson r=0.999619.69/73 r=0.997001,69/75 r=0.991982.
 Shared source/conversion/environment possible, no unit or independence established.
 Narrow ranges cannot simply represent flow0→230.73/100 gives12.81 at A0 IHM10 Pa,
 12.26 at A1 IHM12 Pa, so approximate12 is insufficient.
-37/39 r=0.999794 including stopped states, but **−0.035026 on 38 active points**:
 common zeros create misleading correlation. R37=289–296 versus fan 325.1–359.8
 also contradicts a direct identity/fixed fan-target conversion.
-77 remains5004–5012; no independent voltmeter/register proves5V.
 79/81 are nonmonotonic, weak r=0.166139; grouping alone proves no EEV/time.

## Independent remote-control leads

TOUG's remote-control address space is **not** the old gateway's user-Modbus
space. The table is a lead, not proof of installed accessible measurements.
For example user0x0098 is a zone target in M but air speed in T; do not copy
these addresses into the user gateway.

| T decimal register (hex) | Documented quantity | USB research question |
|---|---|---|
|7(0007),61(003D)|Fan target/actual /10 rpm|Discriminate37 versus39 at independent speeds|
|8(0008),66(0042)|Compressor target/actual /10 Hz|41/43;83 is not a second full frequency|
|39(0027),42(002A)|Outside/ThoR1 /100°C|45/67 on AIR,61 only on a separately demonstrated variant|
|44(002C)|Compressor outlet /100°C|Find actual field;75 contradicted AIR|
|115–117(0073–0075)|Th3/Th5/Th6 /100°C|59/51/53 during natural changes|
|49(0031),91(005B),93(005D)|Current /100A, EEV1 pulses, outdoor level|No USB identities yet|
|64(0040),152(0098),157(009D)|Flow m³/h, speed /10m/s, staticPa|Independently vary37/69–74 candidates|
|51(0033),90(005A),131(0083)|Protection, outdoor fault, defrost(0ON/1OFF in T)|Distinguish IHM numeric/string0 and exact Modbus encoding|
|72–73(0048–0049),150–151(0096–0097)|Compressor ON/OFF32 bit seconds in T|Unit, lifetime/cycle meaning and USB boundaries unknown|
|94–95(005E–005F)|Two valve angles|Potential29–36, no local IHM angle reading|
|106(006A),111–113(006F–0071)|DHW pressure /100bar; tank top/bottom/Th4 /100°C|Needs equipped AquaAIR, not absent AIR probes|
|190–194(00BE–00C2)|Room temperatures /100°C|Not M's user main-temperature120|
|5029(13A5)|Channel bitfield, community interpretation|No direct25 mask in tested combinations|

No independently identified desuperheat address was found.
Lifetime counters/filter diagnostics are not instantaneous cycle duration.

## Current sensor defaults and remaining unknowns

AIR fan uses `Indoor fan speed`; four confirmed AIR probes are Diagnostic,
**enabled by default**, unlike the earlier proposed disabled defaults. AquaAIR
fan retains `(unconfirmed)` and disabled default. Unknown55–56 is not exposed as an entity. Its values and hypotheses remain
documented above without a unit or physical identity. No physical identity is assigned to
25,37,55,61,63,69–82 or83. Telemetry never authorizes navigation by its name alone.

Useful further evidence consists of passive, timestamped IHM/fullUSB across
natural stopped and multiple running regimes, separating targets from actuals;
independent fan/flow changes; linked-field increments; exact duration units and
natural defrost, without provoking faults. A genuine technical Modbus comparison
needs raw appropriate-bus samples and known polling/units/timestamps, which the
HA statistics tool cannot reconstruct. No sensors were added to the old gateway
for this audit. Equipped AquaAIR is required for tank channels; more AIR samples
cannot validate absent DHW probes. Navigation is a separate investigation.

### Minimal structural reproduction

Standard Python, no equipment access:

```python
import json
from pathlib import Path

frames = [bytes.fromhex(r['hex'])
          for r in map(json.loads, Path('research/captures/frames.jsonl').read_text().splitlines())
          if r['page'] == '0x24']
morning = [bytes.fromhex(r['hex']) for r in map(json.loads, Path('research/captures/report24-2026-11-27.jsonl').read_text().splitlines())]
assert len(frames) == 58 and len(morning) == 12
frames += morning
assert len(frames) == 70
assert all(len(b) == b[2] == 87 and b[:5] == bytes.fromhex('FA FD 57 FF 24')
           and b[85] == 0xFE and sum(b) % 256 == 0 for b in frames)
u16 = lambda b, o: int.from_bytes(b[o:o+2], 'little')
s16 = lambda b, o: int.from_bytes(b[o:o+2], 'little', signed=True)
assert all(b[83] == b[43] and b[84] == 0 for b in frames)
assert all(s16(b, 61) == 23 * s16(b, 63) + 1226 for b in frames)
assert all(s16(b, o) == -4000 for b in frames for o in (47, 49, 57, 65))
print('raw frequencies >255:', sum(u16(b, 43) > 255 for b in frames))  # 30
```

Morning's last frame is A2 and must not be added a second time. These dependencies
are facts of this corpus, not a specification for all Aldes PACs.
