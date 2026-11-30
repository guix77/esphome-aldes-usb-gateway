# Community hardware validation and USB protocol research

Help is welcome from owners of Aldes equipment connected through an
AldesConnect Box USB port. A useful contribution can be a single **passive**
recording with an independent observation; you do not need to decode USB frames.
The current reference installation is one three-zone T.One AIR without domestic
hot water (DHW). Results from it do not establish behavior on other installations.
The tables below distinguish confirmed observations from candidates.

**Choose a test:** P1 is most useful to current development, P2 extends coverage,
and P3 is exploratory. Easy means observation only; moderate means a controlled
change using the normal interface; advanced means USB capture/navigation or access
to a suitable independent measurement. Do not change a setting solely for a test
unless you understand its effect and can restore it. Programs, vacations and
thermostat changes can affect occupants. Stop if the device behaves unexpectedly.
The experimental K1 ±0.5 °C buttons require fresh evidence
and effective limits. Leave all navigation/write tools unused during passive tests;
also disable energy polling explicitly when a no-TX capture is required.

Before connecting or testing, see [hardware validation](../../docs/hardware-validation.md).
Offsets below are zero-based within complete frames, including the header.
Detailed evidence, protocol limitations and already attempted sequences are in
[protocol.md](../../docs/protocol.md), the [report 0x21 audit](../protocol/report21-protocol-analysis.md),
the [report 0x24 audit](../protocol/report24-protocol-analysis.md), and
[capture notes](../captures/README.md). Do not infer a successful setting change
from USB delivery alone: record an independent observation and valid readback.

## Decoded fields: what needs validation

| Priority / difficulty | Equipment and current evidence | Hypothesis and proposed validation | Useful evidence |
|---|---|---|---|
| **P1 / moderate** | **AquaAIR with DHW and Air.** `0x21` byte 83 is always `02` on our AIR while its independent Modbus sensor says Air; no routing transition was observed. | Candidate `unknown_sensor_83` may reflect the routing/state described by the old Modbus gateway and TOUG. Observe normal DHW production and heating, preferably including transition and standby. Do not assume the USB and Modbus registers are identical. | Valid raw `0x21` before/during/after, independently observed routing or IHM state, times and firmware; report unchanged bytes as well. |
| **P2 / easy–advanced** | **T.One AIR; AquaAIR for cross-model comparison.** `0x24` bytes 39–40 /10 are now corroborated by IHM at off and two active operating points: 0, about 290 and 293 rpm (USB 293.7). | Extend the actual indoor-fan rpm mapping to more natural speeds and other models. TOUG register 61 (`0x003D`, /10) is a possible independent reference only on the appropriate interface. The existing HA USB sensor reads these same bytes and is not independent Modbus evidence. | Valid `0x24`, IHM actual and target rpm, timestamps, units, polling delays and source of each HA entity. |
| **P2 / easy–advanced** | **T.One AIR.** Th5 51–52, Th6 53–54, Th3 59–60 and ThoR1 67–68 are confirmed against the IHM at noon; see [audit](../protocol/report24-protocol-analysis.md). | Extend validation across AIR units and operating conditions; AquaAIR remains unvalidated. | Timestamped full reports and labeled IHM readings. |
| **P1 / moderate** | **T.One AIR or AquaAIR with heating programs A/B.** `0x21` bytes 75–76 /100 yielded 0 in Comfort and 2 in Eco on one AIR, about one publication cycle after transitions. | Candidate active temperature setback may vary in scheduled modes. Observe normal Comfort/Eco transitions and, if configurable and appropriate, a third setback value. Record configured and actual setpoints separately. | Consecutive valid `0x21` before/after each transition, actual mode/program, IHM setback and setpoints, wall-clock times. Confirm the scale; do not infer the field from the mode alone. |
| **P2 / moderate** | **A device with peak/off-peak tariffs.** `0x22` bytes 87–88 /1000 were confirmed for peak tariff by a 0.270→0.271 change; bytes 89–90 read 0.207, later corroborated by an owner-reported 0.207→0.208 change; full raw replay not available. | When an off-peak tariff change is genuinely appropriate, compare one controlled change and verified restoration. Do not assume an unknown USB write command. | Valid `0x22` before/change/after restoration, independently read tariffs, time and method; note any cost-display effect. |
| **P1 / moderate** | **T.One with installed K4–K6.** K1–K3 settings were validated locally; K5/K6 operation has been reported by the upstream community on another installation. Physical temperature identity and all variants remain to be checked. | Compare each installed zone's setpoint and measured temperature with IHM/thermostat; if a change is desired, change one zone, verify the others, and restore it. | Zone-to-physical-room mapping without personal names, complete valid `0x21` before/after, IHM and thermostat readings, versions and timings. |
| **P1 / moderate** | **T.One with an installed zone.** Individual OFF and restore via USB were confirmed locally on K1 in heating, including Modbus feedback and a software restart. Cooling, other zones and power loss remain untested. | When an owner already intends to turn a zone off and back on, compare its thermostat and Modbus/IHM with USB readback and the stored setpoint; verify the global mode and other zones. Do not force a test merely to trigger a mode change. | Full valid before/after `0x21`, command and delivery/readback timing, independent zone and global-mode observations, selected temperature and restart type. |
| **P1 / easy–moderate** | **AquaAIR with DHW.** DHW gauge/modes and technical fields have community mappings but no local AquaAIR hardware validation. | Compare normal DHW production, tank readings, modes and gauge against independent IHM values; capture transitions only when they occur naturally or are deliberately requested by the owner. | Valid `0x21`/`0x24`, model and connected probes, IHM readings, time, mode and gauge. Distinguish missing probes from genuine temperatures. |
| **P2 / moderate** | **T.One with weekly programs A–D.** `0x23` holds four groups of seven daily words, with hourly Comfort bits according to community observations; exact day alignment needs confirmation. | Compare IHM schedules against all four raw programs. If convenient, make one identifiable change on one known day and hour, observe it, then restore and verify it. | Raw valid `0x23` before/after, labeled program/day/hour and actual calendar day; preserve all 32 bits, including unknown upper bits. |
| **P2 / moderate** | **Devices using vacation dates and a Device clock.** FAT-like `0x21` dates/clock have community corroboration; actual timezone and behavior across variants are not fully established. | When a vacation is genuinely planned, capture the programmed dates and compare against IHM. Compare Device clock with local civil time, UTC offset and DST. Test clearing only when the owner intends to cancel. | Valid `0x21`, displayed dates and times, timezone/offset/DST and observation time; redact private travel dates before public sharing. Do not assume USB date or clock writing is known. |

## Unknown fields and physical states

| Priority / difficulty | Equipment and current evidence | Hypothesis and proposed validation | Useful evidence |
|---|---|---|---|
| **P1 / easy–advanced** | **T.One AIR and AquaAIR with different versions and zone counts.** On one three-zone AIR, `0x20` bytes 5–6 match the independently reported Modbus software version; 26–27 equal 3 but their meaning is unknown. Community reports identify TOP/BOT candidates, not a complete independently comparable frame. | Compare bytes 5–12 with displayed TOP/BOT/IHM and independent Modbus versions, and compare the whole 25–31 region across different zone counts, models and DHW options. Observe any naturally occurring first-start `FF` values without deliberately restarting equipment. See the [0x20 audit](../protocol/report20-protocol-analysis.md). | Checksum-valid `0x20` before/after initialization, exact model and version formats, number of configured thermostats and physical dampers, DHW/options, timestamped IHM/Modbus references. Redact 13–19 and any other identifiers; state whether checksums were recalculated. Do not publish the IHM ID or original checksum alongside redacted bytes. |
| **P1 / easy** | **T.One with independently observable dampers.** `0x21` offset 86 was `09` in earlier captures and `0A` in a later session; `0A` persisted with zero and two dampers open. | A direct damper mask is contradicted for those configurations. Record natural individual openings/closings and independent states to test other encodings or state/session correlations. | Complete `0x21` and independently timestamped damper states; include firmware and session/reconnect events. |
| **P2 / easy–advanced** | **AIR and AquaAIR, preferably with different installed options.** `0x21` blocks 25–52, 65–72, 74, 76 and 84–85/87 were constant on the reference AIR; constant does not mean reserved. | Compare normal operation and optional features; correlate one independently observed change at a time. The known candidate at 75–76 needs the separate Eco test above. | Complete checksum-valid `0x21` with settings, modes, probe/zone configuration, versions and timestamps; describe what did **not** change too. |
| **P1 / advanced** | **Any T.One with physical damper observations or independent GPIO/Modbus data.** No reliable per-damper USB mapping is known. | Compare combinations including all closed and individual/paired openings, without equating setpoints or heat demand to physical position. `0x24` 25–26 is not a direct count or mask in tested combinations. | Synchronized complete reports and physical/GPIO observations; identify debounce/polling delays. The reference old gateway measures its damper signals via GPIO, not directly as Modbus registers. |
| **P1 / advanced** | **AIR/AquaAIR with IHM technical readouts.** `0x24` 37–38 does not directly equal IHM fan target (275 vs 290, then 282 vs 290). Fields 69–76 are strongly related but lack a validated physical meaning; 75–76 does not track compressor outlet on AIR. | Compare natural changes in actual/target fan speed, airflow, static pressure, compressor outlet, current and EEV1. Seek independent variation to distinguish correlated fields. No additional numeric sensor is justified by a single equality. | Contemporaneous full `0x24`, separately labeled IHM targets/measurements, units, polling intervals and multiple operating points. Include failed matches and unchanged fields. |
| **P2 / advanced** | **AIR and AquaAIR with known probes/options.** 47/49/57/65 contain `60 F0` (signed −4000) in all 70 local complete frames. 61/63 take three coupled values satisfying `S16LE(61) = 23 × S16LE(63) + 1226`. | Compare probe-equipped variants and naturally varying data to distinguish absent-probe markers from actual measurements and related representations. Do not interpret 61/63 as physical negative temperatures or add a universal −40 filter to unknown fields. | Model/options, probe presence, complete valid frames and independent IHM readings. For linked fields, retain all bytes and test both grouped and separate encodings. |
| **P2 / easy–advanced** | **T.One with IHM duration/defrost readouts.** Compressor ON/OFF time, defrost, protection and outdoor-unit fault are not mapped in `0x24`. Numerous zero fields do not identify any one of them. | Observe natural start/stop or defrost and record the displayed duration format and units. Do not provoke a protection or fault for validation. | Timestamped IHM sequence, complete reports, exact state encoding and duration units, before/during/after a natural transition. |
| **P3 / advanced** | **Any variant exposing `0x20`, `0x22`, `0x25`, `0x27` or `0x28`.** Fields and historical-period interpretations remain incomplete. | Compare known IHM settings, versions and energy data with passive or already validated captures; investigate one change at a time. | Full frames, checksums, source report, IHM values, timing and provenance; see [protocol layouts](../../docs/protocol.md). |

## Local 0x24 findings and Home Assistant evidence limits

The [0x24 audit](../protocol/report24-protocol-analysis.md) covers 58 complete reports
from 26 November 2026 and 12 reports on 27 November, including the 09:29 reference. It includes
an exhaustive byte map and an inventory of all **14** entities accessible for
the old `esphome-aldes-tone` device, including software version and IHM ID
(the ID value is redacted). Only its main temperature sensor has numeric
statistics; no technical fan, refrigerant-probe, compressor or airflow sensors
are exposed by that old device. Its damper inputs are GPIO signals in the
reference design, and climate helpers may combine existing entities or external
room sensors. Do not count derived climates or the USB gateway's own HA sensors
as additional Modbus measurements.

The current MCP history tool returns numeric statistics in periods of at least
five minutes, not raw state changes or binary history. A response saying no
statistics exist does not mean Home Assistant Recorder has no history. Current
states and `last_changed`/`last_updated`/`last_reported` cannot reconstruct past
states or establish acquisition times. The USB gateway retains secondary values
at the historical snapshot stage, so flat statistics can contain old observations.
Current live report 24 measurements invalidate immediately on exit or staleness;
cumulative energy/configuration has a different retention policy. The
[snapshot](../captures/report24-home-assistant-snapshot.json) and
[statistics](../captures/report24-home-assistant-statistics.csv) preserve the
accessible evidence and its timestamps. No Modbus gateway changes were made.

Bytes **83–84** no longer need a dedicated experiment to establish whether they
are another full compressor-frequency measurement: in all 70 complete frames,
83 equals byte 43 and 84 is zero. Thirty frames exceed 255 at 43–44 and
demonstrate the loss of the high byte; partial user readings also show 542
becoming 30. Treat this as a low-byte copy/modulo-256 relationship with unknown
internal purpose, not a second frequency sensor. Generalization to other
equipment can accompany normal passive captures.

TOUG documents additional technical registers on the **remote-control bus**;
the audit lists them as future independent-reference leads. Their addresses
must not be copied into the user Modbus gateway: the address spaces differ.
No polling additions, register writes or test modes are requested by this audit.

## Hardware compatibility

| Priority / difficulty | Equipment and current evidence | Hypothesis and proposed validation | Useful evidence |
|---|---|---|---|
| **P1 / easy–advanced** | **Other T.One AIR hardware/PAC firmware versions.** Reference results cover one installation, not the full product family. | Check enumeration, passive reports, zones and observed readings; compare behavior only within the same version and configuration. | Exact model, TOP/BOTTOM and other firmware versions, USB descriptors if safely captured, valid reports, connected zones and discrepancies. |
| **P1 / advanced** | **T.One AquaAIR.** Some layouts come from community reports; our AIR cannot validate DHW. | Verify passive reports and DHW/routing observations first, then any owner-initiated changes with independent readback. | Equipment and firmware versions, model-specific `0x21`/`0x24` captures and independent IHM observations. |
| **P2 / advanced** | **Other Aldes equipment advertised for ConnectBox USB**, such as compatible T.Flow or InspirAIR variants. Product-level ConnectBox support does not establish protocol or gateway compatibility. | Start with identification and passive capture; do not transmit T.One commands or assume endpoint roles or report layouts apply. | Exact product/reference, firmware, USB descriptors/roles, passive raw traffic and connection outcome; redact identifiers. |

## USB report navigation

| Priority / difficulty | Equipment and current evidence | Hypothesis and proposed validation | Useful evidence |
|---|---|---|---|
| **P1 / advanced** | **T.One systems able to observe `0x24`.** Two real K1 setpoint changes via USB returned to `0x21` on the reference AIR; a spontaneous return also occurred after about 13 min 40 s. ACKs and USB resets were not reliable. | Find a reproducible, non-intrusive return that does not change thermal settings. The setpoint change is an experimental workaround, not an official navigation command. Review [previous trials](../../docs/protocol.md#observations-de-navigation-sur-la-tone-air) before designing a new one. | Continuous timestamped TX/RX including the starting page, delivery and every valid/rejected/interrupted frame, independently observed settings, duration and outcome. A negative result needs a defined observation window. |
| **P1 / advanced** | **Multiple T.One installations.** Automatic `0x21 → 0x26 → 0x21` energy cycles were validated locally; guarded AIR K1 return has owner-reported confirmation, while a neutral deterministic `0x24` exit remains unknown. | Compare documented, already validated secondary-report sequences across versions, always following reports actually received. Record starting and final state, without assuming the next page. | Full timeline and raw TX/RX, initial/final report and settings, equipment/version, timeouts, interruptions and any recovery. Distinguish submission, USB delivery and readback. |

## How to submit a useful result

1. Open an issue in the project repository, or contribute to an existing
   relevant discussion. State the test row, result and whether it is repeatable.
2. Identify the exact equipment and model/reference, PAC TOP/BOTTOM and other
   available firmware versions, gateway board/firmware, and installed zone and
   probe/DHW configuration. Do not include personal room names unless necessary.
3. Give a timestamped sequence with timezone: starting report and settings,
   each action and its source (IHM, thermostat, Modbus or USB), independent IHM/
   physical observations, expected result, actual result and restoration.
   Include failed, inconclusive and unchanged observations.
4. Attach complete raw USB RX **and**, when relevant, TX logs including frame
   boundaries, checksums and errors, before/during/after the observation. Note
   logging gaps, polling delays and whether a reading is independent or derived
   from USB. Passive captures are welcome when no change was made.
5. Before posting, remove credentials, Wi-Fi/network identifiers, serial or
   device identifiers, personal room names and sensitive dates. Device clock and
   vacation dates may be private. Do not silently change frame bytes: document
   redactions and whether checksums were recomputed, and distinguish original
   checksum failures from anonymization. Ask maintainers how to share privately
   if sanitizing would destroy the evidence.

Use an appropriate existing issue or the repository's issue tracker; do not post
credentials or private captures publicly. An incomplete but clearly labeled
record is more useful than an invented value or an assumed causal explanation.
