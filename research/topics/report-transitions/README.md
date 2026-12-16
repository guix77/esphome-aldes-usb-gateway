# Aldes USB report transitions: observed behavior and open questions

Share findings and captures in the [report acquisition discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/4).

Current tooling: direct Debug K1 buttons, periodic secondary polling and the
monitoring duration setting used in historical trials below have been removed.
The internal journaled K1 return and the ACK/Pong research buttons remain.

This is a protocol-oriented synthesis for people investigating Aldes USB,
as an implementation-independent reference. It describes observations, not a vendor
specification. Detailed offsets, original context and fixtures remain in the
linked source documents; this page does not replace them.

## AquaAIR continuous monitoring, 15 December 2026

The maintainer-supplied research handoff reports spontaneous returns to `0x21`
during continuous P24 monitoring on two AquaAIR, at the following UTC times:

| Installation | Observed spontaneous P21 returns |
|---|---|
| Aarklendoia | 11:12:11, 11:42:11, 12:12:11, 12:42:11 |
| arreus | 10:28:35, 10:58:35, 11:28:35 |

Each series is spaced by 30 minutes, with a different hourly phase. This supports
an internal periodic mechanism hypothesis, distinct from returns triggered by
setting changes; it does not prove its trigger or guarantee a neutral return on
demand. AIR validation remains pending. These are supplied observations, without
new raw timeline excerpts in the handoff; sources were not retrieved and captures
were not reanalysed for this update.

## Scope and evidence

The initial local hardware observations concern **one T.One AIR, three zones, without
domestic hot water**, in the tested operating states, on 26–27 November 2026.
The dated sections distinguish the later 30 November capture and the maintainer’s
[9 December manual trials](#manual-navigation-on-9-december-2026).
The PAC is the USB host; the attached gateway emulates the expected peripheral.
They do not establish behavior for AquaAIR, other Aldes families, firmware
versions, cooling, or every installation. Some field interpretations build on
Alexandre’s Pico implementation, djtef’s preliminary analysis of tiagfernandes’
USB captures, and RD13’s AquaAIR observations of secondary reports, startup-only
data and page `4A` lockups; see [references](../../sources.md). Early navigation
hypotheses are not validated routes, and AquaAIR findings do not establish AIR behavior.
Later AquaAIR evidence from issue #6 is distinguished below and summarized in the
[existing field record](../../validation/validation.md#aquaair-field-feedback--6-december-2026).

Evidence labels below are deliberately narrower than “proven protocol”:

- **Capture:** bytes and timing in the linked, reconstructed and sometimes
  anonymized software logs. A software log is not an electrical USB trace.
- **Reported:** a hardware observation supplied by the owner, without the
  complete original log available in the repository for independent replay.
- **Candidate:** an interpretation supported by correlations or community
  layouts but not established for every model or condition.
- **Unknown:** no general mechanism is established. Native tests establish
  behavior of an implementation or fixture, not the behavior of the PAC.

The [capture index](../../captures/README.md) explains provenance and anonymization.
In particular, timestamps can be delayed or grouped and the public JSONL is
not a complete TX/RX transaction log. [Hardware validation](../../validation/validation.md)
contains the chronology; [protocol reference](../../reports/README.md) and the report
investigations contain the detailed field layouts.

## Manual startup navigation on 30 November 2026

After a complete electrical restart of the PAC, the owner observed this sequence on
one T.One AIR installation with three zones, using a developer firmware and manual
ACK buttons. Bounded automatic recovery was disabled in the log. This is one
manual observation, not a deterministic route or a validation of automatic recovery.
No setpoint change was necessary or observed in the supplied capture. The log starts
after the restart; it does not record the power-off interval or USB enumeration.

The first logged valid 0x20 repeated roughly every 80 s until manual action.
The following times are logged USB delivery/observation durations after submission;
they are not proofs of when the PAC applied a control:

| Manual control | USB delivery | First observed valid report after submission | Subsequent transition |
|---|---:|---|---|
| ACK 0x20 | 11.482 s | 0x20 at 11.482 s | 0x25 logged immediately afterward |
| ACK 0x25 | 7.314 s | 0x26 at 7.315 s | 0x25 → 0x26 |
| ACK 0x26 | 11.757 s | 0x27 at 11.758 s | 0x26 → 0x27 |
| ACK 0x27 | 0.452 s | 0x28 at 0.452 s | 0x27 → 0x28 |
| ACK 0x28 | 17.148 s | 0x21 at 17.149 s | 0x28 → 0x21 |

Before each of the last four destination reports, the parser recorded an interrupted
64-byte prefix of the preceding report at a packet boundary. The interruption
counter increased from 0 to 4. The captured 0x25, 0x26, 0x27 and 0x28 prefixes
are preserved as incomplete observations, not reconstructed complete frames.
Repeated complete 0x25 and 0x28 reports were also seen at approximately 20-second
intervals. The first valid 0x21 followed ACK 0x28 and the log reported writes
available; that status does not demonstrate a settings transaction.

The [sanitized capture](../../captures/navigation-2026-11-30.json) preserves one complete
RAW frame per report, including our first locally documented complete **151-byte
0x27**, all five manual controls and four interrupted prefixes. It omits network
identifiers and uses relative timestamps. Report 0x20 bytes 13–19 and report
0x21 bytes 5–12 and 77–80 are zeroed, and their checksums recomputed; other frame
bytes, including energy values, remain observations from one pseudonymous
installation. Complete frame length, terminator and checksum were checked. No
calendar period or chronological meaning is inferred for 0x25–0x28.

## Reports and command vocabulary

Lengths below are total frame lengths in the examined layouts. Offsets, units
and model-specific confidence are detailed in the linked references.

| Report | Bytes | Observed or candidate content | Evidence / limits |
|---|---:|---|---|
| `0x20` | 41 | System/board version information, including TOP and BOT candidates. | Local AIR versions were compared with the IHM; many bytes remain unknown. [Audit](../../reports/0x20.md). |
| `0x21` | 90 | Normal operating report: K1–K6 settings and zone temperatures, global air mode, vacation dates, clock; ECS fields where applicable. | Local AIR zone and mode observations; ECS behavior is not validated by that AIR installation. [Audit](../../reports/0x21.md). |
| `0x22` | 112 | Heating/cooling temperature limits and peak/off-peak electricity tariffs. | Tariff changes and limits were reported against independent interfaces on AIR; no USB tariff write established. |
| `0x23` | 119 | Four weekly programs, seven 32-bit day words each; low 24 bits interpreted as hourly slots. | A targeted program-A change was observed; weekday order and remaining interpretations still need independent validation. |
| `0x24` | 87 | Technical monitoring: K1 and operating measurements, including compressor target/actual frequencies on AIR and AquaAIR. | Frequencies have independent IHM validation on AIR and approximately timed AquaAIR IHM corroboration in the [ECS comparison](../../reports/0x24.md#aquaair-ecs-comparison-10-december-2026). TH5, TH6, Th3 and ThoR1 share developer entities on AIR/AquaAIR; AquaAIR Th4, HP temperature and pressure follow the reported six-zone comparisons, without a new hardware validation. Tank/outside corroboration is scoped in the [field record](../../validation/validation.md#aquaair-field-feedback--6-december-2026). [Audit](../../reports/0x24.md). |
| `0x25`, `0x26` | 175 each | Monthly energy/cost blocks and general cumulative totals. | See the authoritative [energy mapping](../energy-history/README.md#complete-usb-field-mapping) and its evidence limits; navigation alone establishes no periods. |
| `0x27`, `0x28` | 151, 127 | Annual energy/cost blocks and a current-month copy. | Period assignments and the unobserved annual rollover are scoped in the [energy mapping](../energy-history/README.md#complete-usb-field-mapping). |
| `0x4A` | 7 in the exact Ping observed | Ping-like message; `0x13` is the tested Pong. | One observed exchange can remain on `0x4A` despite ACK `0x21`; see below. |

A typical PAC-to-device frame starts `FA FD`, with local `0x21` observed as
`FF FD`; byte 2 is total length, the penultimate byte is `FE`, and the sum of
all bytes including checksum is zero modulo 256. Device-to-PAC commands start
`FD FA`. These describe the examined frames; see the [framing reference](../../reports/README.md#framing).

For report number `p` from `0x20` to `0x28`, the eight-byte control commonly
called **ACK p** has bytes `FD FA 08 FF (p+0x20) p FE checksum`. For example,
ACK `0x21` is `FD FA 08 FF 41 21 FE A2`; ACK `0x25` is
`FD FA 08 FF 45 25 FE 9A`. “ACK” is a convenient label: experiments do **not**
establish that these are pure acknowledgements or deterministic page selectors.
USB transfer completion establishes delivery at USB level, not application of
a setting or a particular next report.

## Observed transitions

The arrow label describes the event preceding the next observed report. It is
not a promise that the event alone caused the transition. Different outcomes
in one row are separate observations, not an ordered sequence. Full sources:
[reported navigation](README.md#observations-de-navigation-sur-la-tone-air),
[passive trial](../../validation/validation.md#passive-return-from-report-24--27-november-2026),
[energy capture](../../captures/README.md#0x26--compteurs-cumulés),
[afternoon record](../../validation/validation.md#afternoon-automatic-acquisitions27-november), and
[9 December manual trials](#manual-navigation-on-9-december-2026).

| Starting report and event | Next observed report(s) | Evidence and limitation |
|---|---|---|
| `0x21` + ACK `0x21` | `0x20`, `0x22` or `0x23` | Reported separate trials; no deterministic destination established. |
| `0x21` + ACK `0x20`, `0x22`, `0x23`, `0x24`, `0x26` or `0x28` | `0x21` again | Earlier ACK22/23 trials reported delivered controls with recognized interruptions; the [9 December matrix](#manual-navigation-on-9-december-2026) adds individual delivery timings. These are context-specific observations, not direct routes to the named pages. |
| `0x21` + ACK `0x25` | `0x26` | Captured energy excursion; manually reproduced on 9 December. |
| `0x21` + ACK `0x27` | `0x28` | Reported energy excursion, repeated three consecutive times with ACK28 returning to 21 on 9 December. |
| `0x20` + ACK `0x20` | `0x20` then `0x21` | Reported, and later an analogous long delivery and close `0x20`/`0x21` pair in an afternoon log. |
| `0x22` + ACK `0x22` | `0x23`, `0x24`, or `0x20` | Reported in different contexts; the `0x20` case followed an externally changed tariff. |
| `0x23` + ACK `0x23` | `0x24` or `0x20` | Reported in separate trials. |
| `0x24` + ACK `0x24` | `0x4A` Ping | Reported; the Ping/Pong exchange was not a reliable route out of `0x24`. |
| `0x24` + ACK `0x25` | `0x26` | Reported twice, with return to `0x24` after ACK `0x26`. |
| `0x24` + ACK `0x27` | `0x28` | Reported historically; a 9 December excursion returned to 24 after ACK28. |
| `0x26` + ACK `0x26` | `0x21`, `0x24` or `0x28` | Captured return to 21 from an energy excursion starting there; return to 24 reported after entering from 24. Return to 28 reported on 9 December after intermediate ACKs, and after entry from 28; the usual 21-origin route still worked on retest without intermediate ACKs. |
| `0x26` + other tested ACKs | `0x26` again | [Ordered 9 December matrix](#manual-navigation-on-9-december-2026); USB delivery confirmed in the reported logs only for ACK20 and ACK27. No transition is not evidence that the PAC ignored a command. |
| `0x28` + ACK `0x25` | `0x26` | Reported on 9 December. |
| `0x28` + ACK `0x26` | `0x28` again | Reported on 9 December; delivery timing not supplied. |
| `0x28` + ACK `0x28` | `0x21` or `0x24` | Return to 24 reported historically and on 9 December after entry from 24. Return to 21 reported on 9 December in the 21-origin energy route and after the ordered 26 trials. |
| `0x4A` + Pong `0x13` | `0x24`, or `0x21` when a setting had changed | Reported in different contexts. ACK `0x21` from `0x4A` did not produce `0x21` during a >3-minute trial. |
| `0x24` + effective K1 change | `0x21` | AIR USB trials reported; a Modbus change was also followed by `0x21`. AquaAIR issue #6 adds a logged return, with unresolved delayed setpoint reversion; see below. Not a neutral navigation command. |
| `0x24` + no observed gateway action | `0x21` | Reported spontaneous returns, including after approximately 2 min 20 s and 13 min 40 s. Trigger unknown. |

The latest owner-reported manual weekly-schedule requests produced two partial
excursions, `0x21 → 0x20 → 0x21` and `0x21 → 0x22 → 0x21`, without receiving
`0x23`; normal operation returned in both. The complete raw logs for those
specific requests are not included here. The later bounded retry logic is
covered by software tests and still requires its own hardware qualification.

The AquaAIR v0.3.3 discussion also reports a technical request passing through
`0x22 → 0x21` before eventually reaching `0x24`; see the
[field record](../../validation/validation.md#aquaair-field-feedback--6-december-2026)
for reported timing and evidence limits. That supports following observed pages
rather than assuming an immediate destination, but does not independently
validate the controller's retry sequence or establish a universal delay.

```mermaid
flowchart LR
  R21["0x21 operating"] -->|"ACK 0x21"| R20["0x20 information"]
  R21 -->|"ACK 0x21"| R22["0x22 limits and tariffs"]
  R21 -->|"ACK 0x21"| R23["0x23 schedules"]
  R21 -->|"ACK 0x20, 0x22, 0x23, 0x24, 0x26 or 0x28; contexts vary"| R21
  R20 -->|"ACK 0x20; 0x20 then 0x21"| R21
  R20 -->|"external tariff change; reported"| R22
  R22 -->|"ACK 0x22"| R23
  R22 -->|"ACK 0x22"| R24["0x24 technical"]
  R22 -->|"ACK 0x22; another context"| R20
  R23 -->|"ACK 0x23"| R24
  R23 -->|"ACK 0x23; another context"| R20
  R21 -->|"ACK 0x25"| R26["0x26 energy"]
  R24 -->|"ACK 0x25"| R26
  R26 -->|"ACK 0x26; usual 0x21-origin excursion"| R21
  R26 -->|"ACK 0x26; from 0x24"| R24
  R24 -->|"ACK 0x24"| PING["0x4A Ping"]
  PING -->|"Pong 0x13"| R24
  PING -->|"Pong 0x13; setting changed"| R21
  R24 -->|"ACK 0x27"| R28["0x28"]
  R21 -->|"ACK 0x27; repeated 9 Dec"| R28
  R28 -->|"ACK 0x28; after entry from 0x24"| R24
  R28 -->|"ACK 0x28; 9 Dec contexts"| R21
  R28 -->|"ACK 0x25; reported 9 Dec"| R26
  R28 -->|"ACK 0x26; stayed 0x28, reported 9 Dec"| R28
  R26 -->|"other tested ACKs; stayed 0x26, evidence varies"| R26
  R26 -->|"ACK 0x26; intermediate ACKs or entry from 0x28, 9 Dec"| R28
  R24 -. "spontaneous, trigger unknown" .-> R21
  R24 -. "effective K1 change; reported" .-> R21
```

All arrows summarize observations, not deterministic navigation rules; dashed
arrows do not assert causation. Self-loops mean the same report was observed, not
that the PAC ignored the control. Evidence levels and sequence context remain in
the matrices; the graph is not exhaustive, and an absent arrow is not proof that a
transition cannot occur.

## Manual navigation on 9 December 2026

**Provenance and scope:** the maintainer supplied the following summary of manual
experiments on their T.One AIR. Numeric USB-completion times are attributed to
logs previously analysed in ChatGPT; the original logs and selected RAW excerpts
were not supplied for this documentation update. They have not been independently
rechecked here. No RAW fixture or byte-level capture is reconstructed from this
summary. The developer firmware may have included a local change to manual-ACK
admission conditions; its exact revision was not confirmed during the trials.
These observations do not qualify a specific stock firmware revision or another
installation.

In the tables, **log-derived (reported)** means that the summary attributes USB
delivery and a subsequent valid report to those logs; it is distinct from a
repository capture available for independent replay. **Maintainer observation**
does not independently confirm USB delivery. Durations measure submission to
logged USB completion, not PAC application time or time to the next report.

### From normal report `0x21`

| ACK sent | Subsequent report | USB completion / evidence |
|---|---|---|
| `0x20` | `0x21` | 6,310 ms; log-derived (reported), subsequent report valid. |
| `0x21` | `0x20`, `0x22` or `0x23` | Historical separate observations; destination undetermined, no new delivery timing supplied. |
| `0x22` | `0x21` | 681 ms; log-derived (reported), subsequent report valid. |
| `0x23` | `0x21` | 5,117 ms; log-derived (reported), subsequent report valid. |
| `0x24` | `0x21` | 10,284 ms; log-derived (reported), subsequent report valid. |
| `0x25` | `0x26` | Maintainer reports a reproducible route; no delivery timing supplied for these trials. |
| `0x26` | `0x21` | 16,138 ms; log-derived (reported), subsequent report valid. |
| `0x27` | `0x28` | Maintainer reports a reproducible route; no delivery timing supplied for these trials. |
| `0x28` | `0x21` | 15,375 ms; log-derived (reported), subsequent report valid. |

Two complete manual energy excursions were reported reproducible on this AIR:

- `21 → ACK25 → 26 → ACK26 → 21`, consistent with the earlier captured route.
- `21 → ACK27 → 28 → ACK28 → 21`, confirmed in three consecutive trials on
  9 December according to the maintainer.

Repeated trials on one installation are not independent hardware compatibility
validation, a guarantee of the next destination, or evidence of energy-period
semantics. The ACK21 alternatives are historical outcomes, not a newly established
three-step cycle.

### Ordered controls while `0x26` remained active

Entry was `21 → ACK25 → 26`. The following controls were then sent **successively
in exactly this order**, rather than as independent trials each starting from a
fresh 21-origin excursion:

| Order | ACK sent | Subsequent report | Evidence |
|---:|---|---|---|
| 1 | `0x20` | `0x26` | Log-derived (reported): USB delivery after 19,619 ms, subsequent report valid. |
| 2 | `0x21` | `0x26` | Maintainer observation; USB delivery not independently established here. |
| 3 | `0x22` | `0x26` | Maintainer observation; USB delivery not independently established here. |
| 4 | `0x23` | `0x26` | Maintainer observation; USB delivery not independently established here. |
| 5 | `0x24` | `0x26` | Maintainer observation; USB delivery not independently established here. |
| 6 | `0x25` | `0x26` | No transition reported; delivery not verified. |
| 7 | `0x28` | `0x26` | No transition reported; delivery not verified. |
| 8 | `0x27` | `0x26` | Log-derived (reported): USB delivery after 3,984 ms, subsequent report valid. |
| 9 | `0x26` | `0x28` | Maintainer observation; USB delivery not independently established here. |

The next ACK28 returned the PAC to `0x21`. The usual
`21 → ACK25 → 26 → ACK26 → 21` route was then retested **without intermediate
ACKs** and worked normally. The unusual final `26 → 28` observation therefore
does not establish a defect in the normal periodic energy-acquisition route.

### Other same-day observations and interpretation limits

The maintainer also reported:

- `28 + ACK25 → 26`.
- `28 + ACK26 → 28`.
- `26 + ACK26 → 28`, including after entry into 26 from 28.
- `24 → ACK27 → 28 → ACK28 → 24`.

No USB-delivery timings or independently replayable excerpts were supplied for
these additional observations. Together with the earlier `24 → ACK25 → 26`
trials, they support access to 26 via ACK25 and to 28 via ACK27 from some reports,
including 21 and 24, within the observed contexts. They do not establish that
these controls select those destinations from every report or internal state.

The different outcomes of ACK26, and the reported returns to 21 or 24, are
consistent with an additional internal state or remembered return context.
Neither mechanism is demonstrated. An ACK with no immediate report change might
prepare a later transition, but the ordered controls do not isolate that effect.
ACK21 from 21 may depend on a cycle, an internal event, or another state; random
selection is also unestablished. These remain open questions, not navigation rules.
See [energy-history research](../energy-history/README.md#available-evidence) for
payload interpretations; these trials assign no periods or chronology to energy
blocks and do not validate or change automatic acquisition or recovery behavior.

## Nine-byte candidate — investigation closed, 2 December 2026

On our AIR, one USB-delivered `02 03 04 20 00 01 02 42 A2` per condition
failed to return21: from24 (2,305 ms delivery) remained24; from Ping4A without
Pong (4,321 ms) remained4A; after Pong13 returned24 (2,524 ms) remained24.
Each observation lasted180 s after USB completion without another command.
These are local gateway experiments, separate from official ConnectBox captures
and the earlier Pico/AquaAIR trial. They invalidate the claimed return in those
conditions, not every possible protocol role. See [full evidence, provenance and
archived implementation](../frame-9/README.md). No runtime button remains.

## Cadence and latency

| Observation | Evidence and interpretation |
|---|---|
| `0x24` cadence | Of 57 successive intervals between 58 captured frames, 52 were 19–21 s; median 20.000 s, minimum 19.905 s, maximum 9,830.125 s across gaps. This is a corpus statistic, not a guaranteed period. [Analysis](../../reports/0x24.md). |
| `0x21` cadence | Roughly 20 s in several observed sequences; for example the captured energy return was followed by two further `0x21` reports over about 40 s. This is not a universal bound. [Capture](../../captures/writes-2026-11-27.md#periodic-acquisition). |
| `0x20` cadence | Intervals around 80 s were reported during the midday trial; grouped/delayed logs limit accuracy. [Record](../../validation/validation.md#noon-ihm-session27-november). |
| Slow control delivery | ACK `0x20` delivery after 67.8 s was reported, and another measured software log recorded 78.997 s. These are submission-to-USB-completion times, not proof of PAC processing latency. |
| Energy example | ACK `0x25` submission to USB completion took 9.774 s and the first valid `0x26` followed 20 ms later; ACK `0x26` completion was 7.748 s after submission and valid `0x21` followed 16 ms later. These are log timestamps from one capture, not bus-level guarantees. [Capture](../../captures/README.md#0x26--compteurs-cumulés). |
| Setting readback | Three captured K1/K2/K3 writes produced matching valid `0x21` observations 69, 149 and 139 ms after USB completion. Earlier rejected frames and log ordering matter. [Capture](../../captures/writes-2026-11-27.md#direct-byte-comparison-of-individual-writes). |

The implementation's 90 s local TX drain timeout, 60 s freshness and readback
limits, acquisition budgets and former 5 s ACK spacing are protective **client policies**,
not measured PAC protocol constants. A write can complete on USB yet remain
unconfirmed at application level.

### Navigation ACK timing experiment

**Hypothesis:** the PAC may keep an IN reception
window open just after sending a report. Waiting five seconds before requesting
the next ACK could miss that window and add another roughly 20-second cycle.
The trial below supports immediate navigation; it does not measure the window
duration or establish why the earlier delay cost another cycle.

The experimental implementation removes the global five-second interval for
navigation ACKs `0x20`–`0x28` in automatic recovery, controlled acquisitions and
developer controls. It also removes the technical acquisition's one-second
post-report floor, so an eligible ACK can follow complete validation and decoding
in the same loop. It retains freshness limits, RX/TX serialization, report-based
progression, ownership, deadlines and budgets; Pong keeps its existing cooldown.
The current limits are specified in the
[architecture](../../../docs/architecture.md#acquisition-and-return-to-normal-operation).
No ESPHome/TinyUSB change or USB-boundary assumption is involved.

**Hardware validation, reference T.One AIR, 14 December 2026:** the maintainer's
[selected log](../../captures/usb/native-cdc-immediate-navigation-air-2026-12-14.txt)
shows `21 → ACK25 → 26 → ACK26 → 21` in **68 ms**, from the initial valid `21`
at 09:34:12.331 to the returned valid `21` at 09:34:12.399. The two ACK requests
are 34 ms apart; ACK26 follows the valid `26` diagnostic by 27 ms. The maintainer
reports approximately 20 seconds previously and no interrupted report in this
trial. Energy values are published, writes are available and status is `ready`;
another valid `21` follows about 20 seconds later.

This establishes that this PAC accepts multiple navigation commands within one
communication cycle. The receive-window duration remains unknown. Printed times
and embedded elapsed counters are application logs, not physical USB timing;
full RX bytes were not supplied for independent checksum verification. This
validates the energy route on this AIR, not every navigation path or model.

**Optimized critical-path hardware comparison, reference T.One AIR, feedback
received 14 December 2026:** the maintainer reports the following energy-acquisition
results. An immediate acquisition completes without waiting another roughly
20-second communication cycle.

| Configuration | Immediate before optimization | Immediate after optimization | Complete navigation after optimization |
|---|---|---|---|
| RAW enabled | 1/3 | 3/3 | 65–92 ms |
| RAW disabled | 2/3 | 3/3 | 50–52 ms |
| Total | 3/6 | 6/6 | All six immediate |

After optimization, all twelve ACKs in the six energy acquisitions had a reported
`rx_to_request` of **1 ms**, and no report interruption was observed. This validates
the optimized energy-navigation path on this AIR in these trials, with and without
RAW. The result supports moving routine publications and logging after ACK
submission. The total duration still varies with RAW despite the same reported
RX-to-request delay; that measurement alone does not isolate the remaining costs.

These are maintainer-supplied aggregate observations; no per-trial raw logs,
timestamps or exact flashed revision accompanied this comparison. The earlier
68 ms excerpt above predates this optimization and is not its raw evidence.
`rx_to_request` measures buffered-byte consumption to UART request at millisecond
resolution, not physical USB receipt/delivery or the PAC window duration. Six
successful trials do not establish reliability across installations, endurance,
or other navigation routes/models. Current
[ACK scheduling](../../../docs/architecture.md#acquisition-and-return-to-normal-operation)
retains the existing loop cadence; a cadence change is deferred unless subsequent
hardware results justify a separate experiment.

### Native CDC AIR K1 stability correction — 14 December 2026

The maintainer validates the corrected restoration on the reference T.One AIR
with integrated native CDC DMA after the `0x21 → 0x22 → 0x24` navigation path.
Restoration was triggered after **60.1 seconds of observed K1 stability**, versus
**200 seconds before correction**, and confirmed within the same communication
cycle. These are maintainer-reported observations; no new raw log excerpt or
exact flashed revision accompanied the corrected trial.

In the preceding trial, the temporary 16 → 17 °C change was confirmed at 11:21:15,
restoration requested at 11:24:35 and confirmed at 11:24:55; subsequent `0x21`
reports retained the original setting. Investigation reproduced repeated
stability resets when valid reports spanned several loop iterations. Transport
occupancy was incorrectly treated as loss of observed stability. The correction
preserves the stability window through normal RX fragmentation while retaining
the idle-transport gate before restoration or journal completion.

This validates the corrected nominal AIR path in this trial; it does not qualify
all interruption/fault cases, other installations or the AquaAIR return path
under native CDC. Emission guards, journal durability and no-replay rules remain
specified in the [architecture](../../../docs/architecture.md#acquisition-and-return-to-normal-operation).

## The `0x26` energy excursion

**Capture:** starting on `0x21`, ACK `0x25` was followed by `0x26`; ACK `0x26`
was followed by `0x21`, with the observed setpoints unchanged. A separate
captured periodic cycle included interrupted report prefixes at both transitions
and still received valid `0x26` and `0x21`. The owner has since reported another
successful first energy cycle after flashing; its raw log is not included in
this synthesis. See [raw frame index](../../captures/README.md#0x26--compteurs-cumulés)
and [write/energy capture](../../captures/writes-2026-11-27.md#periodic-acquisition).

**Reported:** entering `0x26` from `0x24` and acknowledging it returned to
`0x24` twice. The apparent dependency on the starting page is *consistent with*
remembered context, but does not identify any internal state machine.

The final `0x26` block beginning at offset 149 was matched to AIR cumulative
energy values and estimated costs. Costs changed retroactively when tariffs
changed, consistent with recalculation of cumulative amounts; they should not
be represented as an independently verified historical bill. Other block periods
and annual evidence are consolidated in [energy history](../energy-history/README.md). [Evidence](../../captures/README.md#0x26--compteurs-cumulés),
[cost observations](../../validation/validation.md#cost-recalculation-after-tariff-change).

## Leaving `0x24` and the K1 experiments

`0x24` can remain active for many cycles. The owner reported that ACK `0x20`,
`0x21`, `0x22`, `0x23`, `0x26` and `0x28` from `0x24` did not change the
active page during those observations. ACK `0x24` led to Ping `0x4A`; an ACK
`0x21` from there did not restore `0x21` during a trial exceeding three minutes,
and Pong returned to `0x24`. Logical reconnect, full USB-stack reset and ESP
restart did not guarantee a return. Rewriting K1 with the same value did not
produce an observed return. An attempted K6 write was delivered over USB but
neither an effective K6 change nor readback was established. These failures
are limited observations, not universal impossibility proofs.
[Detailed trials](README.md#observations-de-navigation-sur-la-tone-air).

**Reported effective changes:** two USB-only K1 changes from `0x24`, 18 →
18.5 °C and 18 → 17.5 °C, were followed by valid `0x21`; restorations to
18 °C were reported confirmed. In each case an invalid mixed `0x24`/`0x21`
frame preceded the valid `0x21`. The full raw logs for these two experiments
are not in the repository. A separate Modbus K1 change was followed by `0x21`
after 13.5 s. Since source interface and context varied, causation and a
portable exit rule remain unproven.

A temporary K1 variation is a **real settings write**, not a harmless page
selection. One possible client strategy is to observe a fresh setting, choose
an admissible ±1 °C variation (current implementation on AIR/AquaAIR), confirm the resulting setting in a new
`0x21`, and restore only if the current setting and mode still match the
expected temporary state. External concurrent changes and uncertain delivery
must not be overwritten or blindly replayed. The repository's durable return
strategy is described in [automatic acquisition](../../../docs/architecture.md#acquisition-and-return-to-normal-operation).
The original trials did not establish its hardware validation; subsequent AIR
and AquaAIR observations have the narrower scope described below. A matching
readback confirms the observed value, not why the report changed or whether the
target will persist.

Spontaneous `0x24 → 0x21` returns were also reported with no effective
setpoint change observed: around 2 min 20 s in one midday sequence and
13 min 40 s in another. They rule out neither an internal notification nor
an unobserved event and do not establish a fixed timeout.

**Reported AquaAIR observation, 14 December 2026:** arreus, six zones,
gateway v0.6.0 and ESPHome 2026.11.3. The supplied analysis of the
[observation log](https://github.com/user-attachments/files/36349619/observation.0x24.log)
records navigation `21 → 20 → 22 → 23 → 24` after disabling DHW, then 74
consecutive P24 reports and a spontaneous return to P21 after 24 min 40 s.
No TX was logged during observation. Setpoints and modes matched between the
last P21 before observation and the first after return; room temperatures,
the reported DHW gauge (100 → 75%), clock and checksum changed. Absence of
external intervention remains unconfirmed. In the 27 November AIR spontaneous
return, only K1/K3 temperatures, clock and checksum changed. Both observations
leave open whether changes in particular fields trigger P21 emission; no trigger
is identified. These are supplied findings; the AquaAIR log was not downloaded
or independently reanalysed for this note.

**Reported AquaAIR follow-up, 15 December 2026:** Aarklendoia confirms v0.6.0
operation on five zones. In trial 1, P24 returned spontaneously to P21 after
19.919 s with no intervening TX; only clock and checksum differed between the
P21 reports before and after. In trial 2, return was requested 14.9 s after P24:
an excursion changed K1, then an interrupted P21 prefix retained the original
setpoint but contained a new K3 temperature, immediately followed by the P21
confirming the temporary target. Restoration succeeded. These are the
maintainer-supplied observations; no raw bytes were supplied for retention or
independent reanalysis. They establish neither a universal timeout nor the
cause of the interrupted frame.

Some excursions can therefore be avoided by waiting for the next valid report
after a requested P24 exit: finish on P21, or use the existing guarded return
on another P24. The controller now uses that event-driven wait within the
existing deadline; a prefix alone never authorizes a K1 transaction. See the
[controller policy](../../../docs/architecture.md#acquisition-and-return-to-normal-operation).

**Reported follow-up, 27 November:** manual acquisition retries, technical
monitoring and the automatic K1 restoration were subsequently validated on
the same installation. During one monitoring session from 17:10:02 to the
automatic exit trigger at 17:20:02, K1/K2/K3 measured temperatures changed
from 19.62/18.50/19.00 °C to 19.25/18.37/17.93 °C without an observed
spontaneous return to `0x21`. The automatic temporary K1 setpoint change
16 → 16.5 °C was followed by its confirmed restoration to 16 °C. These are
owner-reported results; a complete raw capture for this session is not linked.
The exact moment of the PAC's internal temperature updates is unknown, so this
observation neither proves nor disproves an event-triggered navigation rule.
The ten-minute interval is the configured client monitoring duration, not an
inferred PAC timeout. [Controller details](../../../docs/architecture.md#acquisition-and-return-to-normal-operation).

**AquaAIR v0.3.3 follow-up:** issue #6 supplies raw logs of a return from `0x24`
to valid `0x21` after the automatic K1 variation. Navigation succeeded, but the
restored target later reverted despite two matching readbacks. The
[field record](../../validation/validation.md#aquaair-field-feedback--6-december-2026)
separates log evidence, IHM/thermostat observations and unconfirmed explanations;
the bug chronology remains in the linked issue. This adds cross-model evidence
for a return involving a real setting change, not a deterministic neutral exit
or hardware validation of the newer restoration timing and passive watch.
The later [AIR restoration run](../../validation/validation.md#air-k1-restoration--7-december-2026)
qualifies the nominal delayed-restoration path on AIR. The later
[AquaAIR v0.4.0 sample](../../validation/validation.md#aquaair-v040-validation-sample--78-december-2026)
supports that nominal path in AquaAIR readbacks; independent IHM comparisons
and the warning-on-reversion path remain unqualified.

The [AquaAIR overnight sample](../../validation/validation.md#aquaair-overnight-capture--67-december-2026)
adds two normal energy cycles with delayed USB delivery on opposite legs of the
same route. Interrupted P21 or P26 prefixes precede valid destination frames;
they are not themselves valid measurements. The owner-reported hourly counts
and timing distributions are distinguished from the two sample cycles there.

The [December corpus](../../captures/tone-field-evidence-2026-12.json)
preserves complete frames, interrupted prefixes and selected delivery events for
these newer AIR/AquaAIR returns and the overnight energy examples. It distinguishes
RX-log, raw-dump and delivery-message timestamps; see its
[scope and redaction policy](../../captures/README.md#selected-airaquaair-field-evidence-67-december-2026).

### Immediate Pong on a subsequent Ping — negative AIR feedback, 14 December 2026

The maintainer reports a supervised native-CDC AIR trial: after ACK24 and
resynchronization on the first Ping, one Pong was submitted on a subsequent
Ping at printed time **13:03:00**, with `rx_to_request=0 ms`. Ping reports then
continued every approximately ten seconds throughout the 180-second observation;
neither `0x24` nor `0x21` returned. These are owner-reported hardware results,
not an independently replayable capture: no raw excerpt, monotonic timestamp,
exact flashed revision or USB-delivery evidence accompanied this final report.
The zero-millisecond figure concerns consumption-to-request latency at millisecond
resolution, not physical delivery or PAC acceptance.

This negative result closes the immediate single-Pong-on-a-repeated-Ping route
on this AIR under the tested conditions. It does not establish that the PAC
received or ignored the Pong. The temporary trial controller, cooldown exception,
observation exclusions and dedicated tests were removed; ordinary guarded manual
ACK/Pong controls remain. No further timing-only variant is proposed.

## Interrupted and hybrid frames

**Recognized interruption:** captured energy navigation contains an incomplete
`0x21` prefix followed at a USB packet boundary by a complete valid `0x26`,
and later an incomplete `0x26` prefix followed by a valid `0x21`. These are
separate from the invalid-checksum case below. Length, framing and checksum
validation are needed before treating a candidate as a report; arbitrary
header-like payload bytes are not sufficient. [Capture](../../captures/writes-2026-11-27.md#periodic-acquisition),
[framing discussion](../../reports/README.md#framing).

**Mixed-page frames:** the two reported USB K1 exit trials produced rejected
frames containing the first 64 bytes of `0x24` and a portion of `0x21` before
the valid `0x21`. Their complete raw logs are unavailable for independent
replay, so the mechanism is not established.

**Mixed-setting frames:** in three captured K1/K2/K3 writes, the rejected 90-byte
`0x21` contained the old target while its checksum matched the following valid
new-target report; in each pair only the target bytes differed. The repeatable
pattern strongly supports a non-atomic update of the PAC transmit buffer across
64/26-byte USB packets as a **hypothesis**, not an observed internal mechanism.
Do not repair or accept an invalid checksum on that basis. The anonymized
fixtures preserve the original checksum syndromes. [Byte comparisons and
fixtures](../../captures/writes-2026-11-27.md#direct-byte-comparison-of-individual-writes).

## Open research

- What PAC state, pending event or host-side scheduling determines the next
  page after the same ACK? Does an energy excursion remember its entry page?
  In the [9 December trials](#manual-navigation-on-9-december-2026), did intermediate
  controls affect the later ACK26 outcome? Retain the original selected TX/RX and
  USB-completion excerpts and identify the tested firmware revision before treating
  the reported timings as independently reproducible capture evidence.
- Can a mismatched ACK prepare a deferred transition while `0x26` remains
  active? The ordered 9 December series ended on `0x28` after ACK26, unlike
  the usual 21-origin route, but did not isolate any intermediate ACK. No
  observation specifically connects ACK21 with changing the return context;
  selecting it for a neutral-return trial is unsupported. Neither a neutral
  return nor a return-context overwrite is established.
- What triggers spontaneous departure from `0x24`, and when, if ever, is a
  neutral, reliable return available? The same-value, effective-change, passive,
  nine-byte and immediate-Pong trials above should not be repeated without new
  discriminating protocol evidence.
- Are the observed partial/hybrid frames produced by firmware buffer updates,
  USB transfer boundaries, or another mechanism? Compare timestamped raw USB
  bus captures with complete application logs and independent readbacks.
- Identify the remaining `0x20`/`0x21`/`0x24` fields and zone/bouche state.
  Compare controlled IHM, USB and Modbus changes without assuming the buses
  share a layout. Remaining energy questions are maintained in
  [energy history](../energy-history/README.md#open-questions-and-future-evidence).
- Validate weekly day ordering, tariff units and cost behavior across models,
  software versions, heating/cooling and actual tariff changes. Compare AIR
  and AquaAIR probe layouts rather than transferring offsets by name.
- Replicate observed cadences and long IN delivery delays on other hosts and
  installations. Capture submission, USB completion and subsequent valid
  reports separately; avoid inferring application success from USB completion.

For reproducibility, retain model and firmware information, sanitized complete
RX/TX bytes, event timestamps and IHM observations, change one condition at a
time, and record whether each result is a raw capture or an owner report.

### Future experimental approach

A temporary local research firmware could let an AI agent (Codex) explore report
transitions semi-autonomously. This approach is under consideration, **not decided
or implemented**. Its priority would be a neutral, reproducible P24 → P21
transition that could replace the K1 modification/restoration mechanism.

The proposed instrument would provide:

- Navigation commands configurable at runtime through text input, a button and
  an API action usable by Codex, without recompilation or fixed ACK presets.
- Control over command sequences and timing, with RX/TX logs allowing the agent
  to adapt subsequent experiments to observed responses.
- Temporary suspension of automatic navigation and recovery, with explicit
  limits on permitted command families, frequency, trial counts and stop conditions.

The main benefit would be automated exploration of sequences and timings beyond
the manual trials already recorded. The agent would consult the experiment
history to avoid repetitions without new discriminating evidence. Its scope
would remain local research only.


The following observations preserve the original owner-reported navigation record. References to implementation behavior describe that checkpoint; consult the current architecture and developer guides for the current behavior.

<a id="observations-de-navigation-sur-la-tone-air"></a>
## Navigation observations on T.One AIR

Owner reports on one AIR, with incomplete raw logs for several trials:

- ACK21 from 21 led to 20,22 or23; ACK22 from 22 to 23 or24; ACK23 from 23 to 24.
- ACK24 from 24 led to exact Ping4A. Pong13 returned to 24, or21 when a setting
  had changed. 24→ACK24→4A→ACK21 stayed on 4A for >3 min; Pong returned to 24.
- ACK25 from 24 led to 26 twice; ACK26 returned to 21 or24 depending on prior page.
  ACK27 from 24 led to 28; ACK28 from 28 returned24. ACK20/21/22/23/26/28 on 24
  did not leave24 during those observation windows.
- The 21→ACK25→26→ACK26→21 loop was subsequently checked manually and
  automatically without setpoint change. ACK23/22 on 21 separately delivered
  but yielded 21 after recognized interruptions. ACK21 yielded 20; ACK20 delivered
  after 67.8 s then20 immediately21; another ACK21 yielded 23, ACK23 yielded 24.

This does not establish pure acknowledgements or deterministic selectors.
Delivery delay and subsequent application reaction are different intervals.
The [transition synthesis above](#observed-transitions) includes a Mermaid graph.

### Actual changes versus neutral-return experiments

An unchanged-K1 USB rewrite from 24 did not return21. An actual Modbus K1 change
preceded21 by13.5 s; interface and value both changed, so causation was not isolated.
HP tariff22[87–88], LE16 milli-EUR/kWh, changed `0E01`→`0F01` (0.270→0.271)
with the independent tariff change. A tariff change from 20 preceded22 without
ACK20; 22→ACK22→20 was also reported. This is compatible with category-dependent
notifications, not a general navigation rule or a USB tariff-write implementation.

Two actual **USB-only** K1 changes from 24 returned21:

| Request | USB completion | First valid21 | Target |
|---|---|---|---|
| 03:42:36 | 03:42:51.141 | 03:42:51.293 | 18→18.5 °C |
| 03:47:15 | 03:47:31.124 | 03:47:31.273 | 18→17.5 °C |

Both had a rejected hybrid containing the first 64 bytes of 24 and a21 suffix
before the valid21. Restore to 18 was reported confirmed with other targets and
Air mode preserved. These are actual regulation changes, not official navigation.
Complete raw logs are not published for these trials; receipt alone is not readback.

Soft reconnect, full TinyUSB reset and ESP32 restart did not guarantee21.
Historical K6-to 16 from 24 (request03:26:18.750, delivered03:26:31.446) yielded
24 at 03:26:31.452 and03:26:51.443, with no confirmed21/K6 readback. K4–K6 were
reported absent/zero; this neither establishes safe writes to missing zones nor
that the PAC ignores them. Those K6 and unchanged-K1 tools have been removed.

### Manual K1 primitives at the checkpoint

`experimental_k1_plus` / `experimental_k1_minus` now require developer mode **and**
configured active K1, ≤60 s same-generation 21/24 setting and
known active heating/cooling mode from 21 on that generation. Current/requested
values must fit effective mode limits and exact half-degree steps; USB, persistence
and serialization guards apply. Evidence is rechecked immediately before admission.
They send once, have no automatic undo/journal, and need a newer matching21 for
confirmation. The [developer reference](../../../docs/development.md) replaces historical,
now-obsolete descriptions of stale or permission-independent debug writes.

A passive trial received41 report 24 s then21 without gateway TX. First 24→first 21
was13min39.977 s; last 24→21 was20.010 s, targets18.5/18/16 and Heating comfort
unchanged. It contradicts a universal six-minute timeout, not every possible
internal notification hypothesis. Later spontaneous returns occurred after 4 min,
2min20 s and60 s. A ten-minute monitoring session did **not** spontaneously return
despite changed temperatures; see [evidence](../../validation/validation.md#reported-follow-up--manual-acquisitions-and-technical-monitoring).
The journaled automatic K1 return is a different mechanism described in
[acquisition](../../../docs/architecture.md#acquisition-and-return-to-normal-operation).

The 26 final block matched IHM heating3145 kWh /849.15 EUR, cooling119 kWh /32.13 EUR,
total 3264 kWh /881.28 EUR. Byte evidence is in [captures](../../captures/README.md).

## AquaAIR evening navigation, 10 December 2026

Supplied arreus handoff, six-zone AquaAIR v0.4.1; all times here **UTC**.
The [source and input digest](../../captures/README.md#aquaair-ecs-handoff-10-december-2026)
are recorded without reopening the discussion or original log. These are reported
first reports after ACK submission, not deterministic routes or electrical traces.

Initial P24 → P20 at 19:13:00, then P25 at 19:23:40, has no preceding TX visible
in the supplied capture; no trigger is inferred. Initial P20 cadence is 80 s;
P25 cadence is 20 s.

| From | Submitted ACK | First observed report | Delay ms |
|---|---|---|---:|
| 0x25 | 0x21 | 0x20 | 14658 |
| 0x20 | 0x21 | 0x20 | 4874 |
| 0x20 | 0x20 | 0x20 | 5399 |
| 0x25 | 0x21 | 0x25 | 13675 |
| 0x25 | 0x22 | 0x25 | 17180 |
| 0x25 | 0x21 | 0x25 | 8304 |
| 0x25 | 0x23 | 0x25 | 166 |
| 0x25 | 0x24 | 0x25 | 8340 |
| 0x25 | 0x25 | 0x26 | 13973 |
| 0x26 | 0x21 | 0x26 | 16027 |
| 0x26 | 0x27 | 0x26 | 6293 |
| 0x26 | 0x26 | 0x28 | 18197 |
| 0x28 | 0x28 | 0x24 | 18217 |

P28 + ACK28 led to P24 at 19:49:40. Automatic return submitted K1 = 1900
at 19:50:03; USB completion and a new matching P21 followed at 19:50:20.
Restoration to K1 = 2000 at 19:51:40 was immediately confirmed by matching P21;
the 19:52:00 P21 remained 2000. Both stages have reported readback, not just USB
completion. This further supports bounded K1 recovery on this AquaAIR v0.4.1;
it is a real regulation change and restoration, not a neutral return route.
No navigation behavior changes follow. See the [validation scope](../../validation/validation.md#aquaair-ecs-and-navigation-handoff-10-december-2026).
