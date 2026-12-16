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
[0x21](0x21.md), [0x22](0x22.md) and [0x24](0x24.md). The energy block inventory for `0x25`–`0x28`
is in [energy history](../topics/energy-history/README.md); only the final `0x26`
block is used for cumulative energy and cost entities. The linked mapping
documents period assignments, supporting evidence and rollover limits.

| Report | Length | Interpreted fields and limits |
|---|---:|---|
| `0x22` | 112 | Read-only configuration: Installation ID, temperature limits, airflow/pressure settings, outlet slots, tariffs and raw codes. The [dedicated reference](0x22.md) defines all offsets, provenance and unresolved zones. |
| `0x23` | 119 | Four programs of seven little-endian 32-bit day words beginning at offset 5. The low 24 bits represent hourly comfort, bit 0 corresponding to 00:00; upper bits remain unknown. Monday-first ordering is not universally qualified. |

### Configuration comparison with a public AquaAIR history export

The P22 layout and HST comparison are maintained in the [P22 reference](0x22.md#public-hst-comparison).
The HST configuration’s `ProgA`–`ProgD` fields also corroborate P23’s four-by-seven
U32LE structure: the reported 56 HST/USB words have a zero upper byte, without
resolving weekday order or independently validating hourly bit polarity.
The [13 December same-installation comparison](0x22.md#same-installation-stt0-comparison-13-december-2026)
also reports all six AIR P23 payloads at offsets 5–116 equal to Stt0 1163–1274
in both private exports. This corroborates the four-by-seven structure, not
weekday ordering or writable support; actual schedules are withheld.

Model-specific `0x24` mappings must not be transferred between AIR and AquaAIR
by position alone. Local AIR comparisons and supplied AquaAIR IHM/USB comparisons
have different hardware and timing coverage; see the [0x24 audit](0x24.md). Every implemented decoder
requires its expected length and a valid frame.

## Reproduce and contribute evidence

The following method documents how existing observations were established and
how to sanitize logs for a reproducible bug or hardware validation. No new
protocol capture campaign is requested.

Existing T.One captures used the correct model and the complete
[developer YAML](../../docs/development.md), DEBUG logging, `developer_mode: true`
and `raw_logging: true`. Reproduction records distinguish offsets, lengths,
rejection reasons, local TX-buffer progress, monotonic/log times, equipment,
firmware, received page, IHM readings and external commands. A Debug command
does not promise a destination or undo itself.
Do not interrupt an unresolved K1 restoration or repeatedly reset to obtain a page.

Reassemble complete RAW RX blocks before interpreting them. Require advertised
length, trailing FE and additive checksum. Preserve rejected/interrupted frames
separately with their original error syndrome, rather than silently repairing them.
Compare actual received reports, not an assumed ACK graph. Use the native fixtures
and tests to reproduce parser/transition behaviour without a PAC.

Before sharing, remove network credentials, names, addresses, source paths and
identifiers. In 0x20 redact bytes 13–19; in 0x21 redact vacation dates 5–12 and
clock 77–80; in 0x22 redact Installation ID bytes 5–8. Also remove decoded
Installation ID values from exported entity states or log messages. Recompute a valid frame's checksum after redaction and state what was
changed. For deliberately invalid examples preserve the original sum modulo 256
and identify that transformation. Check photos visually and strip metadata. Unknown
fields can still contain sensitive data: review each new corpus, not only these
known offsets. Keep original raw logs private; see [capture notes](../captures/README.md).

Active protocol investigation is closed. Retained capture procedures describe
how the existing evidence was established and how to sanitize bug or hardware
validation logs; they are not an invitation to collect new unknown-field captures.
Use Issues for reproducible bugs or work accepted by the maintainer, and PRs for
focused changes; see [contributing](../../CONTRIBUTING.md). Firmware writes,
clock/vacation creation, schedule writing, physical vent state, and unknown fields
must not be inferred from a similar value or a successful USB transfer.

Uncertain fields retain their neutral raw developer views; semantic hypotheses
remain in the byte maps. Unsupported equipment has no generic exploration profile.
