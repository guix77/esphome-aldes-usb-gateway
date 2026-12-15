# Energy history: reports 0x25–0x28

This research tracks the periods, ordering and meaning of the historical energy
blocks. **No dates or chronological order have been established.** It does not
introduce entities or change the component.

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

The [14 December 2026 AquaAIR capture from arreus](https://github.com/guix77/esphome-aldes-usb-gateway/issues/10#issuecomment-7714526964)
provides a complete P25–P28 sequence. Maintainer-verified observations include
P28 B5 identical to P25 B1 (1-based blocks), as on the reference AIR;
P25/P26 costs corresponding to 0.230 EUR/kWh; and P27 again containing energy
blocks without associated costs. The source is available for a future HST/USB
comparison; these observations do not establish historical periods or ordering.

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
This does not establish detailed periods or separate auxiliary consumption.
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
from one sequence, not proof that the blocks share a period or independent
measurements. All six words in `0x28` blocks 0–3 are zero in that capture; zeros
do not establish empty months, missing data or reset behaviour.

The 0x25/0x26/0x27/0x28 sequence followed manual ACKs. It does not establish a
deterministic route or validate automatic recovery. The supplied log time is not
proof of the PAC calendar: the clock after the restart was incorrect, as documented
in the separate [clock investigation](../clock-write/README.md).

## Decoded blocks from 30 November

The 25 rows below reproduce the six unsigned words supplied in the handover and
can be checked against the [reconstructed frames](../../captures/navigation-2026-11-30.json).
Starred column labels apply the confirmed final-0x26 interpretation as a **working
hypothesis** to the other blocks, not as established meanings or periods.

| Report | Block (1-based) | Offset | DHW kWh* | Cooling kWh* | Heating kWh* | DHW m€* | Cooling m€* | Heating m€* |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `0x25` | 1 | 5 | 0 | 0 | 67 | 0 | 0 | 14338 |
| `0x25` | 2 | 29 | 0 | 0 | 259 | 0 | 0 | 69930 |
| `0x25` | 3 | 53 | 0 | 0 | 67 | 0 | 0 | 18090 |
| `0x25` | 4 | 77 | 0 | 0 | 19 | 0 | 0 | 5130 |
| `0x25` | 5 | 101 | 0 | 0 | 11 | 0 | 0 | 2970 |
| `0x25` | 6 | 125 | 0 | 0 | 0 | 0 | 0 | 0 |
| `0x25` | 7 | 149 | 0 | 11 | 0 | 0 | 2970 | 0 |
| `0x26` | 1 | 5 | 0 | 26 | 0 | 0 | 7020 | 0 |
| `0x26` | 2 | 29 | 0 | 25 | 0 | 0 | 6750 | 0 |
| `0x26` | 3 | 53 | 0 | 9 | 0 | 0 | 2430 | 0 |
| `0x26` | 4 | 77 | 0 | 0 | 6 | 0 | 0 | 1620 |
| `0x26` | 5 | 101 | 0 | 0 | 67 | 0 | 0 | 14338 |
| `0x26` | 6 | 125 | 0 | 0 | 156 | 0 | 0 | 42120 |
| `0x26` | 7 | 149 | 0 | 119 | 3160 | 0 | 25466 | 676240 |
| `0x27` | 1 | 5 | 0 | 23 | 599 | 0 | 6210 | 161730 |
| `0x27` | 2 | 29 | 0 | 25 | 610 | 0 | 0 | 0 |
| `0x27` | 3 | 53 | 0 | 0 | 659 | 0 | 0 | 0 |
| `0x27` | 4 | 77 | 0 | 0 | 567 | 0 | 0 | 0 |
| `0x27` | 5 | 101 | 0 | 0 | 259 | 0 | 0 | 0 |
| `0x27` | 6 | 125 | 0 | 0 | 0 | 0 | 0 | 0 |
| `0x28` | 1 | 5 | 0 | 0 | 0 | 0 | 0 | 0 |
| `0x28` | 2 | 29 | 0 | 0 | 0 | 0 | 0 | 0 |
| `0x28` | 3 | 53 | 0 | 0 | 0 | 0 | 0 | 0 |
| `0x28` | 4 | 77 | 0 | 0 | 0 | 0 | 0 | 0 |
| `0x28` | 5 | 101 | 0 | 0 | 67 | 0 | 0 | 14338 |

The identical `[0, 0, 67, 0, 0, 14338]` in 0x25 block 1, 0x26 block 5
and 0x28 block 5 gives an implicit 0.214 EUR/kWh if those columns are energy and
cost. Do not add these occurrences as independent periods. 0x25 block 3 also has
67 heating units but 18.090 EUR, or 0.270 EUR/kWh: equal energy does not prove
equal periods. Most other nonzero 0x25/0x26 historical blocks yield 0.270 under
the same provisional interpretation. In 0x27 block 1, 23 cooling and 599 heating
units pair with 6.210 and 161.730 EUR respectively, both 0.270 EUR/kWh. Later
0x27 blocks have nonzero energy-like words and zero cost-like words; this does not
establish free consumption or a reset. 0x27 block 5 and 0x25 block 2 both contain
259 heating-like units but different costs. The first four 0x28 blocks are all zero;
empty, unused and zero-consumption periods cannot be distinguished.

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
  or exclusions are possible but not established. A handover reports historical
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
  provide an independent source for the supplied comparison findings, which were
  not reanalysed here. The reported HST configuration contains seven named
  `ConsoMonth0`–`ConsoMonth6` blocks and five `ConsoYear0`–`ConsoYear4` blocks,
  each 64 bytes, plus a `ConsoSettings` field. In the examined 2021 specimen,
  each 64-byte block can be split into two eight-U32LE groups; the 24 groups
  (six nonzero) obey `g[5] = 150*(g[0]+g[1])`,
  `g[7] = 150*(g[2]+g[3])`, with `g[4] = g[6] = 0`. The configuration tariff
  candidates are 150 and 120 mEUR/kWh. All annual blocks are zero in this
  specimen. The names support monthly/yearly archive hypotheses, but the
  eight-word subgroup structure differs from USB's six-word groups. No
  one-to-one period, category or chronology mapping is established.
  The hourly HST also contains seven running-time counters in seconds, distinct
  from consumption counters; do not convert them to kWh without power data.
- The [Aldes consumption instructions](https://assets.aldes.fr/assets/docsFR/FuYzzH7O/t.one-aquaair-notice-d-utilisation.pdf#page=11)
  describe cumulative readings; a detailed monthly/yearly screen has not been
  established. [AldesConnect documentation](https://assets.aldes.fr/assets/docsFR/t.one-aquaair-t.one-air-notice-d-utilisation.pdf#page=15)
  is a reported lead for monthly consumption by category. No matching app series
  was supplied; verify availability and granularity before relying on it.

The 15 December 2026 AquaAIR research handoff adds no reliable history mapping.
Further comparison awaits the raw HST and its `ConsoMonth`/`ConsoYear` blocks;
aggregate exports alone do not resolve USB period or block ordering.

Potential future independent comparisons include dated `.hst` exports, available
AldesConnect data, complete community captures with reliable dates, and already
available captures across dates or tariffs. The public HST specimen above is an
existing lead, but direct comparability with the USB block layout remains
unestablished. No new hardware action is part of this consolidation.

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
Under the candidate energy/cost interpretation, these could be a current-period
block refreshed less often than cumulative totals. The five stable predecessors
are compatible with completed periods. This strengthens the existing historical
blocks followed by cumulative counters hypothesis, including its **monthly**
variant, but does not discriminate months from other periods or cached snapshots.
A six-hour refresh interval is not a six-hour accounting period. No month, order,
calendar boundary or new energy entity is assigned.

## AquaAIR follow-up, 7–8 December 2026

All 22 supplied complete P26 from the [v0.4.0 sample](../../validation/validation.md#aquaair-v040-validation-sample--78-december-2026)
are retained in `aquaair_v040` of the [December corpus](../../captures/tone-field-evidence-2026-12.json).
Blocks 1–7 have respectively **1,1,1,1,1,4,19** distinct contents. B6 raw words
are `[13,0,68,1950,0,10200]`, `[13,0,74,1950,0,11100]`,
`[13,0,79,1950,0,11850]`, `[15,0,83,2250,0,12450]`; changes are first sampled
at 14:21:49.221, 20:22:28.988 on 7 December and 02:22:49.748 on 8 December UTC.
Roughly six-hour spacing corroborates the older refresh observation, without
identifying its accounting period. Stable predecessors and no sampled midnight
rollover do not distinguish monthly archives from other cached periods.

B7 gives DHW 872 → 875 kWh, cooling unchanged at 462, heating 2562 → 2581;
costs respectively 130.800 → 131.250, 69.300 unchanged, 384.300 → 387.150 EUR.
These increments again match 0.150 EUR/kWh; no independent IHM totals are
supplied. Hourly sampling and gauge changes support a DHW recharge interval,
without identifying the exact physical switching instant or valve state.

## Hypotheses, not established mappings

The community reference describes a six-word energy/cost pattern across the
pages, suggests fifteen monthly historical blocks in `0x25`/`0x26`/`0x28` and
archived totals in `0x27`, possibly from before a reset. These are useful leads,
not verified period labels, ordering, reset dates or local IHM matches. The
observed duplicate block could reflect repeated data or another relationship;
the capture alone cannot distinguish them. `0x27` contains nonzero words whose
meaning and monetary interpretation have not been independently established.

## Open questions and future evidence

- Which IHM screen and period corresponds to each block? Are the blocks monthly,
  annual, rolling periods, partial current periods, or another grouping?
- What is the chronology within and across pages, and why do some blocks repeat?
- Are all six fields, units and scales consistent between pages and models?
- What event, if any, archives or clears `0x27` data? How do power loss and an
  incorrect PAC calendar affect boundaries and labels?
- Do tariff changes recalculate historical monetary values as they do observed
  cumulative estimates? Are IHM values rounded or aggregates of other blocks?

Useful future evidence would pair complete frames with independent dated data,
PAC local date/time and model/versions, including naturally occurring period changes.
The IHM may validate cumulative readings, but its detailed history capability is unconfirmed. Repeated observations of one installation
must remain distinguishable from independent installations. Preserve raw frames
privately and redact identifying information before sharing. No new hardware test
is part of this inventory.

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
words, consistent with **150 m€/kWh** under the candidate B6 interpretation and
the existing B7 scale. No new independent IHM comparison or tariff experiment is
supplied.

B6 changes less often than cumulative B7, supporting the working hypothesis of
counters for a current period with less frequent updates. Sampled changes are
roughly six hours apart, with the interval spanning the OTA longer; this does not
identify the actual update instants or prove an exact refresh frequency. Neither
monthly nor other calendar periods, ordering or rollover boundaries are assigned.
The 25 observed normal navigation cycles support acquisition on this installation;
they do not resolve energy-history semantics or require a controller change.
