# Individual outlet states (T.One AIR and AquaAIR)

Investigation suspended pending new evidence (13 December 2026). **No individual
outlet-state mapping has been established over USB.** The objective is to identify
a live logical channel state that could support zone `hvac_action`, not to claim measurement of mechanical
damper position. Thermostat mode, target temperature, heat demand, logical channel
state, electrical actuator drive and actual opening are distinct quantities.

## Remote-control Modbus reference

Aldes installations can have nine thermostat zones (K1–K9) and ten outlets,
with K1a/K1b sharing a thermostat; see the
[zone layout and its limits](../../reports/0x21.md#zones-dampers-and-candidate-slots).
The [TOUG project](https://github.com/djtef/toug) by djtef exposes logical channels
from holding register **5029 (`0x13A5`) on the remote-control Modbus bus**.
The following convention is verified against its
[implementation](https://github.com/djtef/toug/blob/5f3c03ad6b050b8cca9054b212b1aaf902a9e716/esphome/devices/telecommande_air.yaml#L272-L343).

| Channel | Bit (zero-based) | TOUG mask | HST field order |
|---|---:|---|---|
| K1a | 0 | `0x001` | Same |
| K1b | 1 | `0x002` | Same |
| K2 | 2 | `0x004` | Same |
| K3 | 3 | `0x008` | Same |
| K4 | 4 | `0x010` | Same |
| K5 | 5 | `0x020` | Same |
| K6 | 6 | `0x040` | Same |
| K7 | 7 | `0x080` | Same |
| K8 | 8 | `0x100` | Same |
| K9 | 9 | Not declared | `0x200` candidate |

TOUG's [register table](https://github.com/djtef/toug/blob/5f3c03ad6b050b8cca9054b212b1aaf902a9e716/doc/telecommande.md)
says bit 3 for K2; its actual configuration uses bit 2. Prefer the implementation
when comparing masks. The HST ordering agrees for the declared channels, but not
all bits vary in the available HST specimen, and K9 is not independently verified
on Modbus.

The [AIR package](https://github.com/djtef/toug/blob/5f3c03ad6b050b8cca9054b212b1aaf902a9e716/esphome/devices/tone_air.yaml)
includes separate remote-control, user-Modbus, USB and GPIO inputs. The
[AquaAIR package](https://github.com/djtef/toug/blob/5f3c03ad6b050b8cca9054b212b1aaf902a9e716/esphome/devices/tone_aquaair.yaml)
inherits the same channel definitions. Its GPIO `commande_k*` signals are distinct
from `canal_k*`. The [author's explanation](https://www.hacf.fr/toug-aldes-t-one/)
distinguishes logical channel activation from intermittent electrical drive of
thermal actuators. Neither is an independent measurement of mechanical position.
TOUG's [thermostat example](https://github.com/djtef/toug/blob/5f3c03ad6b050b8cca9054b212b1aaf902a9e716/README.md#ajouter-un-thermostat)
uses the channel state for `hvac_action`; its remote-control implementation also
checks refrigerant-circuit routing (`Coil AIR`).

The [USB configuration](https://github.com/djtef/toug/blob/5f3c03ad6b050b8cca9054b212b1aaf902a9e716/esphome/devices/usb.yaml)
logs incoming UART data without decoding these channel states. Register 5029 is
not a user-Modbus address or a USB offset by implication. There is no established
USB Modbus RTU interface or arithmetic translation of the register number.

## Historical HST evidence

The public AquaAIR history export shared by Evariste86 on
[HACF #576](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/576), dated
24 June 2021, has reported SHA-256
`64ff3db60c822151d517d624c290f15a354b7313700bad750e19168bc64c9b38`.
See also [AndroidDRE's journal analysis](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/580)
and the [source index](../../sources.md#additional-technical-and-historical-references).
The named journal fields in record type `0aaf` support interpreting the low ten
bits of a little-endian state word as channel flags. The following counts are
from a supplied follow-up analysis of the same 21,776 journal records, not a
second independent installation or a new synchronized USB/Modbus trial.

| K1a | K1b | Records |
|---:|---:|---:|
| 0 | 0 | 19,565 |
| 1 | 1 | 2,139 |
| 1 | 0 | 72 |
| 0 | 1 | 0 |

The supplied comparison finds K1a/K1b measured temperatures equal in all
21,776 records and their respective setpoints equal in all 21,776 records.
Nevertheless, K1a alone is active in 72 records, distributed across 40 runs of
consecutive five-minute samples. The longest run has ten samples spanning
45 minutes, not proof of continuous activity throughout that interval.
This supports a finer-grained logical state than the common K1 thermostat
settings. It does not establish physical outlet position or universal K1 behavior.

Among the 392 samples with bit 2 set, K2's measured temperature is at or below
its target in 295 and above it in 97. K3 never meets that comparison in those
samples. Bit 4 is associated with K4 (196 of 299 samples at or below target).
Bits 3 and 6–9 do not vary in this specimen. These are descriptive associations,
not independent observations or validation of a thermostat control algorithm.
Earlier supplied findings also report correlation of the HST channel flags with
fan operation; this does not establish physical damper position.
The reported fan-speed targets also overlap between masks, and one mask can
have multiple targets. Neither instantaneous temperature error nor fan speed
alone can reconstruct the exact channel state.

For arithmetic cross-checking, the supplied low-ten-bit mask histogram is:

| Decimal mask | 0 | 1 | 3 | 4 | 5 | 7 | 16 | 17 | 19 | 20 | 23 | 35 | 48 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Records | 19242 | 27 | 1846 | 236 | 16 | 107 | 77 | 29 | 158 | 8 | 25 | 3 | 2 |

The histogram and marginal totals can be checked against one another. The
original HST and its parsed journal are not included with the supplied results;
the journal extraction and sample-level comparisons have not been independently
reproduced for this record.

## USB evidence and negative results

Offsets below are zero-based in the complete USB frame. The earlier
[AIR owner observations](../../reports/0x24.md#individual-dampers-findings-and-unknowns)
retain the partial P24 readings and their timing limitations. P24 word 25 was
zero when stopped and three in several different observed opening combinations;
P21 byte 86 also remained `0x0A` with zero then two dampers open. Neither is an
established direct physical-outlet mask. The old gateway's outlet inputs were
GPIO signals, not simultaneous readings of remote-control register 5029.

### AIR K2 closure

A supplied scan of ten complete checksum-valid 87-byte P24 reports from an
existing AIR experiment compared five physically annotated pre-closure frames
with three post-closure frames. Two uncertain transition frames were excluded.
For each of the 79 adjacent two-byte windows starting at offsets 5–83, the scan
compared the low ten bits in both byte orders against the following expected
values, requiring equality in every retained frame of each group.

| Before → after (decimal) | Tested convention | Matching windows |
|---|---|---:|
| 7 → 3 | K1a/K1b + K2 → K1a/K1b | 0 |
| 5 → 1 | K1a + K2 → K1a | 0 |
| 3 → 1 | Compact thermostat numbering | 0 |
| 11 → 3 | Former K2-bit-3 hypothesis | 0 |
| 6 → 2 | K1b + K2 → K1b | 0 |

A separate per-bit scan across bytes 5–84 found changes in known compressor
frequency and Th6 temperature fields as well as an unassigned bit. No independent
comparison identifies the unassigned bit as a channel flag. Correlation with this
single transition is insufficient for a mapping.

The supplied frame-list digest is SHA-256
`d346ba35697bd501f51d4191df569246e8298292803c8261c6438b1fdf07da1b`.
The complete annotated frames are not retained with the supplied analysis, so
the scan is a reported negative result, not a locally replayable fixture. It
excludes only the tested representations and physical-state expectations in
these eight frames. Delayed or different logical states, other encodings and
other reports remain possible. In particular, P24 word 25 is not universally
excluded as some form of internal logical state.

### Outlet slots versus thermostat slots

A supplied comparison of earlier AIR and six-zone AquaAIR logs gives the
following configuration values. The P22 configuration mapping itself is
maintained in the [P22 audit](../../reports/0x22.md); this comparison concerns
only the uncertain relation between configuration and live slots.

| Field | AIR | AquaAIR |
|---|---|---|
| P22 +47, 10 LE16 open-area slots | 91, 0, 91, 91, 0, 0, 0, 0, 0, 0 | 405, 91, 153, 153, 153, 153, 153, 0, 0, 0 |
| P22 +67, 10 LE16 closed-area slots | All zero | All zero |
| P22 +95, configured outlet count | 3 | 6 |
| P22 +43/+45, opening/closing times | 60/60 (raw) | 60/60 (raw) |
| P24 +5..24, 10 LE16 target slots | 1800, 1800, then zeros | One nonzero first slot, then zeros |

The AIR configuration's second open-area slot is zero despite a nonzero second
live target. If the area order follows K1a/K1b/K2…, K1b could be absent or
unconfigured. That is a hypothesis, not a wiring inventory. Do not equate P22
physical outlet slots with P21/P24 thermostat slots or infer units for the raw
areas and times.

### Missing discriminating AquaAIR capture

The six-zone AquaAIR heating capture is described in the
[P24 comparison](../../reports/0x24.md#six-zone-aquaair-labeled-ihm-comparisons-and-history-export-leads).
The supplied follow-up counts 106 valid P24 and 157 valid P21 reports; P24 word 25
is three in 84 frames and zero in 22. During P24 acquisition only the first target
slot is nonzero. The last P24 is at 13:19:38.875; additional target slots first
appear in P21 at 13:20:38.887, then 13:20:58.890 and 13:21:18.877. There is no
subsequent P24 or independently observed K2-only state in that capture. These
counts and timings are supplied results, not a new verification of the full log.
The available 0/3 values therefore cannot distinguish K1-specific activity from
a global state on AquaAIR.

### Synchronized AquaAIR USB/HST comparison, 6–12 December 2026

The [12 December handoff](../../captures/README.md#aquaair-synchronized-usbhst-selection-612-december-2026)
adds same-installation USB and contributor-decoded HST CSV comparisons. These
are supplied population results, not a new decoding of original HST or a local
rerun of the full-log scan. Selected complete frames retain HST brackets for
sample-level inspection; they do not reproduce the entire scan.

Use the low-ten-bit convention above: K1a bit 0, K1b bit 1, K2 bit 2 through K9
bit 9. Select P21 bracketed by equal HST masks no more than 310 seconds apart;
an exact HST timestamp may serve as both ends. This yields 23,532 P21 frames:

| Decimal mask | 0 | 3 | 4 | 5 | 7 | 8 | 15 | 32 | 35 | 36 | 37 | 39 | 40 | 47 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| P21 frames | 8677 | 195 | 3718 | 150 | 4015 | 15 | 60 | 285 | 615 | 514 | 135 | 4523 | 15 | 615 |

No adjacent two-byte window starting at offsets 5–86, in either byte order and
masked to its low ten bits, equals the HST mask across all selected rows.
The best exact agreement is 36.873%, equal to the all-zero baseline. This excludes
only those tested direct representations in this corpus, not delayed, encoded,
scattered or other-report channel telemetry. Equal bracketing samples do not
prove the state was continuous between them.

In all 21,759 HST timestamps, K1a/K1b measured and target temperatures are equal,
while channel-state counts are 00 = 17,094, 10 = 129, 11 = 4,536, 01 = 0.
This independently extends the earlier specimen's evidence for distinct logical
channels sharing thermostat values. There are also 238 HST samples with a nonzero
channel mask and `RealVentUI=0`; neither fan speed nor temperature equality is a
substitute for the mask or a measurement of mechanical position.

Of the 12 supplied P24 observations, word 25 is 1 in eleven with nearest HST mask
0, and 3 in one with mask 39 (`0x027`, K1a/K1b + K2 + K5). Bracketing masks also
agree for the retained examples. These values do not directly equal the full
channel mask. **There is still no K2-only P24**, even though K2-only P21 is now
represented. The next discriminating observation remains necessary to separate
K1-specific from global internal-state hypotheses; no mapping is established.

### AIR HST and HA electrical-drive comparison, 11–12 December 2026

The maintainer supplied a passive-acquisition comparison on the three-zone
T.One AIR with gateway v0.5.0. The
[selected HST/HA slices and complete normalized P21](../../captures/README.md#air-hstha-electrical-drive-selection-1112-december-2026)
retain the evidence and source digests. The original HST remains private.
Results below are supplied analysis, not a local rerun of the original HST,
HA CSV or USB log. HA binary sensors observe **electrical actuator commands**,
not mechanical opening; no simultaneous remote-control Modbus reading is claimed.

The embedded HST schemas name a four-byte channel/status bitfield at **payload
offset 25** in both 69-byte and 94-byte Journal3 records. Its low bits 0–9 are
explicitly named K1a, K1b, K2…K9. These are HST record offsets, not USB offsets;
upper bits are not identified here. The unchanged contributor decoder yields
21,786 five-minute records, but its length-based record selection does not
independently validate an HST record checksum.

#### Logical activation versus electrical drive

The common interval contains 457 HST records, spaced exactly 300 seconds, from
11 December 08:21:54 to 12 December 22:21:54 UTC. HST and P21 FAT timestamps are
interpreted as winter local time (UTC+1); HA CSV times are UTC. HA state at an
HST timestamp is the most recent event at or before that time, without carrying
a known state across an explicit unavailable state. Nearest P21 temperatures
within 30 seconds give mean absolute differences of 0.034/0.032/0.025 °C for
K1/K2/K3, supporting this alignment on the observed installation.

| Channel | HST off / HA off | HST off / HA on | HST on / HA off | HST on / HA on |
|---|---:|---:|---:|---:|
| K1a | 392 | 1 | 0 | 64 |
| K2 | 324 | 2 | 0 | 131 |
| K3 | 453 | 3 | 0 | 1 |

All six disagreements have HST off while HA electrical drive is still on.
Each precedes the corresponding HA transition to off by 4.5–65.0 seconds; the
capture retains their individual timestamps. This supports a close relationship
between logical activation and electrical drive on this AIR, with no observed
HST-on/HA-off sample in the overlap. Delayed electrical deactivation is a possible
explanation, not an established cause or timing constant. K3 has only one active
HST sample in this interval, limiting positive-state coverage. Five-minute
sampling and these comparisons do not establish continuous equivalence or
mechanical damper position.

#### K3 active with a zero thermostat setpoint

At **11 December 22:21:54 UTC**, HST has K3 active with `ThCon3=0`,
`ThMes3=15.25 °C`, `FreqReal=39 Hz` and `RealVentUI=280 rpm`. The selected
94-byte record's status slice is `0C 00 82 00`, whose low ten bits are `0x00C`
(K2 + K3). HA K3 electrical drive is on from 22:21:02.561 to 22:24:03.463 UTC.
The retained P21's PAC clock is 23:21:52 local (22:21:52 UTC), two seconds
before the HST sample; its K3 target at bytes 17–18 is zero. Exact HST file
locations, date/status byte slices and the HA interval are retained with that
frame, without publishing the complete HST record or original file.

The supplied full-log analysis reports K3 target zero in all 6,845 extracted
P21 and 23 active-K3 records with `ThCon3=0` in the full decoded Journal3.
Those totals cannot be reproduced from the selected single example. The example
supports both logical activation and electrical drive despite a zero thermostat
setpoint. **A zero setpoint does not establish an inactive channel.** The reason
for activation is unknown; neither an active channel nor global fan/compressor
activity alone establishes a zone heating request.

#### P21 direct-mask search with an independent HST reference

The supplied USB scan finds 6,845 complete checksum-valid P21 and no P24.
Selecting P21 bracketed by adjacent five-minute HST samples with identical
low-ten-bit masks yields 6,382 frames:

| Decimal mask | 0 | 4 (K2) | 7 (K1a + K1b + K2) | 3 (K1a + K1b) |
|---|---:|---:|---:|---:|
| P21 frames | 4493 | 1079 | 615 | 195 |

No adjacent two-byte window starting at offsets 5–86 in either byte order,
restricted to its low ten bits, matches the reference mask across all selected
frames. Best agreement is 70.4%, equal to the constant-zero baseline. Equal
bracketing samples do not prove a continuous mask between them; the brief K3
example is not represented in these stable-mask populations. This independent
AIR reference complements the AquaAIR negative result, excluding only the tested
direct representations in these corpora. It does not identify a USB mapping or
exclude delayed, scattered, encoded or other-report channel telemetry.

### AIR overnight P24/HST/HA comparison, 13 December 2026

The [selected evidence](../../captures/README.md#air-overnight-selection-13-december-2026)
comes from the same three-zone AIR, using a temporary local v0.5.1 variant that
repeatedly requested technical monitoring after spontaneous return to P21. It is
not a stock firmware validation. The supplied analysis found 2,045 valid P24,
207 P21, 56 P22 and six P23. The results below supersede approximate counts for
this acquisition only; earlier acquisitions remain separate evidence.

HST was aligned by subtracting the median P21 FAT-clock offset, 28,420.808 s,
from its local timestamps; HA UTC was converted to Europe/Paris winter time.
HA uses the last known event at or before each observation, without interpolation.
Of 150 five-minute HST observations inside the P24 span, agreement with HA is
149/150 for K1a, 150/150 for K2 and 149/150 for K3 (448/450 overall). These are
electrical actuator signals, not mechanical positions. There is no K1b HA sensor:
missing electrical observation must not be interpreted as measured off.

| Electrical channels at P24 time | None | K2 | K1a + K2 | K1a | K2 + K3 | K1a + K2 + K3 |
|---|---:|---:|---:|---:|---:|---:|
| All P24 frames | 942 | 623 | 467 | 7 | 3 | 3 |

Select P24 bracketed by adjacent HST records at most 310 s apart with identical
low-ten-bit masks, requiring HA agreement after ignoring K1b. This gives **1,833**
frames: mask 0 = 880, mask 4 = 578, mask 7 = 375. Equal brackets do not establish
continuous state between observations. There is no qualifying K1-only or K3-only
group. Every contiguous two- and four-byte window wholly within payload offsets
5–84 was tested in both byte orders and at every possible shift of ten bits:
**no exact mask match**. No single byte categorically separates all three groups.
Two-byte windows starting at 40 and 82 do separate them, but overlap known
fan/compressor fields or the copied compressor low byte. They are not independent
channel flags. More complex, delayed or multi-field representations remain possible.

The three electrical K1-only openings contain 3, 3 and 1 P24 respectively. All
seven retain offsets 5–44 identical to the preceding all-off frame. That frame
precedes electrical activation by 13.280, 0.280 and 68.278 s respectively. This
weakens a live direct-state representation in that prefix, with timing and
logical/electrical differences still unresolved. It does not exclude other bytes
or establish AquaAIR behavior. The selected slices reproduce these comparisons;
the whole-corpus scans above remain supplied results, not replayable from this subset.

The [P24 word-25 and word-37 findings](../../reports/0x24.md#air-overnight-hst-associations-13-december-2026)
contradict direct equality of word 25 to the HST mask on this AIR, including K2-only
observations. They do not identify its physical meaning or establish an AquaAIR mapping.

#### Decoder comparison and other-report limits

Both private HST decoders agree on all ten channel flags at every joined timestamp:
before/after exports contain 21,786/21,760 five-minute records and 10,777/10,752
hourly records. The embedded 69-byte and 94-byte five-minute schemas describe
three distinct four-byte flag fields at payload offsets 25 (channel/status),
29 (DefrostReg/HpAlloc/HpDesire) and 33
(DhwProd/AirProd/GetPipe/SetPipe/Procedure), including the four-byte FAT timestamp
in these offsets. AndroidDRE's supplied decoder reads one secondary byte after
the primary word and applies combined labels, explaining divergences. Use the
unchanged dictionary-driven decoder for Procedure/Pw correlations. For example,
before-export five-minute mismatch counts are Procedure 4,166 and DhwProd/GetPipe
3,362 each. Exact aggregate counts and private-source hashes are retained with
the selected evidence; no private code or raw HST is redistributed. HST record
checksums were not independently verified, and this is a decoder comparison,
not hardware validation of every label.

P22/P23 are invariant in the overnight AIR and supplied AquaAIR captures; the
[configuration comparison](../../reports/0x22.md#same-installation-stt0-comparison-13-december-2026)
adds no live channel field. P26 variations support the existing
[energy-block interpretation](../energy-history/README.md#available-evidence),
not a live-channel candidate. No P20/P25/P27/P28 occurs in the three supplied logs;
earlier limited captures of those pages were not reanalyzed. TOUG 5029 remains
the established low-bit reference; 30/35 occur in mask-like test preconditions,
and 142 is read as `canaux_actifs` U_WORD with unknown precise semantics in the
pinned implementation. None establishes another USB mapping. No active-channel
bitfield was found in the decoded configuration list; this is not a full-memory
absence claim. No new mapping is established. Investigation is suspended until
new discriminating evidence is available.

## Next discriminating observation

The maintainer's 15 December 2026 research handoff reports **2,569 K2-only active
records** in Aarklendoia's history. This makes that installation a useful candidate
for a future targeted, synchronized USB comparison. No new reliable individual
outlet-state mapping follows from that count. These are supplied aggregate
results, without new raw excerpts or a reanalysis of the history here.

**For resumption: an independently observed K2-only state on AquaAIR remains the
priority.** The existing AquaAIR capture lacks this discriminating state; AIR
K2-only observations do not fill that gap. Then compare the other states
below. Use an existing installation, preferably one with independent logical-channel
readings. Capture complete P24 reports with several stable
observations of each state, using normal thermostat controls and actual observed
activity rather than assuming an immediate response to a target change.

| Observed logical channels | Expected mask if TOUG/HST convention applies |
|---|---|
| K1a + K1b only | `0x003` |
| K2 only | `0x004` |
| K1a + K1b + K2 | `0x007` |
| None | `0x000` |

If only K1a is active, use `0x001` and `0x005` instead of `0x003` and `0x007`.
Record which outlets actually exist. K1a/K1b need not switch together. Record
independent channel values, observed physical activity when available, target
and actual temperatures, air mode, fan/compressor state, DHW/defrost state and
capture times. Allow the real equipment to settle; do not assume the raw P22
timing values are seconds. Include transition reports and disclose observation,
polling or debounce delays.

Simultaneous register 5029 readings from an already functioning TOUG setup would
be especially valuable, but are not required for the initial USB comparison.
Do not add another bus master, change wiring or send unqualified USB commands.
Keep anonymized complete frames and independent observations using the existing
[capture policy](../../captures/README.md) and
[community validation guide](../../validation/community-validation.md).

Test P24 word 25 and the same two-byte windows against the independently
observed mask. A repeated K2-only logical state with word 25 still equal to three
would further weaken that candidate. A matching transition would require
repetition and cross-installation validation before assigning a mapping.

## Gateway implications

No decoder or climate-action change is justified yet. A zero target alone cannot
substitute for an observed inactive channel, as the AIR K3 comparison shows.
Do not expose P24 word 25
as an individual outlet state or infer that every zone is heating from global
fan/compressor activity. Once a reliable channel mapping exists, independently
qualify the distinction between an inactive enabled zone (`idle`) and an explicitly
off zone, heating/cooling direction, DHW/defrost routing and data freshness.
If the current reports remain insufficient, investigate other documented or
observed telemetry paths; no new USB report number or command is established here.
