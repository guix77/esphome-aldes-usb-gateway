# Energy history: reports 0x25–0x28

This research tracks the periods, ordering and meaning of the historical energy
blocks. HST/USB comparison strongly corroborates calendar-month ordering and
identifies ten annual groups; their exact calendar years remain unconfirmed.
These findings do not introduce entities or change the component.

## Available evidence

- [30 November 2026 capture](../../captures/navigation-2026-11-30.json): one complete
  checksum-valid frame for each of 0x25, 0x26, 0x27 and 0x28, collected on one
  three-zone T.One AIR after an electrical restart. It also contains the manual
  ACKs and four interrupted prefixes. This is one sequence, not four independent
  experiments. Energy values remain those of a pseudonymous installation.
  The original `aldes-web-air-3-developer-logs.txt` is no longer in Downloads;
  the public capture retains one complete frame per report, not the whole log.
- [Report transition analysis](../report-transitions/README.md#manual-startup-navigation-on-30-november-2026): context, timing and interruption evidence. ACKs do not establish period labels.
- [9 December 2026 manual navigation](../report-transitions/README.md#manual-navigation-on-9-december-2026):
  the maintainer reports reproducible 21-origin excursions through 26 and 28, plus
  outcomes depending on entry context and intervening ACKs. The transition research
  retains the ordered controls, attributed USB timings, unconfirmed firmware revision
  and evidence limits. These are reported navigation results, not new RAW energy
  frames or evidence of block dates, ordering or accounting periods.
- [Earlier 0x26 and IHM comparison](../../captures/README.md#0x26--compteurs-cumulés): the final block was compared to the AIR interface on 26 November; [write/energy capture](../../captures/writes-2026-11-27.md#periodic-acquisition) records later energy cycles. Earlier frames and IHM photos are indexed in the capture directory; they are not independent samples merely because they appear in multiple files.
- [Protocol reference](../../reports/README.md#other-reports) and [decoder](../../../components/aldes_usb/secondary.h): current layout and implemented cumulative values.
- [Community protocol, pinned revision](https://github.com/kikisarem/aldes-pilot-community/blob/17f6ae941552a4dd8db7d1866445fdb7361c05a8/COMMUNITY_PROTOCOL.md): reports community comparisons attributed to RD13; the monthly and archive interpretations remain explicitly tentative.

The [December field corpus](../../captures/tone-field-evidence-2026-12.json)
also retains three AquaAIR P26 frames around the reported recharge. Derived
counter increments and their limits are in the linked field record; the frames
add no established historical dates or periods.

The [13 December handover](../../captures/README.md#air-overnight-selection-13-december-2026)
adds supplied full-log summaries: earlier AIR P26 has 40 valid frames, nine
distinct, with varying aligned U32 words at 133,145,157,169; AquaAIR has 153
valid, 91 distinct, with varying words at 125,133,137,145,149,157,161,169. All
observed variations are nondecreasing. This supports the energy-block
interpretation, not a live channel identity or established period labels.
No P25/P27/P28 occurs in the three supplied logs; the earlier limited captures
of those pages retain their existing limits. These are source-derived summaries,
not new independent energy acquisitions or publicly replayable extraction.

## HST/USB mapping

The supplied verified analysis compares **three private HST exports from two
AquaAIR installations**, labeled A and B here, and all four USB history reports
from B. The [USB provenance](https://github.com/guix77/esphome-aldes-usb-gateway/issues/10#issuecomment-7714526964)
identifies the 14 December sequence. Selected unchanged decoded words, dates,
anonymization and evidence limits are retained in the
[comparison excerpts](../../captures/energy-history-hst-usb.json). Full private
exports are not retained.

Each `ConsoMonth0`–`ConsoMonth6` and `ConsoYear0`–`ConsoYear4` contains two
groups of eight U32LE words (64 bytes per named field). For a group `g`, with
zero-based indices, the six-word USB block is:

```text
[g[2]+g[3], g[4], g[0]+g[1], g[7], g[6], g[5]]
```

The order is **DHW, cooling, heating** in **kWh**, followed by their respective
costs in **mEUR**. The conversion combines the two HST energy words for DHW
and heating; USB does not expose those contributions separately.

| USB report | Blocks (1-based) | Interpretation |
|---|---|---|
| `0x25` | B1; B2–B7 | Current month; January–June |
| `0x26` | B1–B6; B7 | July–December; general cumulative totals |
| `0x27` | B1–B6 | First six annual groups |
| `0x28` | B1–B4; B5 | Last four annual groups; current month |

Calendar-month ordering is **strongly corroborated** across these AquaAIR HST
exports. Annual group order is established as the first six followed by the last
four; assignment to exact calendar years remains open. This comparison does not
independently qualify every AIR installation or rollover behavior.

The retained examples cover July in A, January in B and B's first annual group.
Their cost/energy ratios match the supplied tariffs of **150 mEUR/kWh for A**
and **230 mEUR/kWh for B**.

Comparing B's **15 December HST** with its **14 December USB reports** gives
**21 of 25 blocks strictly identical**, according to the supplied complete
analysis. The four differing blocks are current counters: `0x25 B1` and
`0x28 B5` both move from `[21,0,99]` to `[22,0,101]` kWh; December's `0x26 B6`
from `[21,0,97]` to `[22,0,101]`; general totals `0x26 B7` from
`[2289,575,3454]` to `[2290,575,3456]`. These are USB-to-HST comparisons on
successive dates, not simultaneous discrepancies. The excerpts support these
conversions and differences; they do not reproduce the full 21-block equality
check.

Older annual costs are zero **in the HST as well as USB**, so those zeros are
not introduced by USB decoding. General cumulative totals do **not** strictly
equal the sum of historical groups. Neither observation establishes free
consumption, a reset date or a complete accounting rule. The repeated current
month is one period and must not be added twice.

## Established observations and limits

Each frame begins its payload at byte 5. Treating the payload as 24-byte blocks
gives the following layout; offsets refer to the full frame. Each block contains
six unsigned little-endian 32-bit words. Frame length, terminator and checksum
are valid in the 30 November capture.

| Report | Length | Blocks | Block start offsets |
|---|---:|---:|---|
| `0x25` | 175 | 7 | 5, 29, 53, 77, 101, 125, 149 |
| `0x26` | 175 | 7 | 5, 29, 53, 77, 101, 125, 149 |
| `0x27` | 151 | 6 | 5, 29, 53, 77, 101, 125 |
| `0x28` | 127 | 5 | 5, 29, 53, 77, 101 |

For **only the final `0x26` block**, the component interprets the first three
words as DHW, cooling and heating cumulative kWh, and the next three as
corresponding PAC cost estimates in thousandths of a euro. On the reference AIR,
cooling/heating and totals were compared with the IHM. AquaAIR DHW evidence is
scoped in the [field record](../../validation/validation.md#aquaair-overnight-capture--67-december-2026):
reported IHM agreement plus sample counter/cost increments around a recharge.
The implemented cumulative block does not separate auxiliary consumption.
The values are PAC estimates and tariff changes may recalculate costs; they are
not independently validated historical invoices.

The final `0x26` block starts at byte 149 of the complete frame:

| Offset | Implemented cumulative value | Unit |
|---:|---|---|
| 149 | Domestic hot water energy | kWh |
| 153 | Cooling energy | kWh |
| 157 | Heating energy | kWh |
| 161 | Domestic hot water cost | Raw value / 1000 EUR |
| 165 | Cooling cost | Raw value / 1000 EUR |
| 169 | Heating cost | Raw value / 1000 EUR |

Each value is an unsigned little-endian 32-bit word. The component computes the
energy and cost totals by adding their respective three values; zero is a valid
energy reading. Energy entities use Home Assistant's `total_increasing` state
class and cost entities use `total`, since tariff changes can lower the estimate.
AIR configurations omit the DHW entities; the total is still computed from all
three PAC-provided values. The [entity catalogue](../../../docs/entities.md) describes
the published entities and their availability.

For 30 November, this final block decodes to raw words
`[0, 119, 3160, 0, 25466, 676240]`. The six-word block
`[0, 0, 67, 0, 0, 14338]` appears identically at `0x25` offset 5, `0x26`
offset 101 and `0x28` offset 101. This equality is a **byte-level observation**
from one AIR sequence. The AquaAIR mapping identifies B1 of `0x25` and B5 of
`0x28` as current-month copies; equality with another block alone does not
establish a shared period. All six words in `0x28` B1–B4 are zero in that
capture; zeros do not establish empty years, missing data or reset behaviour.

The 0x25/0x26/0x27/0x28 sequence followed manual ACKs. It does not establish a
deterministic route or validate automatic recovery. The supplied log time is not
proof of the PAC calendar: the clock after the restart was incorrect, as documented
in the separate [clock investigation](../clock-write/README.md).

## AIR accounting observations, 30 November

The [reconstructed frames](../../captures/navigation-2026-11-30.json) retain all
25 six-word blocks. The AquaAIR category mapping is consistent with the earlier
AIR cumulative interpretation; calendar labels on this AIR remain limited by its
incorrect PAC clock after restart.

The identical `[0, 0, 67, 0, 0, 14338]` in 0x25 block 1, 0x26 block 5
and 0x28 block 5 gives an implicit 0.214 EUR/kWh under the energy/cost interpretation. Do not add these occurrences as independent periods. 0x25 block 3 also has
67 heating units but 18.090 EUR, or 0.270 EUR/kWh: equal energy does not prove
equal periods. Most other nonzero 0x25/0x26 historical blocks yield 0.270 under
the same interpretation. In 0x27 block 1, 23 cooling and 599 heating
units pair with 6.210 and 161.730 EUR respectively, both 0.270 EUR/kWh. Later
0x27 blocks have nonzero energy words and zero cost words; this does not
establish free consumption or a reset. 0x27 block 5 and 0x25 block 2 both contain
259 heating units but different costs. The first four 0x28 blocks are all zero;
empty, unused and zero-consumption years cannot be distinguished.

These rates are arithmetic ratios, not proof of tariffs, periods or calculation
rules. The captured 0x26 cumulative total on 30 November is 3279 kWh and 701.706
EUR (displayed as 701.71 EUR). The [27 November evidence](../../captures/writes-2026-11-27.md)
records 3266 kWh and 881.82 EUR: heating rose by 13 kWh while total cost fell.
The respective cumulative implicit rates were 0.270 and 0.214 EUR/kWh. Reported
peak/off-peak tariffs were 0.214/0.159 EUR/kWh; agreement with peak here does not
establish a general formula.

## Community sources and possible independent evidence

- [RD13, HACF #619](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)
  and the pinned community protocol above report startup pages and a possible 0x27
  archive; attempted navigation to 0x4A could lock up. This is separate from the
  locally validated 0x26 acquisition. The community description mentions 15
  historical blocks whereas 7 + 6 + 5 gives 18 non-cumulative slots; duplicates
  or exclusions were unresolved in that source; the HST mapping above supersedes
  its tentative period inventory. A handover reports historical
  totals of 444 DHW, 859 cooling and 1017 heating kWh at 0.150 EUR/kWh, and other
  totals without costs. The original forum post was not reopened for the handover;
  verify those numbers in the primary source before treating them as evidence.
- [TOUG remote-control registers](https://github.com/djtef/toug/blob/main/doc/telecommande.md#3-registres-de-consommation-lecture-seule--read-only)
  describe cumulative Modbus energy pairs 21668–21677 for heating, auxiliary
  heating, DHW, auxiliary DHW and cooling, followed by cost pairs 21678–21683 for
  heating, cooling and DHW (cost /100 EUR; high word then low word). The documented
  hexadecimal address for auxiliary DHW is inconsistent and needs source-code
  verification if used. This independent interface does not establish a monthly
  history or USB addresses/scales.
- [Evariste86's public AquaAIR HST export](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/576)
  and [AndroidDRE's journal observations](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/580)
  supply earlier HST evidence, separate from the three private exports above.
  The 2021 specimen also has a `ConsoSettings` field. Its 24 consumption groups
  (six nonzero) obey `g[5] = 150*(g[0]+g[1])`,
  `g[7] = 150*(g[2]+g[3])`, with `g[4] = g[6] = 0`. The configuration tariff
  candidates are 150 and 120 mEUR/kWh. All annual blocks are zero in this
  specimen. The mapping above reconciles its group structure with USB; the
  all-zero annual specimen alone cannot establish calendar years.
  The hourly HST also contains seven running-time counters in seconds, distinct
  from consumption counters; do not convert them to kWh without power data.
- The [Aldes consumption instructions](https://assets.aldes.fr/assets/docsFR/FuYzzH7O/t.one-aquaair-notice-d-utilisation.pdf#page=11)
  describe cumulative readings; a detailed monthly/yearly screen has not been
  established. [AldesConnect documentation](https://assets.aldes.fr/assets/docsFR/t.one-aquaair-t.one-air-notice-d-utilisation.pdf#page=15)
  is a reported lead for monthly consumption by category. No matching app series
  was supplied; verify availability and granularity before relying on it.

## AquaAIR block updates, 6–7 December 2026

The supplied developer-research excerpt retains all 24 P26 observations from the
night's source, including the three already examined around recharge. All 24
complete frames independently pass framing/checksum checks. They are retained
without duplicate payloads in the [December corpus](../../captures/tone-field-evidence-2026-12.json),
sequence `aquaair_research`; repeated observations and overlaps are not new
independent samples. The source spans the reported v0.3.2 → v0.3.3 reflash.

Using the seven 24-byte blocks starting at 5 + 24×b:

| Blocks (1-based) | Distinct contents across 24 observations | Observation |
|---|---:|---|
| 1–5 | One each | Unchanged throughout the selected night, not proven immutable or unused. |
| 6, offset 125 | Four | Changes first observed at 14:59:50.348, 21:00:50.026 on 6 December and 03:01:29.744 on 7 December UTC. |
| 7, offset 149 | Seventeen | More frequent updates to the already interpreted cumulative counters/costs. |

The intervals between the last three observed B6 changes are approximately six
hours; hourly sampling only brackets actual update times. Its six raw words are
`[11,0,50,1650,0,7500]`, then `[11,0,54,1650,0,8100]`,
`[11,0,58,1650,0,8700]`, and `[13,0,61,1950,0,9150]`.
The HST mapping identifies B6 as December, refreshed less often than cumulative
B7; B1–B5 correspond to July–November. A roughly six-hour observed refresh
interval is not an accounting period or a precise update schedule.

## AquaAIR follow-up, 7–8 December 2026

All 22 supplied complete P26 from the [v0.4.0 sample](../../validation/validation.md#aquaair-v040-validation-sample--78-december-2026)
are retained in `aquaair_v040` of the [December corpus](../../captures/tone-field-evidence-2026-12.json).
Blocks 1–7 have respectively **1,1,1,1,1,4,19** distinct contents. B6 raw words
are `[13,0,68,1950,0,10200]`, `[13,0,74,1950,0,11100]`,
`[13,0,79,1950,0,11850]`, `[15,0,83,2250,0,12450]`; changes are first sampled
at 14:21:49.221, 20:22:28.988 on 7 December and 02:22:49.748 on 8 December UTC.
Roughly six-hour spacing corroborates the older refresh observation for the
December block. The sample does not establish the month-boundary update rule.

B7 gives DHW 872 → 875 kWh, cooling unchanged at 462, heating 2562 → 2581;
costs respectively 130.800 → 131.250, 69.300 unchanged, 384.300 → 387.150 EUR.
These increments again match 0.150 EUR/kWh; no independent IHM totals are
supplied. Hourly sampling and gauge changes support a DHW recharge interval,
without identifying the exact physical switching instant or valve state.

## AquaAIR follow-up, 8–9 December 2026

The [v0.4.1 validation sample](../../validation/validation.md#aquaair-v041-validation-sample--89-december-2026)
contains 25 complete, checksum-valid P26, all retained without duplicate payloads
in sequence `aquaair_v041` of the [December corpus](../../captures/tone-field-evidence-2026-12.json).
The sample crosses an OTA from owner-reported v0.4.0 to v0.4.1; seven energy cycles
precede it and eighteen follow it. Independent block diversities across these
25 observations are **[1, 1, 1, 1, 1, 4, 18]**. B1–B5 are unchanged throughout
the sample; this does not establish that they are immutable or unused.

| First sampled B6 state, UTC | Six U32LE words at offset 125 |
|---|---|
| 8 December 08:23:09.492 | `[16,0,90,2400,0,13500]` |
| 8 December 14:23:09.415 | `[16,0,96,2400,0,14400]` |
| 8 December 21:02:58.844 | `[16,0,100,2400,0,15000]` |
| 9 December 03:03:38.474 | `[17,0,103,2550,0,15450]` |

B7 at offset 149 moves from `[875,462,2582,131250,69300,387300]` to
`[877,462,2598,131550,69300,389700]`: DHW +2 kWh, cooling unchanged, heating
+16 kWh under the existing cumulative interpretation. In every supplied P26,
both B6 and B7 cost-like words equal 150 times the corresponding energy-like
words, consistent with **150 m€/kWh** for December B6 and cumulative B7. No new independent IHM comparison or tariff experiment is
supplied.

December B6 changes less often than cumulative B7. Sampled changes are
roughly six hours apart, with the interval spanning the OTA longer; this does not
identify the actual update instants or prove an exact refresh frequency or
rollover rule. The 25 observed normal navigation cycles support acquisition on
this installation; navigation behavior is separate from the HST period mapping.

## Open questions and future evidence

- Assign the ten annual groups to exact calendar years and determine their
  rollover, archival and clearing rules.
- Explain why historical sums differ from general cumulative totals and why
  older annual costs are zero; determine whether tariff changes recalculate
  historical costs.
- Establish month/year boundary behavior, including the effect of an incorrect
  PAC clock, and extend the AquaAIR mapping to independently dated AIR evidence.

Useful evidence pairs dated HST groups and complete USB reports with PAC local
date/time and model/versions, especially across naturally occurring period or
tariff changes. Repeated exports from one installation are not independent
installations. Retain only anonymized excerpts needed to reproduce comparisons.
