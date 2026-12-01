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
- [Earlier 0x26 and IHM comparison](../../captures/README.md#0x26--compteurs-cumulés): the final block was compared to the AIR interface on 26 November; [write/energy capture](../../captures/writes-2026-11-27.md#periodic-acquisition) records later energy cycles. Earlier frames and IHM photos are indexed in the capture directory; they are not independent samples merely because they appear in multiple files.
- [Protocol reference](../../reports/README.md#other-reports) and [decoder](../../../components/aldes_usb/secondary.h): current layout and implemented cumulative values.
- [Community protocol, pinned revision](https://github.com/kikisarem/aldes-pilot-community/blob/17f6ae941552a4dd8db7d1866445fdb7361c05a8/COMMUNITY_PROTOCOL.md): reports community comparisons attributed to RD13; the monthly and archive interpretations remain explicitly tentative.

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
cooling/heating and totals were compared with the IHM; DHW remains unqualified.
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

Useful future evidence would pair complete frames and independently recorded IHM
screens with timestamps, PAC local date/time and model/versions, followed by
naturally occurring period changes. Repeated observations of one installation
must remain distinguishable from independent installations. Preserve raw frames
privately and redact identifying information before sharing. No new hardware test
is part of this inventory.
