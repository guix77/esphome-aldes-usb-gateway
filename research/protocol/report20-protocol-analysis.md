# Report 0x20: complete byte inventory and differential analysis

Analysis of 27 November 2026; zero-based offsets in the complete frame.
Constants are observations, not reserved fields or a vendor specification.

## Corpus and limitations

**L** comprises 11 complete 41-byte reports reconstructed from private logs on
26 November, 17:06:22.873–21:28:22.731. All have valid signature/checksum and
identical bytes. Overlapping source excerpts and two timestamps only 2 ms apart
mean these are not necessarily11 independent physical events, much less11 devices.
**P** is the same corpus in [public frames](../captures/frames.jsonl) and the
secondary fixture, with 13–19 zeroed and checksum recomputed. It adds no observations;
redacted zeros are not PAC values. The later private write log yielded no complete
valid20 in its reconstructed RAW RX blocks. Synthetic frames are not hardware evidence.

Community [HACF #583](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/583)
reports TOP0x8125 at 5–6 and BOT at 9–10, with IHM TOP8125 /BOT03. No complete
independently reanalysed frame for that example is available; only reported fields
can be compared. Local raw TOP0x8134 equals owner-reported Modbus register 0x0001
33076; later IHM confirmation is recorded in [validation](../validation/validation.md).

Bytes 13–19 and the original checksum are withheld as potentially identifying.
Their actual meaning is unproven and other unknown fields can still be sensitive.
Do not compare anonymized checksums to originals as a PAC state change.

## Complete 41-byte map

Every unredacted value below occurs11/11 times; no change between the10 adjacent
pairs. LE16 groupings do not prove actual field boundaries.

| Offset | Observed value | Interpretation / evidence |
|---|---|---|
| 0 | `FA` | RX signature, confirmed in L. |
| 1 | `FD` | RX signature, confirmed in L. |
| 2 | `29` | Total length 0x29=41, confirmed. |
| 3 | `FF` | Constant header byte; exact purpose unknown. |
| 4 | `20` | Report type0x20, confirmed. |
| 5 | `34` | With 6, unsigned LE16=0x8134=33076, exact owner-reported user-Modbus version equality. |
| 6 | `81` | High byte of proposed TOP version word, community association and local equality. |
| 7 | `08` | Unknown; with 8 LE16=8. Possible subversion, enum or wider field; unproven. |
| 8 | `00` | Unknown, possible high byte of 7–8. |
| 9 | `03` | With 10 LE16=3, published Bottom version; community BOT mapping, later owner IHM corroboration. |
| 10 | `00` | Possible high byte of 9–10. |
| 11 | `02` | Unknown; with 12 LE16=2, no proven secondary-version meaning. |
| 12 | `00` | Possible high byte of 11–12. |
| 13 | redacted | Unknown, constant in L; potentially identifying. |
| 14 | redacted | Unknown, constant in L; potentially identifying. |
| 15 | redacted | Unknown, constant in L; potentially identifying. |
| 16 | redacted | Unknown, constant in L; potentially identifying. |
| 17 | redacted | Unknown, constant in L; potentially identifying. |
| 18 | redacted | Unknown, constant in L; potentially identifying. |
| 19 | redacted | Unknown, constant in L; potentially identifying. |
| 20 | `00` | Unknown field boundary. |
| 21 | `25` | Unknown uint8=37 or part of a word; no unit. |
| 22 | `00` | Unknown, constant zero in L; not proven reserved. |
| 23 | `00` | Unknown, constant zero in L; not proven reserved. |
| 24 | `00` | Unknown, constant zero in L; not proven reserved. |
| 25 | `01` | Unknown: boolean, enum, bitfield or part of a wider word. |
| 26 | `03` | With 27 LE16=3, coincides with installed thermostat count only on one configuration; not a validated zone count. |
| 27 | `00` | Unknown, possible high byte of 26–27. |
| 28 | `02` | With 29 LE16=2; enum/bitfield also possible. |
| 29 | `00` | Unknown, possible high byte of 28–29. |
| 30 | `02` | With 31 LE16=514 or two independent bytes 2; unknown. |
| 31 | `02` | Unknown; independence/boundary unproven. |
| 32 | `00` | Unknown, constant zero in L; not proven reserved. |
| 33 | `00` | Unknown, constant zero in L; not proven reserved. |
| 34 | `00` | Unknown, constant zero in L; not proven reserved. |
| 35 | `00` | Unknown, constant zero in L; not proven reserved. |
| 36 | `00` | Unknown, constant zero in L; not proven reserved. |
| 37 | `00` | Unknown, constant zero in L; not proven reserved. |
| 38 | `34` | Equals byte 5 in L, no established relationship. |
| 39 | `FE` | FE terminator, validated. |
| 40 | redacted | Two’s-complement additive checksum, original withheld; public checksum recomputed. |

Other groupings remain arithmetically possible: LE32(5)=0x00088134,
LE32(9)=0x00020003, LE32(25)=0x02000301. Values alone do not establish widths,
signedness, units, options, a model ID, ECS capability, reversibility or zone count.
Signed interpretation of 5–6 would be negative without corroboration; the confirmed
local equality uses unsigned16.

## Independent comparisons and negative results

The [user Modbus gateway](https://github.com/guix77/esphome-aldes-tone) labels
0x0001 U16 software version; [TOUG](https://github.com/djtef/toug/blob/main/doc/telecommande.md)
labels remote-control register 1 TOP version. Those address spaces are not generally
interchangeable. IHM display encoding and all firmware variants are not established
by one equality. 0x8134 local versus0x8125 community establishes different reported
values, not which other bytes vary with revision or why.

A private search of **all 38 contiguous four-byte windows** of each original frame,
including redacted positions, found no direct match for the owner-reported IHM ID
from user-Modbus0x000E–0x000F in LE/BE or word-swapped forms. This excludes those
representations for that value/corpus, not transformed, truncated, noncontiguous,
different or absent identifiers. The ID and original bytes remain private.

TOUG remote-control30026 (0x754A) describes configured channels with its own
transformation. A raw 3 at 26–27 is not proof of that register, physical dampers,
thermostat count or units. There is no raw cross-model AIR/AquaAIR comparison or
same-device firmware-change corpus here. Unknown7–8/11–12 may be subversions,
options or composites; no automatic capability selection is justified.

## Useful differential evidence

Compare passive full20 with exact TOP/BOT/IHM versions, display radix, model,
probe/options and thermostat configuration on independently documented equipment.
Separate configured zones, radio thermostats and physical dampers. Multiple devices
with one variable controlled are stronger than coincidental equal integers.
If a normal owner-planned startup/update occurs, capture early values and times;
community reports of initialFF do not define a universal sentinel. Analyse IDs
privately, share equality/offset findings only after redaction. Do not provoke
power cuts or change firmware merely to obtain a version comparison.

See [capture policy](../captures/README.md), [community evidence](../validation/community-validation.md)
and the [protocol reference](../../docs/protocol.md).
