# T.One USB protocol analysis

This is an independent protocol reference as well as an implementation guide.
It describes observed **T.One** exchanges; it does not establish compatibility
with other equipment using the Connect Box brand.

## Reading order and evidence

1. [Architecture](../../docs/architecture.md): PAC host, emulated USB device, descriptors and task ownership.
2. [Protocol reference](../../docs/protocol.md): framing/checksum, report layouts and masked commands.
3. [Navigation findings](usb-navigation-findings.md): observed transitions, non-deterministic destinations,
   interrupted/hybrid reports, USB receipt versus application confirmation, and failed experiments.
4. Detailed byte audits: [0x20](report20-protocol-analysis.md),
   [0x21](report21-protocol-analysis.md), [0x24](report24-protocol-analysis.md).
5. [Acquisition and durable K1 return](../../docs/automatic-acquisition.md),
   [data lifetime](../../docs/data-policy.md), [USB investigation](../usb/usb-diagnostics.md).
6. [Anonymized captures](../captures/README.md), [hardware evidence](../validation/validation.md),
   [community sources and licenses](../../docs/references.md).

A **confirmed observation** is supported by the named capture or controlled check.
A **reported observation** records the owner's or community's account without a
complete independently replayable trace. **Likely interpretations** have matching
values/trends but incomplete discrimination; **hypotheses** remain unproven.
Constants, zeros and equality in one installation are not reserved fields,
capability indicators or model detection. Public anonymized duplicates and test
fixtures are not extra independent observations.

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

Provide both the evidence and its limits in a focused issue/PR. Firmware writes,
clock/vacation creation, schedule writing, physical vent state, and unknown fields
must not be inferred from a similar value or a successful USB transfer.

For a device without a qualified T.One application mapping, use the independent
[Discovery profile](../../docs/discovery.md) to capture received USB payloads without T.One
framing or application transmission. Uncertain fields may be exposed as neutral raw numeric developer sensors;
semantic hypotheses stay in the byte mapping until independently validated.
