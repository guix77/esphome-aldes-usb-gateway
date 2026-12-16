# T.One USB captures

## Technical monitoring handoff, 16 December 2026

[Selected word and timing excerpts](technical-monitoring-2026-12-16.json) retain
the supplied Markdown source digest, corpus scope, transformations and limits.
These decoded excerpts are not complete frames or a new analysis of private logs.
Interpretation belongs in the [P24 audit](../reports/0x24.md) and
[report transitions](../topics/report-transitions/README.md#continuous-monitoring-on-air-and-aquaair-1516-december-2026).

## Integrated native CDC DMA AIR cold start — 14 December 2026

[`usb/native-cdc-cold-start-air-6e7251a.txt`](usb/native-cdc-cold-start-air-6e7251a.txt)
retains the supplied post-connection logs and accompanying Home Assistant
observations at firmware `6e7251a`. Startup acquisition preceded the logger;
the [integrated feedback](../topics/usb-enumeration/README.md#integrated-native-cdc-air-feedback--14-december-2026)
distinguishes confirmed reception from the unconfirmed startup sequence/duration.

## Integrated native CDC DMA AIR writes — commit `6e7251a`

[`usb/native-cdc-dma-writes-air-6e7251a.txt`](usb/native-cdc-dma-writes-air-6e7251a.txt)
retains the supplied command/readback logs and identifies accompanying Modbus,
byte-difference and recovery observations as maintainer reports. Full frames and
Modbus logs were not supplied. Interpretation and qualification limits are in the
[integrated feedback](../topics/usb-enumeration/README.md#integrated-native-cdc-air-feedback--14-december-2026).

## Native CDC AIR navigation without delay — 14 December 2026

[`usb/native-cdc-immediate-navigation-air-2026-12-14.txt`](usb/native-cdc-immediate-navigation-air-2026-12-14.txt)
retains the maintainer-supplied energy excursion, both ACK byte sequences, decoded
energy publications and the following normal report. Provenance and timing limits
are recorded in the excerpt; the [navigation timing record](../topics/report-transitions/README.md#navigation-ack-timing-experiment)
interprets the 68 ms cycle and scopes the hardware validation.

## Integrated native CDC AIR timeout excerpt — 14 December 2026

[`usb/native-cdc-framer-timeout-air-2026-12-14.h`](usb/native-cdc-framer-timeout-air-2026-12-14.h)
retains the maintainer-supplied 154-byte rejected stream (partial `0x26`, complete
valid `0x21`) and selected printed event times. Its comments document provenance,
concatenation, original-stream digest, clock anonymization and checksum adjustment.
The native framer and adapter tests include this byte source directly; no duplicate
fixture is retained. The [integrated feedback](../topics/usb-enumeration/README.md#integrated-native-cdc-air-feedback--14-december-2026)
records the positive reception/navigation/energy trial and its qualification limits.

## AIR CDC line coding — 13 December 2026

[`usb/line-coding-air-2026-12-13.txt`](usb/line-coding-air-2026-12-13.txt)
retains selected existing ESPHome log lines, including the GET's original
boot-relative timestamp and seven response bytes. Provenance, selection and
transformations are recorded in the excerpt. Interpretation and hardware
qualification limits are in the [USB enumeration record](../topics/usb-enumeration/README.md#line-coding-standardization--13-december-2026).

## Native CDC AIR acquisition feedback — 14 December 2026

[`usb/native-cdc-acquisition-air-feedback-2026-12-14.txt`](usb/native-cdc-acquisition-air-feedback-2026-12-14.txt)
retains selected existing native CDC acquisition logs, including requested ACK
bytes, valid-report diagnostics and `ready`. Provenance and selection are in the
excerpt; the [USB enumeration record](../topics/usb-enumeration/README.md#native-cdc-acquisition-feedback--14-december-2026)
distinguishes reception evidence from unconfirmed USB delivery.

## Native CDC AIR passive RX and K1 comparison — 14 December 2026

- [`usb/native-cdc-passive-air-feedback-2026-12-14.txt`](usb/native-cdc-passive-air-feedback-2026-12-14.txt):
  two checksum-valid `20` reports 80.063 seconds apart, using the passive reader.
- [`usb/native-cdc-slave-k1-failure-air-feedback-2026-12-14.txt`](usb/native-cdc-slave-k1-failure-air-feedback-2026-12-14.txt):
  full 88-byte K1 request, 24-byte discard, supplied DWC2 watchdog backtrace and
  unchanged 18 °C readbacks after restart, in Slave/IRQ mode.
- [`usb/native-cdc-dma-k1-air-feedback-2026-12-14.txt`](usb/native-cdc-dma-k1-air-feedback-2026-12-14.txt):
  DMA artifact settings, full +1/restore TX bytes and subsequent matching
  `21` diagnostics confirming 18 → 19 → 18 °C on the same AIR.

Each excerpt records provenance, selection, transformations and timing limits.
The [USB research outcome](../topics/usb-enumeration/README.md#research-outcome--14-december-2026)
separates observations, hypotheses and qualification limits. RX payloads for the
K1 trials are omitted: validity/readback are parser diagnostics, not independently
checked raw RX or USB delivery confirmations. No full private logs are retained.

## Earlier T.One report corpus

The original 26–27 November corpus concerns one AIR with three thermostats and no ECS. Offsets are zero-based in complete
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

## Installation ID redaction

Before publishing a T.One P22 capture, zero complete-frame bytes **5–8**
(Installation ID, U32LE). Preserve length, offsets, timing and every other field.
For complete valid frames recompute the additive checksum; for deliberately
invalid frames adjust it to preserve the original error syndrome. Do not retain
the original checksum beside a masked identifier. Mask the bytes present in a
partial capture and leave it partial, without inventing a checksum.
Remove decoded Installation ID values from entity exports, HST selections and
sensor log messages too. Stream export preserves recorded payload bytes, but cannot recover source-log
losses. Exports remain private until
reviewed; it does not automatically anonymize this field. Do not publish original
HST files merely to support an identifier comparison.

The existing public corpus was checked across research excerpts and captured
native fixtures. Fourteen P22 entries in `frames.jsonl` and the matching
`capture_22` in `tests/fixtures/secondary_captures.h` now have bytes 5–8 zeroed
and their checksums recomputed. Other frame bytes, order and timestamps are
unchanged. Other retained P22 excerpts already have zeros in those four bytes
and are unchanged. The masked field cannot support later identifier comparisons;
it is an anonymization placeholder, not an observed zero identifier.
`tests/test_capture_privacy.py` checks complete/partial P22 in spaced hex,
compact hex and captured C arrays, including nested research selections;
it runs with the native test script and release checks. The retained material
supports protocol inspection without reproducing the private installation ID.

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

## User-command queue, 3 December 2026

[Selected corpus](queue-2026-12-03.json): owner-provided ESPHome log excerpts from
one T.One AIR with K1–K3 and no ECS, running the local queue/control-retention
implementation. Exact tested firmware/source hash was not supplied. The working
Markdown document was read in its rendered preview; the complete inline owner
message supplied the three persistence reports. Private source filenames and the
working document are not published. Selected excerpts are not a complete bus log;
omitted lines do not prove absence of events. No independent Modbus comparison or
electrical capture was supplied for this campaign.

The corpus retains **37 distinct payloads**, deduplicating repeated bytes: 19 valid RX reports
(18 `0x21`, one `0x26`), ten setting writes, two ACKs, four rejected 90-byte
reports and two interrupted 64-byte prefixes. Sequences reference payloads with
recorded log times. All complete frames were reconstructed from their available
chunks. The fast multizone excerpt lacks initial state/full frames; the paced
excerpt lacks its first TX bytes. These remain explicitly partial sequences,
without invented frames. Complete persistence reports normalize to the same
payload as the physical override and therefore reuse it.

| Sample | Observation and scope |
|---|---|
| Same-zone coalescing | K1 initially 16 °C; 16.5 submitted, 17 queued, 17.5 replaces it. Only 16.5 and 17.5 written and confirmed. |
| Fast multizone | K1/K2/K3 confirmations at 11:40:52.536/.586/.615: 79 ms from first to last. First submission/enqueue times are absent. |
| Host-paced multizone | Active K2 16.5; K2 17 and K3 17.5 wait. K2 successor TX dump 11:43:12.621, delivery 11:43:32.382, matching readback follows; K3 then completes immediately. |
| Energy | Valid `0x26` 11:48:12.435, valid return `0x21` 11:48:32.498: 20.063 s residence. Three 16 °C requests queued at 11:48:14.836, 17.691 and 20.420. First setting TX at 32.499, after normal readback; K1 waits another approximately 20 s for delivery, then K2/K3 follow. |
| Air mode then zones | Heating comfort → Heating eco (raw 1 → 2), followed by K1/K2/K3 16.5/17/17.5 °C. Confirmations 11:50:12.466/.542/.576/.619 span 153 ms; the initial mode TX was 11:50:02.668, so 153 ms is not total request-to-completion latency. |
| Physical override | K2 18 °C confirms at 11:52:12.588. Physical K2 19 °C first appears at 11:52:32.523 and is published in HA at 33.032. It remains at 19 through reports at 52.430, 11:53:12.463 and 32.428, about 60 s after first observation. This is observation persistence, not a power-loss durability test. |
| Missing remembered target | Individually off K3 has raw zero target; activation is refused at 11:33:45.010 with "No saved temperature". This is a separate known limitation. |

Log printing, command admission, USB callback timestamps and PAC application are
not the same clock event. Replay uses selected log ordering/times; it does not
establish electrical timing. Owner-confirmed pilotability during energy is
consistent with all three requests being accepted on `0x26`; continuous visual
availability is not independently measured by these dumps.

### Normalization and checksum evidence

Report `0x21` vacation bytes 5–12 and clock bytes 77–80 are zeroed. The final
checksum byte is adjusted by the change in sum: valid frames still sum to zero,
and all four rejected complete frames still sum to **206 (`0xCE`)**. No rejected
report is repaired or promoted to an observation. Each rejected/valid pair differs
only in the requested two-byte target field after normalization, while retaining
the same checksum byte. This repeats the earlier non-atomic-buffer-update pattern;
it remains an interpretation of received bytes, not PAC implementation proof.

The 64-byte `0x26` and `0x21` prefixes remain incomplete and have no claimed full
checksum. Actual energy blocks, zone temperatures and unidentified fields are
retained as observations from one pseudonymized installation. The `0x26` final
block is `[0,119,3167,0,25466,677738]`; no new historical-period interpretation is
assigned. Byte 86 of `0x21` is `0B` here; that does not establish a write counter
or physical damper mask. No identifiers, addresses, credentials or original PAC
clock/vacation bytes are published. Original checksum bytes for redacted `0x21`
are not retained alongside the normalized frames.

Payloads were checked against fingerprints computed independently from the
normalized preview bytes. These FNV-1a fingerprints detect transcription mistakes;
they are not authentication or provenance signatures. The original additive
syndromes are retained separately. `tests/test_queue_captures.py` checks lengths,
redaction, syndromes, timeline references and the derived C++ fixture. Native
adapter tests replay four complete selected sequences (coalescing, energy,
mode/targets and physical override), including byte-exact outgoing commands,
checksum rejection and both recognized interruptions. Two startup stabilization
reports are simulated and explicitly distinguished from captured steps.

The owner reported no automatic retransmission or untimely USB recovery. These
selected successful traces do not qualify every failure path: cancellation while
an intention is still waiting, 90-second expiry, 60-second retained-state
expiration, USB-loss cancellation, uncertain delivery, AquaAIR/DHW and queued
vacation actions remain hardware-unqualified. See the
[validation record](../validation/validation.md#user-command-queue-hardware-validation--3-december-2026)
and [remaining work](../../TODO.md#user-command-reliability).

## Selected AIR/AquaAIR field evidence, 6–7 December 2026

[Deduplicated corpus](tone-field-evidence-2026-12.json): selected complete frames,
interrupted prefixes and delivery/confirmation events from three supplied excerpts.
Source metadata includes equipment, firmware scope, public issue/comment links
where available, UTC log timestamps, input line references and SHA-256 digests of
the **supplied excerpts**, not the linked full logs. The local AIR excerpt has no
public source URL. Original logs and network/HA telemetry dumps are not copied.

Before the v0.4.0 extension below, the corpus stored **56 distinct payloads**: 49 complete RX, two ACK controls and
five incomplete 64-byte prefixes. The three original sequences reference 33
complete RX observations. The developer-research sequence adds references to
35 selected observations (nine P24, 24 P26 and P21 endpoints), including overlaps
with those earlier sequences; repeated normalized bytes are stored once. This covers AquaAIR
restoration/reversion, AIR delayed restoration and 100 seconds of subsequent
readbacks, AquaAIR 83/86, raw P22 39–40 (its former setback hypothesis is
reassessed in the [configuration comparison](../reports/0x22.md#public-hst-comparison)), recharge gauge and
three energy samples including both observed host-delivery timing patterns.
Interpretations and scope remain in the
[field record](../validation/validation.md#aquaair-field-feedback--6-december-2026)
and [AIR validation](../validation/validation.md#air-k1-restoration--7-december-2026).

P21 vacation bytes 5–12 and PAC-clock bytes 77–80 are zeroed, and complete-frame
checksums recomputed; original checksum bytes are not retained. Partial P21
prefixes mask only present private offsets and remain incomplete, without an
invented checksum. External UTC log times preserve intervals. The source's RX
log time (`received_at_utc`) is distinguished from payload-dump time (`time_utc`);
USB delivery messages retain their own reported durations. None is an electrical
bus timestamp. Unknown fields and energy readings remain pseudonymous observations.

The owner's 4,105-report / 24-cycle / 96-recharge-frame totals, IHM readings and
physical actions are **not independently reproducible from this selection**.
No frame, setting write, omitted interval or whole-log statistic is reconstructed
from a hypothesis. `python3 -B tests/test_field_evidence.py` checks redaction,
framing/checksums, deduplication, provenance references and the derived sequences
without requiring private files or firmware builds.

The `aquaair_research` source metadata adds the supplied developer-research
excerpt's SHA-256 and the reported upstream compressed-source digest, which was
not independently recomputed. Its 64 complete records were checksum-checked;
only the needed 35 are retained. The identical P22, unrelated P23 and additional
P21 level-transition samples add no necessary evidence for the new dependency
claims and are omitted. `original_log_line` identifies the upstream log line;
`input_lines` identifies the supplied excerpt. The exact nine-frame dependencies
and 24-frame block chronology are checked offline; constancy across all 4,105
P21 frames still depends on the owner's full-file analysis.


### AquaAIR v0.4.0 selection, 7–8 December 2026

The existing [December corpus](tone-field-evidence-2026-12.json) now also contains
sequence `aquaair_v040`. Source: supplied
`aldes-aquaair-v0.4.0-validation-sample.log` (Edtech/Aarklendoia), selected upstream
lines with UTC timestamps and compact unchanged full-frame hex. Its independently
computed SHA-256 is
`c454b966813347d7d9a3ca364207fb0c6431726290d71eb277b70c844d63cd00`.
The sample attributes upstream compressed-log SHA-256
`2fcadc96aaa34419193733050ba623469f2a081efb7ae9a63b993954c29b2562`;
the compressed source was not supplied or independently checked. No public URL
was supplied for this selection. The two identical upstream P23 observations
are represented by only one record in the supplied sample.

All 70 supplied records pass length, header, terminator and additive checksum
checks: 45 P21, 22 P26, one each P22/P23/P24. Retain 32 P21 spanning the byte-86
increment, energy return, temporary/restored K1 and gauge transitions; the sole
P24 for physical-field candidates; and all 22 P26 for block chronology. Omit the
remaining redundant P21, already represented P22 and unrelated P23. This adds
55 retained frame observations and 42 distinct normalized payloads, reusing
existing payload IDs where equal. The corpus now has **98 distinct payloads**:
91 complete RX, two ACK controls and five interrupted prefixes.
Selected original event messages retain ACK timing, write availability and raw
candidate publications; RX event duplicates are omitted because the corresponding
frame already records that physical observation. They do not prove continuous
HA availability or absence of events between selected lines.

The existing P21 redaction applies: zero vacation bytes 5–12 and clock bytes
77–80, then recompute the checksum; other frame bytes are unchanged. UTC event
times, upstream line numbers and sample line numbers remain. P24/P26 bytes are
unchanged. Midnight wrap is normalized to 8 December. Do not recover PAC clock
behavior from these redacted bytes or promote supplied whole-file totals to
locally verified counts. [Validation scope](../validation/validation.md#aquaair-v040-validation-sample--78-december-2026)
and [P24 candidates](../reports/0x24.md#aquaair-active-sample-7-december-2026-candidate-identities)
are maintained separately from this provenance record. The existing offline
field-evidence check covers these additions without hardware access.

### AquaAIR v0.4.1 selection, 8–9 December 2026

Sequence `aquaair_v041` extends the same [December corpus](tone-field-evidence-2026-12.json).
Source: Aarklendoia/Edtech’s supplied `aldes-aquaair-v0.4.1-validation-sample.log`,
1,708 lines selected from `aldes-v0.4.1-redacted.log.gz`. Its SHA-256 independently
matches `4ef568a9e17555087de42f9efe970c8dbd3c5a578619de3b4b329f529a6e68d2`.
The sample attributes upstream gzip SHA-256
`792280e79242585fcd673a8a7c918b94fc51c28c0381c6b5f8038bf180130244` to the
[source comment](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/1#discussioncomment-20255126).
Only the local sample was inspected; neither that discussion nor the gzip was
opened, so the upstream digest remains reported. Dates are supplied in the sample’s
UTC segment markers; midnight advances to 9 December. Each marker’s inclusive
upstream range was checked against the number of supplied source lines, including
untimestamped API reconnection lines, which are not retained.

All **108 complete RAW RX** independently pass framing, length, terminator and
checksum checks: **83 P21 and 25 P26**. The sample also contains 50 valid ACK
controls, two valid settings commands, 28 recognized packet-boundary interruptions
and one incomplete-frame timeout, each with a 64-byte preview. One trailing
32-byte RAW fragment at a selection boundary is omitted; it is not an additional
PAC framing error or a frame to join with another excerpt.

Retain 77 P21, all 25 P26, both settings commands, the ACK controls and rejected
prefixes, plus relevant delivery/state messages. Six redundant endpoint P21 are
omitted. This adds 183 payload observations and 175 selected messages, referencing
73 new distinct normalized payloads. The corpus now contains **171 distinct
payloads**: 154 complete RX, four controls/settings and 13 incomplete prefixes.
Existing identical payloads, including four payload IDs already represented in
the preceding corpus, reuse their IDs. No duplicate RAW log or generated C++ fixture is added.

The existing P21 redaction is unchanged: zero vacation bytes 5–12 and PAC-clock
bytes 77–80, then recompute complete-frame checksums. Original P21 checksum values
are not published. Settings-command masks and P26 bytes are unchanged; incomplete
previews remain incomplete. Preserve original-log and sample line references,
RX timestamps separately from RAW dump times, and the original logged USB durations.
Before redaction, the byte-86 bracket differs only at offsets 77, 86 and 89; source
metadata records those offset numbers, without retaining clock/checksum values.
The normalized public pair differs at 86 and recomputed checksum 89.

The 42,552-line / 4,359-P21 full-source totals, 709/3,650 byte-86 populations and
853 consecutively unchanged gauge readings remain source-reported. The sample
contains the 24-valued gauge endpoints and their report-counter span, not every
intervening value. Its contiguous incident segment (upstream lines 17998–18106)
was checked for all application ACK/settings TX; none appears there. The retained
protocol selection is not an electrical bus-silence audit or continuous HA history.
The [field record](../validation/validation.md#aquaair-v041-validation-sample--89-december-2026)
separates the pre-OTA v0.4.0 command sequence, post-OTA owner-confirmed v0.4.1 and
unqualified v0.4.2 recovery. `tests/test_field_evidence.py` checks the retained
cycles, block chronology, unknowns, gauge brackets, serial writes and passive return.

### AquaAIR ECS handoff, 10 December 2026

The existing [December corpus](tone-field-evidence-2026-12.json), sequence
`aquaair_ecs_20261210`, retains six full P24 frames supplied verbatim in
`aldes-aquaair-2026-12-10-handoff.md` for arreus (Yanis), T.One AquaAIR 6,
gateway v0.4.1. The source entry records the handoff's locally computed SHA-256;
`input_lines` refer to that handoff, not upstream log lines. The handoff attributes
the following original-input SHA-256 values; they were **not** recomputed here:

| Original input | Reported SHA-256 |
|---|---|
| `aldes-tone-aquaair-6-logs.chauffe.ECS.txt` | `4e70bb16aabc3e95067e5707ed46609d16516a401e3a4a3754e1e836faf5daef` |
| `tableau.pac.ECS.csv` | `e6d676b49fc8b0c578e69abcf117995322cadd3d6b1eb04aa4171731112760af` |
| `logs.rapport.0x20.txt` | `522f01bceb04ba039c0081d03d2f6f656c3ba1cd9bc7e4ab37533268f285c047` |

Upstream provenance: [ECS/IHM submission](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/1#discussioncomment-20294037)
([USB](https://github.com/user-attachments/files/36171490/aldes-tone-aquaair-6-logs.chauffe.ECS.txt),
[IHM CSV](https://github.com/user-attachments/files/36171659/tableau.pac.ECS.csv));
[evening navigation submission](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/1#discussioncomment-20300162)
([USB](https://github.com/user-attachments/files/36184155/logs.rapport.0x20.txt)).
These references identify the supplied analysis; neither discussions nor original
inputs were reopened. Only selected handoff frames were checked locally.

The supplied reconstruction assembles contiguous `RAW RX +000/+032/...` chunks
to the declared frame length, excluding rejected/interrupted frames. Its reported
551 valid frames comprise ECS P24 410, P21 30, P22 8, P28 2, P23 1; evening
P25 60, P20 12, P24 11, P26 8, P21 7, P28 2. All reportedly sum to zero modulo
256. These population counts are attributed analysis, not a reproduction from
the six retained specimens. Only their complete framing, length, terminator and
checksum are independently checked in the offline field-evidence test.

Selected times are local 13:03:20.553, 13:03:40.533, 13:04:00.528, 13:04:40.522,
15:00:00.472 and 15:01:00.466. `time_local` preserves that clock without inventing
a UTC offset; evening navigation times in the research record are explicitly UTC.
P24 bytes and checksums are unmodified; only hex spacing/case is normalized.
No P20 identifying bytes or full original logs are retained. The non-identifying
[shared P20/P22 slice](../reports/0x20.md#shared-aquaair-configuration-slice-10-december-2026)
is recorded in the existing P20 report. Native fixtures are generated from these
six corpus payloads in `tests/fixtures/aquaair_ecs_captures.h`, with drift checked
offline. The [P24 report](../reports/0x24.md#aquaair-ecs-comparison-10-december-2026)
owns the angle, pressure, probe and internal-state findings; the
[navigation record](../topics/report-transitions/README.md#aquaair-evening-navigation-10-december-2026)
owns the ACK matrix and K1 timeline. Neither native replay nor these supplied
observations establishes cross-model hardware compatibility.


### AquaAIR synchronized USB/HST selection, 6–12 December 2026

Sequence `aquaair_hst_20261212` in the existing
[December corpus](tone-field-evidence-2026-12.json) retains selected evidence from
Aarklendoia/Edtech's `aarklendoia-research-evidence.md`, supplied 12 December.
The source entry records the handoff's computed SHA-256 and the supplied digests
of `aldes-capture-complete.log.gz`, `Journal3_5min.csv.gz`, `Journal4_1h.csv.gz`,
`Journal1_Alarmes.csv` and `hst2csv.py`. Only the handoff was read; these original
inputs were not reopened. The HST observations are contributor-decoded CSV,
not an independently decoded original HST. This extends the same contributor's
December observations, not the number of independently observed installations.

The supplied scan reconstructs contiguous RAW RX chunks after a valid-page
header to the advertised length, and reports additive sum modulo 256 = 0 for
27,347 frames: 27,173 P21, 12 P24, 153 P26, six P23 and three P22. P21 spans
6 December 10:33:54 to 12 December 17:45:24 PAC-local time. Journal3 has 21,759
unique timestamps, including 1,815 in the common time range. These aggregate
results are attributed to the supplied analysis, not rerun or recoverable in
full from the selected records.

Keep 27 complete frame observations: six P21 transition pairs for byte 86,
five stable gauge pairs with their HST `DhwV40` readings, two P21 examples with
different HST masks, one P21 with `DhwProd=1`, and two contrasting P24 examples.
Omit one redundant gauge75 P21 and the later mask0 P24. Normalized payloads reuse
existing IDs, including observations overlapping earlier selections. Preserve
HST bracket annotations and the six hourly `Pac` counter excerpts with their
supplied inferred bounds; `input_lines`/`input_line` locate the handoff, not the
original log. No full logs or duplicate capture file are added.

`time_local` is **PAC-local CET**, not the logger or USB receive clock. P21 times
were decoded by the contributor from bytes 77–80. P24 times are estimates from
the preceding P21 clock plus elapsed log time; fractional digits do not imply
independent absolute-time precision. HST timestamps use the same local clock.
This differs from earlier selections' UTC RX times; do not merge them as one
clock or count the overlap twice. Keep the existing P21 redaction: zero vacation
bytes 5–12 and clock bytes 77–80, then recompute the checksum; P24 bytes remain
unchanged. Supplied decoded PAC times are kept as correlation coordinates, while
original calendar/checksum bytes are not retained. Thus the original FAT-clock
decoding cannot be independently replayed from the public normalized payloads.

The [P21 analysis](../reports/0x21.md#synchronized-aquaair-usbhst-comparison-612-december-2026)
owns room temperatures, bytes 83/86 and the gauge interpretation. The
[outlet-state topic](../topics/outlet-states/README.md#synchronized-aquaair-usbhst-comparison-612-december-2026)
owns the mask scan and its limits; the
[P24 comparison](../reports/0x24.md#synchronized-aquaair-hst-comparison-612-december-2026)
owns the additional probe/state negative evidence. Selected frames support
sample-level inspection; they do not reproduce the population scans, alarm
absence, runtime estimates or continuous mechanical states.


### AIR HST/HA electrical-drive selection, 11–12 December 2026

Sequence `air_hst_ha_20261212` in the existing
[December corpus](tone-field-evidence-2026-12.json) retains selected evidence from
`tone-air-hst-ha-evidence.md`, supplied by the maintainer on 13 December 2026.
The source entry records the handoff's computed SHA-256 and reported digests of
the private HST, HA CSV, compressed USB capture and unchanged `hst2csv.py`.
Only the handoff was read. The original HST, full decoded journal, HA CSV, USB
log and decoder were not reopened or published; population results remain
attributed to the supplied analysis.

Retain one complete P21, the selected four-byte HST date prefix and four-byte
status slice with original header/payload file offsets, decoded K3 operating
values, the HA K3 on/off interval, and all six supplied mismatch/off-transition
time pairs. HST slices are not a complete record or proof of its checksum.
`input_lines` refer to the handoff; the HST's original file offsets are explicitly
separate. HA channels use neutral K1a/K2/K3 labels without entity or room names.
No original HST file or duplicate full capture is retained.

Normalize USB hex and apply the existing P21 redaction: zero vacation bytes
5–12 and PAC-clock bytes 77–80, then recompute the checksum; other bytes remain
unchanged. Keep the supplied decoded time for correlation, not the original P21
clock/checksum. HST/P21 FAT times were interpreted as UTC+1 winter local time;
HA times are already UTC. The P21 event's `time_utc` is the converted PAC clock,
not a logger/USB receive timestamp. The HST date prefix is a selected permitted
excerpt and remains unchanged. The [existing outlet-state topic](../topics/outlet-states/README.md#air-hst-and-ha-electrical-drive-comparison-1112-december-2026)
owns the comparison method, aggregate results, zero-target K3 observation and
negative P21 mask search. These excerpts support sample-level inspection, not
reproduction of the full 457-record matrix, 23 active zero-target K3 records or
6,845-frame USB scan.

### AIR overnight selection, 13 December 2026

[Selected slices and source-derived tables](air-overnight-2026-12-13.json) come
from the private `aldes-research-20261213` handover. Its analysis and successful
`replay.txt` were reused; neither private originals nor the supplied full-corpus
verification were rerun. The acquisition used a temporary local v0.5.1 variant
repeatedly requesting technical monitoring after spontaneous P21 returns, not
stock firmware. Reported valid totals are 2,045 P24, 207 P21, 56 P22 and six P23.
Original frame reconstruction used contiguous `RAW RX +offset` blocks and checked
length, signature, FE terminator and additive checksum. This selection does not
independently repeat those extraction checks.

The JSON retains 136 P24 **slices at complete-frame offsets 5–44**, selected as
the union of the 124 nearest HST pair frames (within 15 s), the seven electrical
K1-only frames and their three predecessors, and one example per qualifying
HST-mask/word-25 combination. Overlap is stored once. `source_csv_row` is a
one-based data row of the supplied `p24_frames.csv`, excluding its header;
`selection` records each reason. HST row references likewise address the retained
152-row sample array, including the two boundary observations. Bytes are unchanged
within each slice; no header, tail or original checksum is retained or invented.
These are not complete checksum-valid public frames.

Publication review keeps the prefix's existing target slots, state candidates,
valve candidates, ventilation word and known fan/compressor fields. No identifier,
calendar or schedule field is established in that retained prefix. Unknown P24
fields, particularly 79–82, have no established harmless meaning, so **all bytes
45–84 are withheld** rather than redistributing the complete corpus. No raw HST,
third-party decoder or verification script, original archive, HA entity identifier,
installation identifier, schedule or original filename is published. The HST
projection retains only relative time, low-ten-bit mask, Procedure and Pw; all
other supplied HST columns are omitted. HA observations retain only channel
aliases, electrical state and relative event times.

All `t` values are seconds relative to the logger's local midnight, without a
calendar date. HST sample times already have the median P21 FAT offset
**28,420.808 s** subtracted; do not subtract it again or apply another timezone
compensation. HA UTC was converted to Europe/Paris winter local time. At each
observation use the last HA event at or before that time; unknown/unavailable
state must not become an off state. K1b has no electrical sensor. HST brackets
are adjacent records no more than 310 s apart with identical masks; electrical
agreement ignores K1b. Equal brackets do not establish continuous state.

The selected bytes and observations allow independent inspection of all 124
word-25/Procedure/Pw pairs, examples of bracket selection and word-37 values,
and all three unchanged-prefix K1-only comparisons. They **do not** reproduce the
1,833-frame mask/categorical scans, population ranges or full histograms. Those
remain supplied results, as do the other-report, Stt0 and decoder-comparison
aggregate tables. `clock_offsets` retains the supplied derived offset series
for its range/median, not raw FAT calendar bytes. Private input SHA-256 digests
in `source_sha256` identify the USB logs, HST exports, HA source and decoder
implementations; they do not prove the omitted extraction steps. Those require
the private originals. HST record checksums were not independently verified.

Conclusions belong in the existing [outlet-state topic](../topics/outlet-states/README.md#air-overnight-p24hstha-comparison-13-december-2026),
[P24 analysis](../reports/0x24.md#air-overnight-hst-associations-13-december-2026),
[P22 comparison](../reports/0x22.md#same-installation-stt0-comparison-13-december-2026),
[P23 overview](../reports/README.md#configuration-comparison-with-a-public-aquaair-history-export),
[energy history](../topics/energy-history/README.md#available-evidence) and
[clock investigation](../topics/clock-write/README.md#overnight-clock-anomaly-13-december-2026).
No new hardware validation or protocol mapping is claimed.
