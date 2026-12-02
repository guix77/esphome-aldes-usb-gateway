# T.One AIR captures,26–27 November2026

One AIR with three thermostats and no ECS. Offsets are zero-based in complete
frames. These anonymized files are evidence with the limitations below, not an
exhaustive TX/RX transaction recording or manufacturer specification.

`frames.jsonl` reconstructs complete RAW RX blocks plus the supplied26 capture,
deduplicated by log time and bytes; source filenames removed. All advertised
lengths, FE terminators and zero additive checksums were checked. Log timestamps
are not necessarily IHM sample times. Three IHM photographs in `ihm/` were selected
and stripped of metadata. They show technical readouts, not independent electrical
USB captures.

| Page | Distinct timestamp+bytes entries |
|---|---:|
|20|11|
|21|245|
|22|14|
|23|12|
|24|58|
|25|1|
|26|1|
|4A|19|

<a id="0x26--compteurs-cumulés"></a>
## 0x26 cumulative totals

At 22:06:40.686,175 bytes, final block149 has sixLE32
`[0,119,3145,0,32130,849150]`: DHW/cooling/heating kWh then milli-EUR, following
community mapping and IHM comparison. Heating3145 kWh/849.15 EUR, cooling119/32.13,
total 3264/881.28. IHM around 20:51/20:59 rounded to 3145/849,119/32,3264/881.
No dates are assigned to other blocks.

Manual loop from 21: ACK25 at 22:06:30.886 delivered22:06:40.660, valid26 at
22:06:40.680; ACK26 at 22:07:12.916 delivered22:07:20.664, valid21 at 22:07:20.680.
Targets18/19/18 unchanged. From 24, ACK25→26→ACK26→24 was observed twice.
At that historical stage repeated automatic operation was still pending; later
periodic checks are in [write evidence](writes-2026-11-27.md) and [validation](../validation/validation.md).

## 0x24 IHM comparisons, AIR only

### 18:04–18:05 stopped

Frame 18:05:12.630: K1/K2/K3OFF, global AirOFF; compressor 0 Hz/current0A,
indoor fan 0 rpm/outdoor level0; ThoA11°C, Th5/Th6/Th3=22/23/22°C,
ThoR1=11°C, outlet30°C, EEV1=250 pulses, desuperheat0, flow0m³/h, static10 Pa.

### 20:52–20:53 heating

Frame 20:52:02.726: K1ON, K2/K3OFF; K1 target/current18/17.8°C,
K2=18/18, K3=0/15.5. Compressor target 15/actual 34.7 Hz; indoor fan target/actual 290 rpm,
outdoor level5; ThoA8°C; Th5/Th6/Th3=56/56/57°C; ThoR1=6°C, outlet59°C,
EEV1=143 pulses/current4.1A/protection04; air4m/s/static12 Pa/flow230m³/h.
These are near-time comparisons, not millisecond synchronization.

| Offset | Candidate encoding | Stopped | Heating | Interpretation |
|---|---|---:|---:|---|
|25|LE16/1|0|3|Unknown; not direct damper mask|
|37|LE16/1|0|275|Ventilation-related unknown|
|39|U16/10|0|290.1|Actual indoor fan rpm, AIR corroboration|
|41|U16/10|0|15|Target compressor Hz|
|43|U16/10|0|35|Actual compressor Hz|
|45|S16/100|11|8.3|Outside ThoA°C|
|51|S16/100|22.18|56|Th5°C, later AIR noon corroboration|
|53|S16/100|23.04|55.52|Th6°C, same|
|59|S16/100|22.49|56.84|Th3°C, same|
|67|S16/100|10.6|6.3|ThoR1°C, same|
|75|Provisional/100|31.62|30.18|Unknown, not AIR outlet|

5/7/9 are K1–K3 targets LE16/100.47/49/57/65 are−40 sentinels in these
AIR frames; do not import AquaAIR probe names. No physical vent state identified.
At 20:59–21:01 IHM alone showed K1/K2ON,K3OFF, targets18/19/0, compressor 33.3/34.7 Hz,
fan target 325/actual 324 rpm; no simultaneous24 was identified, so no arbitrary pairing.

## Additional files

- `report24-2026-11-27.jsonl`:12 complete morning24 frames; with 58 historical
  frames gives70; A2 is the final entry and is not an extra71st observation.
- `report24-ihm-2026-11-27.jsonl`:27 separate noon24 frames, valid lengths/checksums;
  [IHM comparison](../reports/0x24.md#validation-ihm-complémentaire--27-novembre-midi).
- `writes-2026-11-27.json`:TX, rejected/valid pairs, interrupted prefixes and
  energy-return evidence; original invalid-frame error syndromes preserved.
- HA JSON/CSV:read-only snapshot and numeric5-minute aggregates, neutral entity
  prefixes and redacted IHM identifier; not second-level raw Recorder history
  or independent Modbus technical probes. See [0x24 audit](../reports/0x24.md).

## Anonymization

20 bytes 13–19 are zeroed as potentially identifying.21 vacation5–12 and clock77–80
are zeroed. Valid-frame checksums are recomputed without changing length/offsets.
For deliberately rejected21 examples, checksum adjustment preserves the **original
sum modulo 256**, so they remain invalid for the same syndrome. Fixtures use the
same normalized data. No network/authentication lines or original filenames are
published. Log times remain to compare timelines/photos; unknown fields can still
contain unidentified sensitive information. Original logs stay local in ignored
`captures/`. See the [research guide](../reports/README.md) before sharing new data.

Daily release defaults are documented in [acquisition](../../docs/architecture.md#acquisition-and-return-to-normal-operation),
not determined by historical notes saying polling/writes were disabled during a trial.

## Navigation manuelle du 30 novembre 2026

[Trames et ACK anonymisés](navigation-2026-11-30.json) : un exemplaire par rapport, fragments interrompus et délais relatifs. Voir [l’analyse de navigation](../topics/report-transitions/README.md#manual-startup-navigation-on-30-november-2026) pour le contexte, les limites et les champs masqués. Les valeurs énergétiques restent celles observées sur une installation pseudonymisée.


The four complete energy frames in [navigation-2026-11-30.json](navigation-2026-11-30.json)
were reconstructed byte-for-byte from six-word blocks transcribed from the owner’s
original log, with recorded headers and trailing bytes. Lengths and original
checksums were checked; the source log itself is not included. They are one
observation sequence, not independent samples. See the [energy investigation](../topics/energy-history/README.md).

## Nine-byte candidate, 2 December 2026

Three negative AIR trials, their sanitized relative TX/RX chronology and the
original-capture retention policy are archived in the
[nine-byte investigation](../topics/frame-9/README.md). Original logs remain
local; payload-zeroed extracts must not be used as evidence of field values.
