# Research

This directory contains protocol analyses, detailed mappings, captures,
experiments, evidence, hypotheses and completed investigations.

Active protocol research is closed as of 16 December 2026. USB initialization,
report transitions, individual outlet states, energy histories and unknown-field
investigations retain their results and unresolved limits; no further capture
campaign is requested. Stabilization work is listed in [TODO](../TODO.md).
T.Flow and InspirAIR hardware validation remains open within their documented scope.
[docs/](../docs/README.md) describes the project's current installation, use,
configuration, operation and development.

A finding belongs in general documentation when it helps someone use, understand
or develop the current project; validation alone does not determine its location.
Detailed evidence and research can remain here, with a concise explanation and a
link from general documentation where useful. Distinguish an independently checked
observation from an owner's or community report, an interpretation and an untested
hypothesis. Do not treat repeated copies of one capture as independent evidence.

## Topics

- [Hardware UART through MCP2221 / TOUG](topics/uart-mcp2221/README.md): AquaAIR reception reported on two TOUG boards, no confirmed writes, suspected USB behavioral incompatibility and bridge configuration limits.

- [Individual outlet states](topics/outlet-states/README.md): consolidated TOUG/HST and USB evidence, mapping limits; investigation closed without a reliable USB mapping.
- [T.Flow](topics/tflow/README.md): telemetry and commands, sources, fixtures and hardware qualification limits.
- [Clock writing](topics/clock-write/README.md): three failed AIR USB writes, including the post-IHM-initialization retry; TX/RX evidence, logs and archived patches.
- [Energy history](topics/energy-history/README.md): block periods, HST/IHM comparisons and residual uncertainties.
- [Report transitions](topics/report-transitions/README.md): ACKs, transitions and report interruptions.
- [USB enumeration](topics/usb-enumeration/README.md): host startup, experiments and recovery findings.

- [Nine-byte frame](topics/frame-9/README.md): three negative AIR trials, sanitized evidence and archived patch.

- [Vacation writing](topics/vacation-write/README.md): AIR readback validation and atomic date programming.

## Reports

The [protocol research guide](reports/README.md) explains framing, settings,
reports 0x22/0x23, evidence and capture methods. Byte-by-byte audits are indexed
by report:

- [0x20 — system information](reports/0x20.md)
- [0x21 — operating settings and measurements](reports/0x21.md)
- [0x22 — configuration, limits and tariffs](reports/0x22.md)
- [0x24 — technical monitoring](reports/0x24.md)

## Shared evidence and validation

- [Anonymized captures](captures/README.md): shared data and provenance.
- [Validation record](validation/validation.md): software checks and hardware observations, including their scope and provenance.
- [Community validation](validation/community-validation.md): detailed observations to compare, organized by equipment.
- [Sources and pinned revisions](sources.md): community evidence, dependencies and attribution.

A shared capture is stored once and linked from the relevant topics and report
audits. Research-only tools and extracts specific to one topic stay in that topic.
Private originals stay under ignored `captures/`, never under this public directory.

See [contributing](../CONTRIBUTING.md) for stabilization work and hardware validation.
