# Changelog

## 0.6.0 — 2026-12-14

### Native ESPHome CDC

- Replace the custom USB driver with native ESPHome CDC in DMA mode, standard ESPHome USB identity and line coding, and control-interface protocol `0x01`. All four profiles consume ESPHome UARTComponent streams.
- Preserve controls, acquisitions and K1 restoration journals. TX status now describes local buffer drainage; only matching PAC reports confirm a setting. Uncertain pending TX requires an explicit gateway restart; submitted bytes cannot be cancelled or replayed.
- Add experimental hardware UART composition without TinyUSB or the reference-board packages. A complete TOUG AquaAIR Ethernet configuration with its existing U0, Modbus interfaces and solar-router functions compiles with ESPHome 2026.11.0. Hardware UART/MCP2221 operation has not been validated on equipment; see [configuration and limits](docs/configuration.md#usb-and-timezone-constraints).
- Preserve customized `aldes_usb.id` values across all four profiles and add the native ESPHome Restart button to the shared base package.
- Simplify Discovery to byte-stream capture and retire custom-driver packet, EP0/IRQ and USB counters. Historical capture exports remain readable. Remove retired keys from personal YAML overrides as described in the [migration note](docs/configuration.md#migration-from-the-custom-usb-driver).

### T.One reliability

- Allow existing protocol recovery and manual ACKs of the active supported page while a pending K1 journal waits for normal reports. Keep ordinary settings blocked and preserve journal reconciliation and no-replay guards ([#10](https://github.com/guix77/esphome-aldes-usb-gateway/issues/10)).

- Submit eligible navigation ACKs after complete RX processing and before routine publications and raw dumps. Remove the minimum navigation ACK interval while preserving the Pong cooldown, transaction guards and acquisition budgets.
- Recover complete checksum-valid reports behind expired stream fragments without USB-boundary assumptions. Preserve consumption timestamps, bound rejected-frame presentation copies, and invalidate pending ACK transactions on a connection change even after TX has drained.
- Preserve K1's observed 60-second stability window across normal RX fragmentation and temporary transport occupancy, while retaining restoration emission and durable journal guards.
- Charge automatic recovery retries only for already-acknowledged pages before normal operation stabilizes. First visits remain eligible at the limit; retain the 30-second per-page cooldown and ten retries per ten-minute window.
- Restore focused functional coverage for T.One queues, controls, vacation programming, acquisition and persistence, T.Flow confirmation and InspirAIR polling; retain ASan/UBSan and profile-isolation checks.

### Hardware qualification and distribution

- On one T.One AIR, maintainer hardware feedback covers integrated native CDC reception, navigation, energy acquisition, a cold start, Off → Heating comfort, a K1 setpoint write, nominal journaled K1 restoration and OTA. Scope and evidence are retained in the [AIR feedback record](research/topics/usb-enumeration/README.md#integrated-native-cdc-air-feedback--14-december-2026). Other commands, repeated cold starts, endurance and the revised recovery retry allowance remain to be qualified.
- AquaAIR and T.Flow still need hardware qualification with the new transport. Earlier AquaAIR and T.Flow feedback used the previous driver; it does not qualify native CDC. InspirAIR remains an experimental reader with no hardware validation.
- Synchronize component/package pins, adoption references, project metadata and installation examples to 0.6.0. Keep the existing Web models, zone variants and update channels.

## 0.5.2 — 2026-12-13

- Retain the last valid numeric measurements on T.One, T.Flow and InspirAIR across report changes, freshness expiry and transport loss, using native ESPHome sensor states without additional caches, entities or persistence. Internal freshness, availability diagnostics and command safety remain independent of displayed values.
- Preserve last valid control displays, T.Flow status flags and software version, and InspirAIR product identifiers when observations become unavailable or invalid. Pending commands still cancel or roll back under the existing safety rules.
- Replace the AquaAIR DHW percentage gauge with five discrete levels, unit `/5` and zero decimals: raw 24→1, 25→2, 50→3, 75→4 and 100→5. Ignore other codes and retain the last recognized level. Update dashboards and automations that previously used percentage thresholds.
- Add Installation ID as a read-only Diagnostic text sensor preserving the exact unsigned 32-bit value. Enable it and Active heating setback by default in developer mode; keep both disabled by default in user/Web profiles and preserve explicit overrides. Anonymize the identifier in public P22 captures and fixtures.
- Integrate AIR/AquaAIR HST, USB and HA research with selected evidence and provenance: discrete DHW gauge correlations, byte-86 transitions, negative direct-channel-mask searches, and the relationship between logical activation and electrical actuator drive, including active K3 with a zero setpoint. Mechanical position, heating demand and individual-channel USB mappings remain unestablished.
- Record the overnight AIR P24 Procedure/Pw associations, same-installation P22/P23 configuration comparisons and unexplained PAC-clock offset. Suspend outlet-state investigation pending new evidence; no new USB mapping or clock-write support is established.
- Synchronize project/distribution metadata, component/package pins, adoption references and installation examples to 0.5.2.

## 0.5.1 — 2026-12-12

- Record Benjamin’s v0.5.0 community feedback on a T.Flow Hygro+ B200-FAN: stable USB, working Auto/Boost/Comfort/Vacation and setpoint changes between 50 and 65 °C. Duration acceptance and other variants remain unqualified.
- Restrict T.Flow target controls and native command validation to 50–65 °C for both Hygro+ and Nano, retaining 0.5 °C steps.
- Add Hygro+ with integrated VMC to the Web Installer with provisioning, ESPHome adoption and encrypted OTA; keep other T.Flow variants and InspirAIR outside Web distribution. Extend CI schema, adoption and release artifact coverage to thirteen Web variants.
- Display current zone temperatures in 0.1 °C steps while retaining 1 °C target steps and full measurement precision.
- Add an experimental, exclusively read-only InspirAIR Top profile with an independent Modbus RTU parser, versioned remote ESPHome packages and a local development configuration. USB role and compatibility remain unverified, with no hardware validation and no Web distribution.
- Restrict InspirAIR transmission to eight allowlisted FC03 reads, starting with operating level. Skip rejected registers and halt polling on ambiguous timeouts or transport loss, without automatic retries.
- Document the first InspirAIR hardware trial procedure and direct feedback to its dedicated discussion #8; keep generic Discovery feedback in discussion #5.
- Synchronize project/distribution metadata, component/package pins, adoption references and installation examples to 0.5.1.

## 0.5.0 — 2026-12-11

### Experimental T.Flow

- Support Hygro+ and Nano, independently configurable with or without integrated VMC, through versioned remote ESPHome packages. Add the optional `tflow-developer.yaml` package exposing eight additional raw diagnostics. T.Flow remains outside the Web Installer; Nano has no hardware validation.
- Add native temperature/mode controls and local Comfort/Vacation duration drafts, with serialized optimistic requests and telemetry confirmation. Writes remain hardware-unvalidated on this gateway.
- Retain CDC line coding for T.Flow after the first positive community reading trial with a local fix. The integrated fix remains hardware-unvalidated; T.One and Discovery CDC behavior is unchanged.

### AquaAIR developer diagnostics

- Replace the four raw P24 fields at bytes 29–36 with three-way valve 1/2 and 1/4 target/actual angles; retain the AIR raw views.
- Correct DHW exchanger pressure decoding to signed S16LE /100 bar, preserving negative values.

### Packages, documentation and release delivery

- Remove `aldes-` from internal root, package and firmware YAML filenames, without compatibility aliases. Standardize validation labels around real user/developer packages and explicit hardware settings.
- Consolidate user documentation, technical reference and research, preserving attribution and the limited scope of five- and six-zone AquaAIR contributions.
- Fix waiting for Pages artifact availability and update GitHub Actions references.
- Synchronize project/distribution metadata, component/package pins, adoption references and installation examples to 0.5.0.

### Migration from 0.4.3 and earlier

Update local includes, package URLs and adoption references to the new filenames
when changing to `v0.5.0`: for example, `aldes-tone-air.yaml` → `tone-air.yaml`,
`packages/aldes-tone-air.yaml` → `packages/tone-air.yaml`, and
`firmware/aldes-tone-air-3.yaml` → `firmware/tone-air-3.yaml`. Apply the same
prefix removal to AquaAIR, Discovery and T.Flow filenames, and pin all project
packages to the same release. Older tags retain their original paths.

For custom AquaAIR developer YAML, replace the following root `aldes_usb` fields
with the corresponding entries under `aldes_usb.secondary`; update affected HA
dashboards and automations. These AIR raw keys remain supported.

| Former AquaAIR key | Replacement under `secondary` |
|---|---|
| `unknown_24_29_30` | `valve_12_target_angle` |
| `unknown_24_31_32` | `valve_14_target_angle` |
| `unknown_24_33_34` | `valve_12_actual_angle` |
| `unknown_24_35_36` | `valve_14_actual_angle` |

Existing Web installations keep their stock OTA channels. Device names/hostnames,
existing MAC suffix behavior, Aldes friendly names, distribution identifiers and
binary artifact/manifest URL patterns are unchanged. Renaming YAML files does not
require renaming devices or reflashing through USB.

## 0.4.3 — 2026-12-10

- Expose read-only developer P22 airflow, pressure, outlet configuration and raw code fields on AIR/AquaAIR, with ten numbered slots per outlet array and unchanged temperature-limit/tariff entities. Replace the redundant raw P22 39–40 view with Intermediate airflow.
- Correct AquaAIR developer P24 probes: share TH5, TH6, Th3 and ThoR1 with AIR, and expose Th4, HP temperature (Temp_HP) and DHW exchanger pressure (Press_HP) with their documented encodings.
- Keep AquaAIR P24 bytes 75–76 as raw Unknown instead of compressor outlet temperature, and remove redundant AquaAIR raw views. AIR P24 mappings and remaining P24 Unknowns are unchanged.
- Synchronize project/distribution metadata, component/package pins, adoption references and installation examples to 0.4.3.

## 0.4.2 — 2026-12-10

- Add an enabled-by-default Recovery diagnostic summary to standard and Web profiles, separating automatic ACK outcomes and wait reasons from Last message user feedback.
- Replace persistent recovery locks with automatically renewing RAM retry limits; ignore the legacy recovery budget after OTA updates while preserving K1 restoration journals and write protections.
- Preserve indefinite manual developer navigation, release completed acquisition ownership, and separate readable recovery feedback from technical ACK diagnostics.
- Add raw developer `unknown_24_27_28` on AIR and AquaAIR, exposing P24 bytes 27–28 as U16LE without units or inferred meaning.
- Synchronize project/distribution metadata, component/package pins, adoption references and installation examples to 0.4.2.

## 0.4.1 — 2026-12-08

- Extend the existing compressor target/actual frequency diagnostics to AquaAIR, replacing raw Unknowns at P24 bytes 41–44. The mapping is accepted from convergent AquaAIR captures and independent AIR validation; direct AquaAIR IHM comparison remains outstanding.
- Retain the AquaAIR thermal candidates as raw Unknowns pending labeled IHM comparisons; document the frequency mappings' actual validation level.
- Preserve selected, anonymized AquaAIR field evidence from 7–8 December with provenance and offline reproducibility checks; document the P21 byte-86 increment, P24 low-byte frequency copy and P26 block-update observations without assigning unsupported meanings.
- Record the maintainer-confirmed validation of the v0.4.0 K1 restoration and P21 display-retention fixes, distinguishing it from the evidence reproducible from selected captures.
- Synchronize project/distribution metadata, component/package pins, adoption references and installation examples to 0.4.1.

## 0.4.0 — 2026-12-07

- Offer the standard AquaAIR profile alongside AIR in the Web installer, without an experimental label; retain equipment-specific hardware coverage and developer-feature limitations.
- Delay K1 restoration until matching temporary-target reports span at least 60 seconds; passively watch for reversion for 60 seconds after restoration confirmation, warning without automatic rewriting. AIR nominal operation is hardware-validated; AquaAIR restoration remains under investigation.
- Extend the existing bounded normal-energy display retention to all P21 telemetry, including raw Unknowns and the held PAC clock, without changing source freshness, write guards or ACK timing.
- Add 33 model-scoped raw developer candidate definitions for T.One reports 0x20, 0x21, 0x22 and 0x24, without physical units or inferred meanings.
- Rename the ten older P21 Unknown YAML keys to `unknown_21_<offsets>` and their display names to `Unknown 0x21 <offsets>`.
- Preserve anonymized, deduplicated AIR/AquaAIR field evidence with provenance and offline reproducibility checks.

## 0.3.3 — 2026-12-06

- Reject fractional-degree zone targets on AIR and AquaAIR, including queued requests and remembered-target restoration.
- Enable experimental AquaAIR developer acquisitions with the existing guarded K1 return; use 1 °C temporary changes on both models and retain legacy journal reconciliation. Hardware validation of these acquisitions and the 1 °C return remains pending.
- Rename **Heating setback** to **Active heating setback**, retaining the YAML key `heating_setback`.
- Default the Web installer to one thermostat.
- Use the same persistent ESP-IDF cache for direct Docker commands and shell-based validation.
- Record partial hardware validation on one five-zone AquaAIR installation and consolidate documentation. K1 confirmation remains under investigation; its confirmation logic is unchanged.
- Update project metadata, component/package pins, adoption references and installation examples to 0.3.3.

## 0.3.2 — 2026-12-04

- Synchronize project/distribution metadata, component/package pins, adoption references and installation examples to 0.3.2.
- Record Hugz's first community hardware validation.
- Use 1 °C climate target steps across all T.One AIR/AquaAIR profiles in heating and cooling, following Aldes ATec 14.5/17-2271_V9 §2.2.3.2 and Hugz's community feedback; preserve measured-temperature precision and USB encoding.

## 0.3.1 — 2026-12-03

- Synchronize project and distribution versions, component/package pins, adoption references and installation examples to 0.3.1; the v0.3.0 tag still carried 0.2.0 metadata and references.

## 0.3.0 — 2026-12-03

- Keep climate and global mode controls available briefly during a healthy periodic energy cycle, using the last observed state; writes still require fresh report 0x21.
- Serialize ordinary settings through nine volatile waiting slots, with latest-per-field replacement, fixed 90-second expiry and cancellation on USB faults, unsafe context or detected external changes; no submitted-command replay.
- Recheck modes, zone state, limits and vacation dates at dispatch; preserve K1 ownership and use existing feedback entities without adding request-history diagnostics.
- Validate coalescing, multizone commands, energy-cycle usability and mode/target serialization on the reference three-zone AIR; preserve anonymized captures and native replay tests. Physical overrides after confirmation were preserved; pending-conflict cancellation remains hardware-unqualified.

- Publish the latest accepted waiting targets and modes immediately, including during energy acquisition, without intermediate visual rollback on predecessor confirmation.
- Allow zone reactivation with an explicit target, alone or with a compatible mode; preserve confirmed-target restoration without inventing a fallback temperature. Queued display, remembered-target restoration and direct temperature reactivation are hardware-validated on AIR; strictly no-memory and combined mode/target calls retain automated coverage only.
- Expose **Heating setback** as a standard diagnostic sensor, disabled by default, with AIR Eco/Comfort validation; add raw developer **Unknown 86** for passive history without assigning meaning.

## 0.2.0 — 2026-12-02

- Add atomic vacation date programming with separate drafts and PAC readback sensors; AIR write validated, AquaAIR pending.
- Correct vacation date timezone validation and set draft seconds to zero.
- Rename the timestamp sensor **Device clock**.

- Unify standard Web/package entities around reports 0x21 and 0x26; enable PAC costs by default.
- Move technical reports, acquisition buttons and research diagnostics into the developer package, with schema enforcement.
- Expose uncertain report-21 fields as raw numeric unknown sensors.
- Rename the provisioning/adoption/update package to `distribution.yaml`.
- Keep six-zone root models and ignored personal `*.local.yaml` overrides; simplify Web-first documentation.

## 0.1.0

- Standard AIR/AquaAIR Web firmware variants, browser Wi-Fi provisioning, individual native API keys and managed HTTPS OTA. Dynamic Home Assistant timezone; timestamps unavailable before time synchronization.


First public release, prepared against ESPHome 2026.11.0.

- Local ESP32-S3/ESP-IDF USB gateway for T.One AIR; experimental AquaAIR decoding.
- Native zone climates and temperatures, global modes, guarded single setting
  transactions, observed readback, individual OFF/restore and vacation read/clear.
- Periodic energy acquisition, on-demand information/limits/schedules/technical
  monitoring, optional guarded temporary K1 return with persistent restoration journal.
- Version-pinned AIR and AquaAIR packages, local secrets, configurable zones and
  optional developer package; shared standard entity set for Web and YAML installations.
- Native ASan/UBSan tests, schema/package validation and five reference firmware
  builds in GitHub Actions, plus fourteen standard Web firmware variants.
- Complete English technical reference and equivalent EN/FR/ES/PT/IT introductions.
- Strictly passive Discovery profile with an independent adapter, compile-time
  transport TX prohibition, pre-framing raw capture, native HA diagnostics and JSONL export.
- Hypothetical K7–K10 and unknown report24 55–56 fields remain documentation-only;
  no Home Assistant entities are created for these unidentified data.
- Cumulative costs use statistical state class `total`; energy remains `total_increasing`.
- Original work under MIT; Apache-2.0 notices and upstream-derived materials retained.

At this first release, hardware qualification was limited to one AIR installation
with K1–K3 and the documented scenarios. See [current compatibility](README.md#hardware-and-compatibility)
for subsequent validation. Publication requires the release checks and public
tag-resolution check; this preparation entry does not assert a tag already exists.
