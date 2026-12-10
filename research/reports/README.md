# T.One USB protocol analysis

This reference describes observed **T.One** exchanges and how to contribute
evidence. It does not establish compatibility with other equipment using the
Connect Box brand. Offsets refer to complete frames, starting at zero. The
layouts and masks draw on the pinned Aldes Pilot sources, not Modbus; see
[provenance](../sources.md).

## Reading order and evidence

1. [Architecture](../../docs/architecture.md): PAC host, emulated USB device, descriptors and task ownership.
2. [Framing and command vocabulary](#framing): envelope, checksum and settings writes.
3. [Report transition findings](../topics/report-transitions/README.md): observed transitions, non-deterministic destinations,
   interrupted/hybrid reports, USB receipt versus application confirmation, and failed experiments.
4. Detailed byte audits: [0x20](0x20.md),
   [0x21](0x21.md), [0x24](0x24.md).
5. [Other reports](#other-reports), [energy history](../topics/energy-history/README.md),
   [acquisition and durable K1 return](../../docs/architecture.md#acquisition-and-return-to-normal-operation),
   [data lifetime](../../docs/architecture.md#availability-and-persistence), [USB investigation](../topics/usb-enumeration/README.md).
6. [Anonymized captures](../captures/README.md), [hardware evidence](../validation/validation.md),
   [community sources and licenses](../sources.md).

A **confirmed observation** is supported by the named capture or controlled check.
A **reported observation** records the owner's or community's account without a
complete independently replayable trace. **Likely interpretations** have matching
values/trends but incomplete discrimination; **hypotheses** remain unproven.
Constants, zeros and equality in one installation are not reserved fields,
capability indicators or model detection. Public anonymized duplicates and test
fixtures are not extra independent observations.

## Framing

PAC-to-device frames use `FA FD LEN FF OPCODE ... FE CHECKSUM`, or the local
`FF FD` signature. `LEN` is the complete length, 7–255 bytes. The sum of the
complete frame including its checksum is zero modulo 256: the checksum is the
two's complement of the preceding sum, not CRC8-DARC. Device-to-PAC frames use
`FD FA`. The component requires the `FF FD` signature and exactly 90 bytes for
the known local [report 0x21](0x21.md); an unknown-shaped `FA FD` report 21 is
not decoded as that layout.

USB packets are at most 64 bytes. A short packet or zero-length packet ends a
transfer. An incomplete frame at that boundary, on a bus reset, receive loss,
error or fragment expiry is discarded. The implementation consumes a valid
outer frame as a whole; it does not interpret header-like bytes nested in an
invalid payload as a separate live report. See the [architecture](../../docs/architecture.md)
and the [transition evidence](../topics/report-transitions/README.md#interrupted-and-hybrid-frames)
for processing and observed interruptions.

### Settings command 0x10

The settings command is an 88-byte `FD FA 58 FF 10 ... FE CHECKSUM` frame. It
uses the captured write template, not a copy of report 21: unchanged controllable
fields are `FF`, and bytes 53–72 retain twenty zeros. A single-zone target changes
the word at 13 + 2 × (zone − 1), with other targets masked; Air or ECS changes
only its respective mode byte; vacation clear writes zero to bytes 5–12. See the
[report 0x21 comparison](0x21.md#comparison-with-settings-command0x10) for the
complete distinction between receive and command fields. These masks do not prove
that arbitrary writes are safe across models.

USB delivery does not confirm an application change. The component requires a
newer matching report after delivery; ordinary commands are not retried on an
uncertain result. Its admission and local limits are described in
[architecture](../../docs/architecture.md#settings-transactions) and
[configuration](../../docs/configuration.md#component-options).

### Recovery controls

The component's bounded automatic recovery responds to fresh reports on the
following allowlist; it does not send the list as a timed sequence:

| Report | Control bytes |
|---|---|
| `0x20` | `FD FA 08 FF 40 20 FE A4` |
| `0x25` | `FD FA 08 FF 45 25 FE 9A` |
| `0x26` | `FD FA 08 FF 46 26 FE 98` |
| `0x27` | `FD FA 08 FF 47 27 FE 96` |
| `0x28` | `FD FA 08 FF 48 28 FE 94` |

Freshness, reservation, failure and budget guards apply; an ACK does not prove a
specific next page. This is separate from explicitly requested technical
acquisition. See [recovery boundaries](../../docs/architecture.md#recovery-and-update-boundaries)
and the [observed transitions](../topics/report-transitions/README.md).

## Other reports

Detailed single-report inventories are maintained for [0x20](0x20.md),
[0x21](0x21.md) and [0x24](0x24.md). The energy block inventory for `0x25`–`0x28`
is in [energy history](../topics/energy-history/README.md); only the final `0x26`
block is used for cumulative energy and cost entities. Unknown periods are not
assigned calendar labels.

| Report | Length | Interpreted fields and limits |
|---|---:|---|
| `0x22` | 112 | Four little-endian 16-bit heating/cooling limits at offsets 9, 11, 13 and 15, divided by 100. Peak and off-peak tariffs are at 87 and 89, divided by 1000. The peak tariff association was corroborated by an owner-reported 0.270→0.271 change; an off-peak 0.207→0.208 change was also reported. This does not establish a USB tariff-write command. |
| `0x23` | 119 | Four programs of seven little-endian 32-bit day words beginning at offset 5. The low 24 bits represent hourly comfort, bit 0 corresponding to 00:00; upper bits remain unknown. Monday-first ordering is not universally qualified. |

### Configuration comparison with a public AquaAIR history export

The [2021 AquaAIR HST specimen shared by Evariste86](../sources.md#additional-technical-and-historical-references)
contains named configuration fields. The supplied findings report 17 exact matches
with one six-zone AquaAIR USB configuration among 19 consecutive 16-bit words at P22
bytes 9–46, including the four already known temperature limits. The two differing
words are pressure-setting candidates, consistent with distinct installations.
This provides a stronger structural lead than matching an isolated constant.

| P22 offsets (decimal) | HST field names, in order | Candidate meaning |
|---|---|---|
| 17, 19 | `NominalOutletSpeed`, `HighOutletSpeed` | Outlet speed settings |
| 21, 23, 25 | `Debitdefrost`, `DebitKoff`, `EspKoff` | Defrost / K-off airflow and pressure settings |
| 27, 29, 31 | `DebitPlenumLeak`, `DebitMinCompressorON`, `DebitLowNoise` | Airflow settings |
| 33, 35, 37 | `DebitMax`, `DebitNominal`, `EspNominal` | Maximum / nominal airflow and nominal pressure |
| 39, 41 | `DebitInter`, `EspInter` | Intermediate airflow and pressure settings |
| 43, 45 | `OutletOpenTime`, `OutletCloseTime` | Outlet timing settings |
| 47–66, 67–86 | `OutletOpenArea`, `OutletCloseArea` | Two candidate arrays of ten U16LE values, not live damper positions |
| 91–96 | `DiffHigh`, `DiffLow`, `TypeInstallation`, `TypeMachine`, `Outlets`, `CoolingEnable` | Six candidate U8 configuration fields; all match in the two samples |

The P22 word at bytes 39–40 is more plausibly `DebitInter` (raw 200 in both samples) than a
configured Eco setback; see the [earlier setback hypothesis](0x21.md#heating-setback-at-7576).
Retain `unknown_22_39_40` as raw. Exact physical units, array-to-zone assignment
and cross-model applicability remain open. No new read or write mapping is
established by these comparisons alone.

The same HST configuration contains `ProgA`–`ProgD`, each seven U32LE words,
corroborating P23's four-by-seven structure. All 56 words across the HST and USB
configurations have their upper byte zero. This does not resolve weekday order
or independently validate the hourly bit polarity.

Model-specific `0x24` mappings must not be transferred between AIR and AquaAIR
by position alone. Local AIR probe comparisons and community AquaAIR candidates
have different evidence; see the [0x24 audit](0x24.md). Every implemented decoder
requires its expected length and a valid frame.

## Reproduce and contribute evidence

Start read-only on the correct model. Capture from startup with the complete
[developer YAML](../../docs/development.md), DEBUG logging, `developer_mode: true` and
`raw_logging: true`. Preserve packet offsets, lengths, rejection reasons, USB
completion and monotonic/log times. Record equipment, firmware, current page,
IHM readings and any external command. Change one parameter at a time only in a
supervised experiment; a Debug command does not promise a destination or undo itself.
Do not interrupt an unresolved K1 restoration or repeatedly reset to obtain a page.

Reassemble complete RAW RX blocks before interpreting them. Require advertised
length, trailing FE and additive checksum. Preserve rejected/interrupted frames
separately with their original error syndrome, rather than silently repairing them.
Compare actual received reports, not an assumed ACK graph. Use the native fixtures
and tests to reproduce parser/transition behaviour without a PAC.

Before sharing, remove network credentials, names, addresses, source paths and
identifiers. In 0x20 redact bytes 13–19; in 0x21 redact vacation dates 5–12 and
clock 77–80. Recompute a valid frame's checksum after redaction and state what was
changed. For deliberately invalid examples preserve the original sum modulo 256
and identify that transformation. Check photos visually and strip metadata. Unknown
fields can still contain sensitive data: review each new corpus, not only these
known offsets. Keep original raw logs private; see [capture notes](../captures/README.md).

Share protocol research evidence and its limits in [Research & Discovery](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/categories/research-discovery).
Use Issues for reproducible bugs or work accepted by the maintainer, and PRs for
focused changes; see [contributing](../../CONTRIBUTING.md). Firmware writes,
clock/vacation creation, schedule writing, physical vent state, and unknown fields
must not be inferred from a similar value or a successful USB transfer.

For a device without a qualified T.One application mapping, use the independent
[Discovery profile](../../docs/discovery.md) to capture received USB payloads without T.One
framing or application transmission. Uncertain fields may be exposed as neutral raw numeric developer sensors;
semantic hypotheses stay in the byte mapping until independently validated.
