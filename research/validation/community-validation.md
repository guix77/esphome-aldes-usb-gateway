# Community hardware validation

Own an Aldes device? Install the appropriate profile below, then choose the
features, behaviors or data you can compare on your equipment. A contribution
may cover just one observation; there is no requirement to complete every item.
Hardware validation and compatibility exploration are distinguished below.
The reference installation is one three-zone **T.One AIR without DHW**. Results
from another gateway or this AIR do not validate this firmware on other models.

- [T.One AIR](#tone-air)
- [T.One AquaAIR](#tone-aquaair)
- [Shared T.One observations](#shared-tone-observations)
- [T.Flow Hygro+ and Nano](#tflow-hygro-and-nano)
- [InspirAIR Top and Side](#inspirair-top-and-side)
- [Other Aldes equipment](#other-aldes-equipment)
- [Sharing a result](#how-to-share-a-useful-result)

## Before observing

Check [USB connections and power](../../docs/troubleshooting.md#usb-connections-and-power)
and follow the relevant [installation guide](../../docs/installation.md).
Verify the actual hardware interface before connecting; a ConnectBox product
listing alone does not establish USB electrical roles or protocol compatibility.
Prefer passive observations and natural transitions. Do not change settings
solely for a comparison unless you understand the effect and can restore and
verify the original state. Programs, vacations and thermostat changes affect
occupants. Stop if the device behaves unexpectedly; do not provoke faults,
protections or defrost.

Leave navigation/write tools unused during passive observations; explicitly
disable energy polling when a no-TX capture is required. Experimental K1
±1 °C return operations require fresh evidence, effective limits and verified
restoration; they are not neutral navigation. USB delivery alone does not prove
a setting was applied: compare valid readback and an independent observation.

Offsets below are zero-based in complete frames, including the header. See
[protocol analysis](../reports/README.md), [0x21](../reports/0x21.md),
[0x24](../reports/0x24.md) and [capture provenance](../captures/README.md).
The [validation record](validation.md) describes completed checks; the
[roadmap](../../TODO.md#open-protocol-research) and [topics](../README.md#topics)
cover fundamental research, hypotheses and previous experiments.

## T.One AIR

Share installation feedback in the [T.One AIR and AquaAIR discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/1).

Use the **T.One AIR** profile with the installed thermostat count; see
[installation](../../docs/installation.md). Cooling, scheduled modes, additional
hardware/software versions and physical measurements need broader coverage.

| Current evidence | Observation to compare | Useful evidence |
|---|---|---|
| **Other T.One AIR hardware/PAC firmware versions.** Reference results cover one installation, not the full product family. | Check enumeration, passive reports, zones and observed readings; compare behavior only within the same version and configuration. | Exact model, TOP/BOTTOM and other firmware versions, USB descriptors if safely captured, valid reports, connected zones and discrepancies. |

Compare cooling and scheduled-mode behavior against IHM/thermostat readings:
global mode, each zone's selected and measured temperature, individual OFF and
restoration, Comfort/Eco transitions and unchanged neighboring zones. Observe
normal operation or changes already intended by the owner; record actual mode,
TOP/BOTTOM/IHM versions, timings, discrepancies and final restored settings.

On equipped installations compare **K7–K9 and the tenth candidate slot** with
independent zone observations, retaining raw `0x21` words **25–32 and 65–72**.
These are candidates, not supported extra zone controls. See the
[0x21 mapping](../reports/0x21.md). For probes, physical dampers and unknown
fields, use the [shared observations](#shared-tone-observations).

## T.One AquaAIR

Share installation feedback in the [T.One AIR and AquaAIR discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/1).

Use the **T.One AquaAIR** profile with the installed thermostat
count. See the [five-zone field record](validation.md#aquaair-field-feedback--6-december-2026)
and [six-zone contributions](validation.md#aquaair-ecs-and-navigation-handoff-10-december-2026)
for the limits of current coverage. Begin with passive reports and independent comparisons.
For developer acquisitions, compare requested reports, temporary K1 change and
restoration on the thermostat, unchanged other zones and final stable `0x21`.
Treat successful report navigation separately from lasting K1 restoration. The
[v0.4.0 sample](validation.md#aquaair-v040-validation-sample--78-december-2026)
supports nominal delayed restoration in raw readbacks on this installation;
independent thermostat/IHM comparisons and warning-on-reversion remain open. Extend
the observations through both the pre-restoration hold and the 60-second passive
watch; compare later K1 readings with the thermostat and IHM override icon. See
the field record for the known limitation and issue #6 for its investigation.
The maintainer confirms the two v0.4.0 fixes are validated; see the
[record and evidence limits](validation.md#p21-energy-display-retention-validated-behavior-and-capture-scope).
Extend display-retention coverage to other equipment and expiry/fault scenarios,
with source age, cycle duration, RX/TX and HA availability. The [overnight evidence](validation.md#aquaair-overnight-capture--67-december-2026)
records the older sensor gaps and unchanged 83/86 during a reported recharge;
independent valve-state comparisons are still needed to identify these bytes.

| Current evidence | Observation to compare | Useful evidence |
|---|---|---|
| **AquaAIR: priority individual-channel comparison.** The available P24 captures still lack an independently observed K2-only state, despite K2-only P21 in the synchronized HST comparison. | Capture **K2 alone first**, then the other stable combinations in the [outlet-state plan](../topics/outlet-states/README.md#next-discriminating-observation), using normal thermostat controls and observed activity. | Complete P24, independently timestamped logical-channel readings where available, physical observations kept distinct, installed outlet inventory and operating context; disclose polling/debounce delays. Existing TOUG register 5029 readings are useful without adding a bus master or changing wiring. |
| **AquaAIR with DHW and Air.** The [synchronized HST comparison](../reports/0x21.md#synchronized-aquaair-usbhst-comparison-612-december-2026) finds byte 83 still `02` with `GetPipe=1` and `DhwProd=1`, further weakening a direct routing label. | Seek discriminating natural transitions, standby and other installations/options to identify alternative encodings. Keep HST operating flags distinct from independently observed valve position. | Valid raw `0x21` before/during/after, independent operating/routing or IHM state, timestamps, sampling delays and firmware; include unchanged bytes. |
| **AquaAIR with DHW.** See the [field record](validation.md#aquaair-field-feedback--6-december-2026) for DHW mode/gauge coverage and three IHM-corroborated `0x24` temperatures. | Extend tank/outside temperature comparisons across operating points and validate other technical fields. Compare normal DHW production, modes and gauge; capture transitions only when they occur naturally or are deliberately requested by the owner. | Valid `0x21`/`0x24`, model and connected probes, IHM readings, time, mode and gauge. Distinguish missing probes from genuine temperatures. |
| **AquaAIR ECS gauge.** The [five-level hypothesis](../reports/0x21.md#synchronized-gauge-comparison-and-led-level-hypothesis) links raw codes to HST bins and the documented LED levels; USB/LED equivalence remains unconfirmed. | Observe 24 ↔ 25 with blinking versus steady lower-quarter light, then other natural level changes; independently qualify `DhwV40` units/scale. | Timestamped complete P21, HST samples and LED observations, including blinking state and sampling delays; do not infer an exact percentage from the raw code. |

Also compare K4–K6 and the K7–K9/tenth-slot candidates described for AIR, plus
cooling and scheduled modes where fitted. Check model-specific energy totals and
costs against the IHM, including the separation of air heating and DHW production.
Record model/options, units, periods, tariffs and timestamps rather than assuming
the AIR energy interpretation applies. Technical probes may be absent or differ;
report both known and unknown fields and unchanged values during natural
heating/DHW/standby transitions. The detailed common checks below apply only
where the equipment actually exposes the relevant feature.

## Shared T.One observations

AIR and AquaAIR owners can choose applicable observations below, including zones,
programs, vacations, firmware versions, sensors, physical states and energy data.
The evidence column states which results were obtained on AIR; it is not a
universal mapping. Compare an IHM, physical observation or independently sourced
measurement, rather than a second entity derived from the same USB bytes.

### Raw candidate comparisons

The [developer candidate catalogue](../../docs/entities.md#raw-report-candidates)
lists the available neutral views. For cross-installation comparisons, include
model, TOP/BOTTOM/IHM versions, installed zones/options and complete frames from
the same report. For P24 candidates, compare independently identified actual and
target values at stopped and nonzero operating points; distinguish AIR and
AquaAIR offsets. For P22 39–40, compare independently identified airflow settings
with the [candidate configuration layout](../reports/0x22.md#public-hst-comparison),
keeping raw values and capturing any owner-intended configuration change.
Report zero, unchanged and marker values as well as changes. Unknown publication
is research support, not validation of a physical interpretation.

### Decoded fields

The [3 December queue campaign](validation.md#user-command-queue-hardware-validation--3-december-2026)
completed the common rapid-change, multizone, energy-cycle usability and
mode/target checks on the reference three-zone AIR. It preserved an external
target observed after confirmation. Extend these results to other equipment;
unsent-conflict cancellation, expiry, retention expiration, USB interruption,
DHW and queued vacation commands still need appropriate hardware observations.
Native tests cover their software safety paths. Do not interrupt an unresolved
K1 restoration merely to reproduce an edge case.

| Current evidence | Observation to compare | Useful evidence |
|---|---|---|
| **T.One AIR; AquaAIR for cross-model comparison.** `0x24` bytes 39–40 /10 are now corroborated by IHM at off and two active operating points: 0, about 290 and 293 rpm (USB 293.7). | Extend the actual indoor-fan rpm mapping to more natural speeds and other models. TOUG register 61 (`0x003D`, /10) is a possible independent reference only on the appropriate interface. The existing HA USB sensor reads these same bytes and is not independent Modbus evidence. | Valid `0x24`, IHM actual and target rpm, timestamps, units, polling delays and source of each HA entity. |
| **T.One AIR.** Th5 51–52, Th6 53–54, Th3 59–60 and ThoR1 67–68 are confirmed against the IHM at noon; see [audit](../reports/0x24.md). | Extend validation across AIR units and operating conditions; these four probe identities remain unvalidated on AquaAIR. | Timestamped full reports and labeled IHM readings. |
| **T.One AIR or AquaAIR with heating programs A/B.** `0x21` bytes 75–76 /100 yielded 0 in Comfort and 2 in Eco on one AIR, about one publication cycle after transitions. | Candidate active temperature setback may vary in scheduled modes. Observe normal Comfort/Eco transitions and, if configurable and appropriate, a third setback value. Record configured and actual setpoints separately. | Consecutive valid `0x21` before/after each transition, actual mode/program, IHM setback and setpoints, wall-clock times. Confirm the scale; do not infer the field from the mode alone. |
| **A device with peak/off-peak tariffs.** `0x22` bytes 87–88 /1000 were confirmed for peak tariff by a 0.270→0.271 change; bytes 89–90 read 0.207, later corroborated by an owner-reported 0.207→0.208 change; full raw replay not available. | When an off-peak tariff change is genuinely appropriate, compare one controlled change and verified restoration. Do not assume an unknown USB write command. | Valid `0x22` before/change/after restoration, independently read tariffs, time and method; note any cost-display effect. |
| **T.One zone mapping across installations.** Physical zone mapping and other variants need installation-specific comparisons. | Compare each installed zone's setpoint and measured temperature with IHM/thermostat; if a change is desired, change one zone, verify the others, and restore it. | Zone-to-physical-room mapping without personal names, complete valid `0x21` before/after, IHM and thermostat readings, versions and timings. |
| **T.One with an installed zone.** Individual OFF and restore via USB were confirmed locally on K1 in heating, including Modbus feedback and a software restart. Cooling, other zones and power loss remain untested. | When an owner already intends to turn a zone off and back on, compare its thermostat and Modbus/IHM with USB readback and the stored setpoint; verify the global mode and other zones. Do not force a test merely to trigger a mode change. | Full valid before/after `0x21`, command and delivery/readback timing, independent zone and global-mode observations, selected temperature and restart type. |
| **T.One with weekly programs A–D.** `0x23` holds four groups of seven daily words, with hourly Comfort bits according to community observations; exact day alignment needs confirmation. | Compare IHM schedules against all four raw programs. If convenient, make one identifiable change on one known day and hour, observe it, then restore and verify it. | Raw valid `0x23` before/after, labeled program/day/hour and actual calendar day; preserve all 32 bits, including unknown upper bits. |
| **Devices using vacation dates and a Device clock.** FAT-like `0x21` dates/clock have community corroboration; actual timezone and behavior across variants are not fully established. | When a vacation is genuinely planned, capture the programmed dates and compare against IHM. Compare Device clock with local civil time, UTC offset and DST. Test clearing only when the owner intends to cancel. | Valid `0x21`, displayed dates and times, timezone/offset/DST and observation time; redact private travel dates before public sharing. Do not assume USB date or clock writing is known. |

### Unknown fields and physical states

| Current evidence | Observation to compare | Useful evidence |
|---|---|---|
| **T.One AIR and AquaAIR with different versions and zone counts.** On one three-zone AIR, `0x20` bytes 5–6 match the independently reported Modbus software version; 26–27 equal 3 but their meaning is unknown. Community reports identify TOP/BOT candidates, not a complete independently comparable frame. | Compare bytes 5–12 with displayed TOP/BOT/IHM and independent Modbus versions, and compare the whole 25–31 region across different zone counts, models and DHW options. Observe any naturally occurring first-start `FF` values without deliberately restarting equipment. See the [0x20 audit](../reports/0x20.md). | Checksum-valid `0x20` before/after initialization, exact model and version formats, number of configured thermostats and physical dampers, DHW/options, timestamped IHM/Modbus references. Redact 13–19 and any other identifiers; state whether checksums were recalculated. Do not publish the IHM ID or original checksum alongside redacted bytes. |
| **T.One with independently observable channels or dampers.** The [P21 offset 86 analysis](../reports/0x21.md#unknown8609-versus0a) contradicts a direct physical-damper mask in the observed configurations. | Record natural individual changes to test other encodings or state/session correlations, alongside the prioritized [outlet-state comparison](../topics/outlet-states/README.md#next-discriminating-observation). | Complete `0x21` and independently timestamped logical/physical observations kept distinct; include firmware and session/reconnect events. |
| **AIR and AquaAIR, preferably with different installed options.** `0x21` blocks 25–52, 65–72, 74, 76 and 84–85/87 were constant on the reference AIR; constant does not mean reserved. | Compare normal operation and optional features; correlate one independently observed change at a time. The known candidate at 75–76 needs the separate Eco test above. | Complete checksum-valid `0x21` with settings, modes, probe/zone configuration, versions and timestamps; describe what did **not** change too. |
| **Other T.One installations with independent channel or physical observations.** No reliable individual-channel USB mapping is known; see the [consolidated evidence](../topics/outlet-states/README.md). | Extend the AquaAIR K2-only comparison to the other stable combinations and installations using the topic capture plan. Keep thermostat settings, logical state, electrical drive and mechanical position distinct. | Complete reports and independently timestamped observations with provenance and polling/debounce delays. GPIO drive is not a remote-control register 5029 reading. |
| **AIR/AquaAIR with IHM technical readouts.** `0x24` 37–38 does not directly equal IHM fan target (275 vs 290, then 282 vs 290). Fields 69–76 are strongly related but lack a validated physical meaning; 75–76 does not track compressor outlet on AIR. | Compare natural changes in actual/target fan speed, airflow, static pressure, compressor outlet, current and EEV1. Seek independent variation to distinguish correlated fields. No additional numeric sensor is justified by a single equality. | Contemporaneous full `0x24`, separately labeled IHM targets/measurements, units, polling intervals and multiple operating points. Include failed matches and unchanged fields. |
| **AIR and AquaAIR with known probes/options.** 47/49/57/65 contain `60 F0` (signed −4000) in all 70 local complete frames. 61/63 take three coupled values satisfying `S16LE(61) = 23 × S16LE(63) + 1226`. | Compare probe-equipped variants and naturally varying data to distinguish absent-probe markers from actual measurements and related representations. Do not interpret 61/63 as physical negative temperatures or add a universal −40 filter to unknown fields. | Model/options, probe presence, complete valid frames and independent IHM readings. For linked fields, retain all bytes and test both grouped and separate encodings. |
| **T.One with IHM duration/defrost readouts.** Compressor ON/OFF time, defrost, protection and outdoor-unit fault are not mapped in `0x24`. Numerous zero fields do not identify any one of them. | Observe natural start/stop or defrost and record the displayed duration format and units. Do not provoke a protection or fault for validation. | Timestamped IHM sequence, complete reports, exact state encoding and duration units, before/during/after a natural transition. |
| **Any variant exposing `0x20`, `0x22`, `0x25`, `0x27` or `0x28`.** Fields and historical-period interpretations remain incomplete. | Compare known IHM settings, versions and energy data with passive or already validated captures; investigate one change at a time. | Full frames, checksums, source report, IHM values, timing and provenance; see [protocol layouts](../reports/README.md). |

### Local 0x24 findings and Home Assistant evidence limits

The [0x24 audit](../reports/0x24.md) covers 58 complete reports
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

### Report sequences across installations

For optional comparisons of existing report-acquisition behavior, record only
sequences actually received. Fundamental work on neutral navigation belongs in
[report transitions](../topics/report-transitions/README.md) and the
[roadmap](../../TODO.md#report-acquisition).

| Current evidence | Observation to compare | Useful evidence |
|---|---|---|
| **T.One systems able to observe `0x24`.** Two real K1 setpoint changes via USB returned to `0x21` on the reference AIR; a spontaneous return also occurred after about 13 min 40 s. ACKs and USB resets were not reliable. | Find a reproducible, non-intrusive return that does not change thermal settings. The setpoint change is an experimental workaround, not an official navigation command. Review [previous trials](../topics/report-transitions/README.md#observations-de-navigation-sur-la-tone-air) before designing a new one. | Continuous timestamped TX/RX including the starting page, delivery and every valid/rejected/interrupted frame, independently observed settings, duration and outcome. A negative result needs a defined observation window. |
| **Multiple T.One installations.** Automatic `0x21 → 0x26 → 0x21` energy cycles have local AIR evidence and AquaAIR overnight evidence (see field record); guarded AIR K1 return has owner-reported confirmation, while a neutral deterministic `0x24` exit remains unknown. | Compare documented, already validated secondary-report sequences across versions, always following reports actually received. Record starting and final state, without assuming the next page. | Full timeline and raw TX/RX, initial/final report and settings, equipment/version, timeouts, interruptions and any recovery. Distinguish submission, USB delivery and readback. |

## T.Flow Hygro+ and Nano

Share gateway trial results in the [T.Flow discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2).

Use the [T.Flow guide](../../docs/tflow.md) for setup and connection
precautions. The [hardware evidence](../topics/tflow/README.md#first-community-hardware-feedback--10-december-2026)
and [v0.5.0 feedback](../topics/tflow/README.md#v050-community-control-feedback)
cover reading and basic controls on one Hygro+ B200-FAN with integrated VMC.
Nano and other configurations still need hardware trials. Protocol references belong in the
[T.Flow research](../topics/tflow/README.md).

- **Hygro+ and variants with or without integrated VMC:** where the documented
  USB hardware interface is appropriate and the known 77-byte format is a
  reasonable candidate, try the experimental T.Flow profile passively. Identify
  exact product/reference, firmware and VMC configuration; the community's
  collective model without VMC is not evidence that every Hygro+ behaves alike.
- **Nano and other uncharacterized T.Flow variants:** use
  [Discovery](../../docs/discovery.md) first after verifying the interface. Do not
  assume T.One framing, T.Flow framing or shared commands. Consider the T.Flow
  profile only when captured traffic supports its documented format.

Extend native write validation beyond the reported basic controls. For an owner-planned change,
record the explicit request, locally accepted/USB-delivered/readback result and
independent heater display before/after. Validate model bounds, provisional mode
mapping, Comfort/Vacation duration acceptance and natural Boost return separately;
mode readback alone cannot validate a duration. Follow the
[native-command limits](../../docs/tflow.md#native-commands). Web flashing,
provisioning, adoption and OTA require separate hardware qualification.

Useful comparisons, whichever subset is available:

- Integrated CDC behavior, enumeration, first spontaneous reports, longer-term
  cadence, framing, continuity/losses and recovery during ordinary use. Record
  cold startup only when it already occurs; do not invent initialization commands if the device is silent.
- Tank top/bottom and other fitted temperatures, including active-compressor
  operation, observed DHW setpoint and level, raw heating mode, PAC/resistance
  command indicators and actual operating states.
  Compare independent displays/observations and retain unknown encodings.
- Electrical power and VMC/PAC/resistance energy counters and sums, units,
  plausible periods, naturally occurring resets/rollovers and missing-probe
  sentinels. Do not assume counters are monotonic or all modes have known labels.
- VMC temperature, flow, rpm and filter wear where fitted; distinguish absent
  VMC from valid zero readings. Record off-peak input and raw temporal counters
  without assigning unverified polarity or units.

Share complete raw frames, timestamps, model/options, independent readings and
connection outcomes, including silence or mismatches. Fixture tests and earlier
STM32/Pico MQTT operation do not establish ESP32-S3 hardware compatibility.

## InspirAIR Top and Side

Share exploration results in the [InspirAIR discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/8).

These are **compatibility explorations**, not validation of an existing mapping.
Identify **Top** or **Side**, exact product/reference and firmware separately.
First verify the existence, connector, electrical role and characteristics of
an appropriate ConnectBox USB interface using available hardware documentation.
After that check, use [Discovery](../../docs/discovery.md) to observe enumeration
and any spontaneous traffic, without application transmission.

Record USB roles/descriptors if safely available, received raw payloads and
connection outcomes, including no enumeration, silence and other negative results.
Do not assume either model uses T.One or T.Flow framing or commands.

## Other Aldes equipment

Share exploration results in the [Discovery discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/5).

Exploration is welcome for other products with an appropriate ConnectBox USB
interface, subject to hardware verification. Product-level ConnectBox support
alone establishes neither endpoint roles nor compatibility. Start with device
identification and passive Discovery, never T.One commands. Share exact model,
firmware, interface/USB descriptors or roles, passive raw traffic and positive or
negative connection outcomes, with identifiers removed.

## How to share a useful result

1. Share hardware observations and results in [Hardware Testing & Validation](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/categories/hardware-testing-validation).
   Describe the observation and whether it is repeatable; partial or inconclusive
   results are welcome. Share exploratory USB and protocol research in
   [Research & Discovery](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/categories/research-discovery), and questions or suggestions in
   [Questions & Feedback](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/categories/questions-feedback). Issues are reserved for reproducible
   bugs and work the maintainer has decided to take on; a validation does not require an Issue.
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
   vacation dates may be private. Mask P22 Installation ID bytes 5–8 and remove
   decoded Installation ID values from HST/entity exports and logs; follow the
   [capture policy](../captures/README.md#installation-id-redaction). Do not silently change frame bytes: document
   redactions and whether checksums were recomputed, and distinguish original
   checksum failures from anonymization. Ask maintainers how to share privately
   if sanitizing would destroy the evidence.

Do not post credentials or private captures publicly. An incomplete but clearly
labeled record is more useful than an invented value or assumed causal explanation.
See [contributing](../../CONTRIBUTING.md) for participation and code changes.
