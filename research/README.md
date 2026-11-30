# Research

Hypotheses, investigations, negative results, sanitized captures and research-only
code belong here. [docs/](../docs/README.md) describes supported installation,
configuration, established behaviour and known limits. Validated findings can be
promoted there with a link to their research evidence.

## Topics

- [Clock writing](topics/clock-write/README.md): failed USB writes and a reproducible research patch.
- [Energy history](topics/energy-history/README.md): block periods, IHM comparisons and open questions.
- [Report transitions](topics/report-transitions/README.md): ACKs, transitions and report interruptions.
- [USB enumeration](topics/usb-enumeration/README.md): host startup, experiments and recovery findings.

## Reports

The [protocol research guide](reports/README.md) explains evidence and capture
methods. Byte-by-byte audits are indexed by report:

- [0x20 — system information](reports/0x20.md)
- [0x21 — operating settings and measurements](reports/0x21.md)
- [0x24 — technical monitoring](reports/0x24.md)

## Shared evidence and validation

- [Anonymized captures](captures/README.md): shared data and provenance.
- [Validation record](validation/validation.md) and [community validation](validation/community-validation.md): historical hardware evidence and open questions.

A shared capture is stored once and linked from the relevant topics and report
audits. Research-only tools and extracts specific to one topic stay in that topic.
Private originals stay under ignored `captures/`, never under this public directory.
