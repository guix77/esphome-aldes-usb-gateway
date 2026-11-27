# Software validation record

Date: 24 November 2026. **No ESP32, PAC or physical USB link was tested.**
All statements below describe host simulation, source inspection or actual
cross-compilation. None establishes hardware compatibility.

## Standalone tests

`./scripts/test.sh` passed with Apple Clang 17, C++17, `-Wall -Wextra -Werror`,
AddressSanitizer and UndefinedBehaviorSanitizer. Three native executables compile
the actual protocol, USB class driver and ESPHome adapter sources. Platform
headers are replaced only for the host simulation; no production implementation
is extracted into a separate test-only copy.

| Area | Checked |
|---|---|
| Framing | FA-FD and FF-FD,64-byte splitting, short/ZLP boundaries, incomplete transfer expiry, reset between fragments, malformed lengths/checksums, nested payload isolation, max 255-byte frame, resynchronization and 50,000 deterministic noisy packets |
| Main report | Six LE16 setpoints, signed candidates, zero/FFFF handling, gauge, wrong signature/length/checksum rejection, FAT dates and leap-year errors |
| Commands | All six zones at every half degree 16–30, all nine air values, three ECS values, vacation clear, complete unchanged-field masks, twenty preserved zeros, rejection of invalid/NaN/infinite/off-grid/zero inputs |
| Golden comparison | **192 complete commands** byte-for-byte against checked-in output of the pinned Pico Python builders; reference checkout not needed |
| Public capture | Complete112-byte22 from HACF #505,64+48 framing and checksum; never promoted to report21 |
| Session | Three-report readiness, stale/page-change invalidation, one pending operation, USB completion distinct from application readback, only post-delivery reports confirming, mismatch/late readback, no automatic settings retry,32-bit timer rollover |
| Recovery | Fresh-page allowlist, per-page reservation, no 21/23/24/4A controls, three 21 readiness, deadline, hourly cap, persisted attempts, interrupted-episode block, no replay after restoration |
| Actual USB driver | Descriptors/string pointers, both interface opens, zero GET_LINE_CODING after SET, line-state/break requests, independent receive copy, immediate rearm, claim/submit/completion errors, exact lengths/ZLP, old-generation deferred rejection, suspend refusal, bounded queue overflow, uninstall/restart without resubmission |
| Actual adapter | Passive startup with no application IN, missing/stale native entity states, independent current temperature absent by default, settings guarded in read-only mode, actual readback publication, suspend during IN cancels the stack, durable reservation before TX, NVS commit failure/corruption blocking TX, checksum fault abort,90s timeout and three per hour USB restart cap |

These tests do not simulate DWC2 electrical behavior, FreeRTOS scheduling,
flash power loss at the hardware level, RF power demand or an actual PAC's
application state. The fake HAL checks calls and ownership contracts; the
real TinyUSB/ESP-IDF link is verified by cross-compilation separately.

## Installed ESPHome schema checks

`./scripts/check-config.sh` passed **17** scenarios under ESPHome 2026.11.0:
valid three-zone, minimal passive, explicitly write-enabled and six-zone
AquaAIR/external-sensor configurations; rejected duplicate/out-of-range zones,
diagnostic+write conflict, tinyusb/CDC/USB-host conflicts, USB console backends,
GPIO19/20 reuse, ESP32-S2 and Arduino. Test files use fictional credentials.

The script also prepares the all-features YAML in the isolated build directory;
it is not a production configuration. The public three-zone example remains
the complete supported starting configuration.

## Upstream regressions

Executed in the unmodified pinned Pico clone with bytecode writes disabled:

```sh
PYTHONDONTWRITEBYTECODE=1 python3 -B -m unittest \
  test_reader test_pilot test_recovery test_usbguard test_reconnect \
  test_review_k56 test_mqtt_bridge
PYTHONDONTWRITEBYTECODE=1 sh firmware/tests/run.sh
```

**49 selected Python tests passed.** The C/client suite also passed its protocol
gate, authentication, TCP/main interaction, USB TX/ZLP/90s cancellation,
single-send client,20 s/89.5 s completion, disconnect/no-retry and provisioning
storage scenarios. This reuses upstream regression evidence; those TCP and
provisioning services are not included in the new firmware. Neither suite
accessed a PAC. Both clone working trees remained clean afterwards.

The checked-in vectors let the new tests run after deleting or omitting
`.references/`. No test claims that a synthetic report is a private or complete
captured live report21.

## Real firmware builds

Two builds succeeded through the existing Docker container, without changing
its image/mounts or existing YAML/secrets:

| Configuration | Result |
|---|---|
| `examples/three-zones.yaml` | ESP32-S3 N16R8, ESP-IDF 5.5.6, compiled and linked; factory/OTA/ELF produced |
| Generated all-features test | K1–K6 climates/numbers/candidates, independent current sensor, ECS mode/gauge, vacation, diagnostics; compiled and linked |

The compiled platform is ESPHome 2026.11.0 with GCC 14.2.0,
esp_tinyusb 2.2.1 and TinyUSB 0.21.0~6. Both USB package versions are pinned.
The generated sdkconfig confirms 16MB flash, octal PSRAM 80MHz, no external BSS,
no built-in CDC and no USB CDC/serial-JTAG console. This configures an N16R8;
it does not detect or measure a physical 8 MB PSRAM chip.

The ELF symbols were inspected: `tx_buf` and `out_buf` are internal BSS at
`0x3fc9ece4` and `0x3fc9ede4` in the recorded build, respectively. The seven-byte
line-coding and SET receive buffers are internal and 4-byte aligned as well.
Historical qualification at this stage still required real USB traffic. Later hardware observations established Slave/IRQ operation with DMA disabled.

The three-zone firmware uses approximately 0.79MB image space and 109 KB static
RAM; the six-zone variant is similar. The 16 MB partition layout has two OTA
slots, each roughly 7.75MiB. Exact output/section sizes are in the generated
build logs rather than a claim about runtime free heap or stack headroom.

The installed ESPHome emits an advisory recommending encrypted OTA instead
of its still-supported OTA password option used in the example. It is not a
compile failure. The native API itself uses encryption. No library patch,
Docker reconfiguration, physical flash or runtime PAC command was performed.

## Deliverables and reproduction

- `build/artifacts/firmware.factory.bin`, `firmware.ota.bin`, `firmware.elf`:
  actual three-zone build outputs, ignored by Git.
- `build/artifacts/dependencies.lock` and `sdkconfig`: resolved package versions
  and target configuration.
- `build/artifacts/build-report.json`: source and artifact SHA256 hashes,
  build time, credentials classification and `hardware_validated: false`.
- `build/validation/`: three-zone/all-features build logs and schema test log.

The default binaries contain known fictional credentials and are **build
evidence**. Recompile with local secrets before initial flashing. A separate
`--secrets PATH` build is deliberately explicit; the script never copies your
existing ESPHome secrets automatically. A later source change requires another
compile; the source manifest can detect an outdated artifact.

Remaining acceptance work is the complete sequence in
[hardware-validation.md](hardware-validation.md): PC enumeration, PAC bus and
power, passive readback, bounded recovery, one reversible command with IHM
confirmation, all zones, optional AquaAIR functions, interruption behavior,
native Home Assistant UI/services and endurance. Every one remains pending.

## USB diagnostic update — 26 November 2026

The user now reports ESP32-S3 enumeration on macOS as STM32 Virtual ComPort
0483:5740, but no PAC mount after three cables. This updates the hardware
context; no PAC traffic or physical reconnection was observed by the agent.
The initial 24 November software record above remains a historical record.

Added the default diagnostic Reconnect USB button, one-second asynchronous
pull-up cycle, actual DCD SETUP tracing, native lifecycle event logging and
optional enumeration counters. Tests cover precise delay from the successful
disconnect callback, timer rollover, repeated presses, stop cancellation,
disconnect/connect failures without retry, idle/read-only guards, invalidation,
fresh-mount requirement, no application IN, unchanged durable budgets, ISR/task
forwarding of identical DCD events, all requested lifecycle events, descriptor
counts and isolation of diagnostic queue overflow from protocol health.

The actual linked firmware was inspected with Xtensa nm/objdump: DWC2's
`handle_ep_irq` and `dcd_int_handler` call `__wrap_dcd_event_handler`; the original
`dcd_event_handler` and Espressif's four native lifecycle callbacks remain
present. sdkconfig enables the suspend/resume callbacks. The native tests pass
under ASan/UBSan, and the schema suite now contains 18 cases. The pure protocol
and USB descriptor source files are unchanged. There is no new application
command or relaxation of the prior write/recovery guards.

See [usb-diagnostics.md](usb-diagnostics.md) for the compatibility mechanism,
available counters and the progressive test without restarting the PAC. The
updated firmware still requires a real upload and an independently observed
PAC trace before making any claim that software reconnect helps this host.

## Raw EP0 instrumentation — 26 November 2026

Added read-only ESP32-S3 DWC2 register snapshots at USB IRQ entry, immediately
after the original USBRST/ENUMDNE handling, and at three nonblocking main-loop
deadlines (10/100/1000 ms, actual elapsed time logged). EP0 IN/OUT traces are
capped at 32 per USBRST; SOF and bulk IRQs pass through without snapshots.
A class reset callback marker complements the existing DCD event marker.

The actual transport and adapter tests passed again under ASan/UBSan. Added
checks cover original IRQ callback/argument preservation, allocation results
and handle pointer, unrelated/IRAM registrations passing through, pre-clear
versus post-arm register values, unchanged register memory and transfer count,
EP0 selection versus SOF/bulk filtering, cap notification, bus traces after the
cap, timer rollover, three scheduled snapshots, stop behavior and full-queue
isolation. Fake registers do not expose FIFO-pop or DMA-buffer reads.

The isolated three-zone build succeeded with ESPHome 2026.11.0, ESP-IDF 5.5.6,
esp_tinyusb 2.2.1 and TinyUSB 0.21.0~6. Image size: 789875 bytes; static RAM:
109371 bytes. The larger 64-entry diagnostic queue uses 6912 bytes of payload
at runtime, plus FreeRTOS overhead. The known OTA-password advisory belongs
to the test example; the user's OTA configuration was not edited.

Xtensa disassembly confirms that `dcd_int_enable` calls
`__wrap_esp_intr_alloc` with flags 14 and argument 0x0100; the matching branch
registers `diagnostic_usb_irq`, and both branches call the real allocator.
The observer retains its indirect call to the saved handler. The compiled
observer's stack frame is 0x170 bytes (368 bytes, excluding nested calls).
Both DWC2 functions still call the DCD-event wrapper (4 and 7 call sites).
Logs are retained in ignored `build/validation/ep0-{tests,compile,link}.log`.

The protocol/descriptor files and installed device YAML/secrets are unchanged.
Only the external component sources are synchronized into the existing local
ESPHome components directory. No device was created or flashed. Compilation
and simulated register tests do not establish timing or enumeration behavior
on hardware; compare macOS and PAC using this same instrumented build.

## Full-stack USB reset experiment — 26 November 2026

Added the default diagnostic Reset USB stack button separately from Reconnect
USB. It reserves the existing persistent restart budget before queuing teardown
on the ESPHome loop, uses esp_tinyusb uninstall/install with at least one second
off after successful uninstall, and requires a new mount. DMA and startup order
are unchanged. No application command is sent or replayed by the operation.

The actual adapter/transport tests passed under ASan/UBSan, including teardown
delayed by 37 ms (the wait starts after its completion), exact minimum interval,
timer rollover, immediate entity invalidation, idle and mutual-exclusion guards,
fresh-mount gating including a callback during install, shared persistent cap
across reboot and soft reconnect, original hourly budget release, shutdown
cancellation, NVS commit failure before teardown, uninstall/install failures
without retry, and no application IN transfers. Existing protocol, recovery,
enumeration and instrumentation tests also pass. The schema suite now passes
19 cases, including customization of both diagnostic buttons and their defaults
in a minimal configuration.

The isolated three-zone validation firmware compiled and linked successfully:
791315-byte image, 109411 bytes static RAM. Its sdkconfig still selects Buffer
DMA and disables Slave mode. Disassembly verifies that the full-reset service
calls transport stop/start and retains both DWC2 diagnostic hooks. Validation
logs are in ignored `build/validation/full-reset-{tests,config,compile,link}.log`.

Only component sources are synchronized to the installed ESPHome directory.
Device YAML, secrets, protocol and descriptor files remain unchanged. The
agent did not compile the user's device YAML, upload firmware, operate either
diagnostic button or access the physical PAC. The new cycle still requires
comparison on macOS and Aldes hardware; it is an experiment, not a demonstrated
fix for the lack of SETUP reception on the PAC.

## Complete report21 exposure — 26 November 2026

Compared Alexandre's report21.py and report_clock.py with all exposed fields.
ECS select/gauge and vacation text were already optional native entities; added
an optional diagnostic timestamp text_sensor for PAC clock (time_id required).
Standard ESPTime conversion reads the timezone owned by an ESPHome time
platform, without the component setting global TZ. Europe/Paris is configured
in the personal YAML and, following the user's later instruction, directly in
the reference example too. Ambient sensors retain normal category and climate
integration. No transport, recovery or write-guard changes were made.

The native suite exercises UTC/winter/summer clock conversion, spring gap
invalidation, invalid calendar/ECS values without discarding the main report,
staleness, unchanged clock/climate suppression, and checksum/short-transfer/
timeout rejection callbacks carrying the original captured bytes and reasons.
The host time HAL uses libc; production uses ESPHome ESPTime and its standard
fall-back-hour policy. Existing 192 golden command vectors, frame fuzzing,
readback, recovery budgets and USB driver tests pass. Twenty-one schema cases pass,
including missing clock time_id and obsolete standalone setpoint rejection. Rejected hex logs are diagnostic-only
and bounded by the existing 255-byte frame size; pre-header noise is discarded.

Firmware compilation evidence is retained in build/validation/report21-*.log.
No hardware upload or PAC setting change is performed by this task. The invalid
frame reportedly seen at 15:58:12 cannot be diagnosed retroactively without its
raw bytes; the new logs record future rejection reasons and captured content.

Following the user's final scope correction, standalone setpoint number support
was removed from the schema, C++ entities, examples and test HAL. Only climate
entities expose setpoints. The schema suite rejects the old setpoint key.

## Final report21 configuration — 26 November 2026

Replaced combined Vacation dates with independent vacation_departure and
vacation_return timestamp text sensors (normal category). They share the PAC
clock's ESPTime conversion helper, timezone source, calendar/DST validation,
zero/stale invalidation and unchanged-state suppression. Clear vacation and its
command/guard path are preserved. Ambient temperature sensor schema now sets
state_class measurement without a diagnostic category or climate-source change.

The reference example is now examples/full.yaml: K1–K6, ECS select/gauge, global
air select, all three timestamp entities, clear/reconnect/reset buttons and all
diagnostics. It sets no timezone; ESPHome's normal build-environment detection
applies until the installer configures the time platform. Personal YAML retains
Europe/Paris, K1–K3 and no ECS. README documents reducing zone/ECS coverage.

ASan/UBSan tests cover separate vacation timestamps in UTC and across summer/
winter offsets, independent invalid/absent values, stale clearing and unchanged
publications. Existing protocol/USB/recovery/write-guard tests pass. Twenty-four
YAML cases pass, including obsolete combined vacation rejection, timestamp time
source requirements, three-zone AIR and normalized timestamp/measurement
metadata. Compile/config/test logs are retained in build/validation/vacation-*.
No firmware upload or device operation is performed by this task.

## Climate fan-mode exclusion — 26 November 2026

No Aldes field or component assignment supplies fan mode. Traits explicitly
keep the fan mode set empty; standard/custom inherited fan state is cleared
before observation/publication. Native tests inject a spurious ON state and
verify it is removed, including an otherwise unchanged report. Existing tests
and full firmware validation build pass. No USB, recovery, write guard or YAML
changes. Current inspected ESPHome logging/API condition fan output on supported
traits; the source of ON in older runtime logs is not independently reproduced.

## RX timestamp ordering correction — 26 November 2026

The adapter reused a pre-drain time after RX callbacks advanced report_at and
Framer last_byte. Unsigned subtraction could therefore look like ~49.7 days,
mark a fresh report unavailable and expire a 64-byte fragment before its tail.
ESPHome ESP32 millis() can also use FreeRTOS ticks while the unchanged transport
uses esp_timer_get_time()/1000. The adapter now uses that same esp_timer clock
for its protocol deadlines, budgets, button intervals and publication times.
It samples again after draining RX, before expiry/session ticking, and before
publication after logging/NVS. Hourly budget ticking is evaluated after RX with
the refreshed sample. Unsigned modulo arithmetic and existing timeout values
are retained; there is no age clamping to hide out-of-order samples.

Actual component tests inject RX immediately after the loop-entry sample and
check age/availability for a full report, preservation of a 64-byte fragment
across loops, reception timestamp rollover and an offset in fake ESPHome millis.
Both complete-report and partial-frame regressions were separately reproduced
against the previously installed adapter; the corrected adapter passes both.
Pure framer tests check rollover and genuine expiration just after 1500 ms.
All existing ASan/UBSan, command-vector, recovery and USB tests pass. The full
validation firmware compiles. USB transport sources and device YAML are unchanged.
Evidence is in ignored build/validation/clock-race-* logs. The reported specific
16:30/16:34 events were not recaptured on hardware; the same failure mechanism
is demonstrated by deterministic tests, and runtime confirmation remains due.

## Non-functional cleanup after protocol exploration

Removed the ignored expect_hello framing argument; the general packet-boundary
resynchronization algorithm is unchanged. Renamed its counter and shared manual
TX fields to describe their actual scope. Removed an unreachable ACK-response
branch: a response is accepted only after USB delivery, so it cannot already be
confirmed at TX_DONE. Reduced the program text pointer array to its four users.
All experimental buttons, schema keys, YAML configurations and specific sequences
are retained. No USB transport, DMA/Slave setting, timing or write guard changed.
Native framing, transport and adapter tests pass. No ESPHome YAML compiled.

## First AIR hardware settings write — 26 November 2026, 23:43

Owner confirmed on USB and Modbus gateways: K1 changed20→20.5C (D0 07→02 08),
K2 remained19C, K3 remained18C, global Heating Comfort unchanged. Nine valid21
reports after reconnect retained the setting; USB recovery completed without
replaying the command. This validates that hardware write, not its initial
software readback confirmation: after TX_DONE at23:43:20.613, the adapter stopped
USB at23:43:20.624 and recorded delivery_unknown_no_retry. No rejected bytes
were available, so report interruption/corruption remains an unproven cause.
The corrected first post-reconnect90-byte21 has a valid checksum; K1 measured
19.37C, K2 measured19.37C, K3 measured17.87C. Those temperatures are not setpoints.

The framing-error path previously used transport_fault(), which classified
AWAITING_READBACK as delivery-unknown and uninstalled USB. Application RX framing
failures now preserve an already confirmed USB delivery and its original
readback deadline, invalidate observations and keep serialization until a newer
valid matching21 or timeout. Real RX/TX errors, reset and disconnect retain their
existing handling. Framing before TX_DONE still follows the prior cancellation
policy. No command is replayed.

Native adapter tests cover framing before/after TX_DONE, concurrent-write refusal,
subsequent matching readback, and repeated rejections without deadline extension.
Rejected bytes are logged when raw_logging is enabled;
the triggering RX packet and complete settings TX bytes are also logged. Native
tests pass; no ESPHome YAML compiled and no hardware command sent by the agent.

## Write readback and periodic energy hardware validation — 27 November 2026

See [raw evidence and byte comparison](captures/writes-2026-11-27.md).
K1/K2/K3 individual writes and Air mode trials were confirmed independently on
Modbus by the owner, with preservation of other settings. Native regression tests
now replay each captured rejected/readback pair and verify checksum rejection,
continued waiting, confirmation and absence of USB restart/replay. The captured
energy26 and both interruption prefixes also exercise decoding/resynchronization.
No component behaviour changed for this validation record; no YAML compiled.

## Readback aptitude and diagnostic publication — native regression coverage

Implemented after the27 November hardware validation. Native ASan/UBSan tests exercise three successive
writes, each with an isolated checksum rejection and matching readback, plus
successor writes without rejection. They verify concurrent refusal, no replay,
Protocol status/ Writes available agreement, mismatching readback, pre-TX_DONE
errors, repeated/non-checksum faults, secondary transitions, transport loss,
disconnect, stale origin, original deadline and millis rollover. Recovery
retains its separate three-report rule. Normal navigation and the
energy cycle now restore write availability on the first fresh21 after a
previously stabilized transport. Native regression tests cover recognized
interruptions, spontaneous return and true partial-frame expiry. The manual
hardware validation is documented below; the automatic energy cycle
remains to be validated on hardware.

Captured rejected setpoint frames and the two recognized energy interruptions
produce Invalid frames=5, Recognized report interruptions=2, Frame errors=3.
The existing invalid_frames key/index/name are unchanged; new diagnostics are
appended. Adapter tests check both age sensors'10-second cadence, freshness
expiration between publications, and rollover. Earlier clock-race tests now
check ages at their next scheduled publication rather than demanding an
immediate age publication. USB transport and experimental buttons are unchanged;
no ESPHome YAML compilation is part of this validation.

## Hardware validation of successive writes and diagnostics

The owner reports the following post-OTA T.One AIR observations:

| Event | K2: 19.5 → 19 °C | K3: 18.5 → 18 °C |
|---|---|---|
| New command accepted | — | 00:29:55.667, without waiting for three reports |
| USB delivery confirmed (TX_DONE) | 00:29:50.573 | 00:30:10.565 |
| Checksum mismatch rejected | 00:29:50.580 | 00:30:10.572 |
| Matching readback confirmed | 00:29:50.720 | 00:30:10.724 |
| Writes available ON; Protocol status ready | 00:29:51.267 | 00:30:11.465 |

Readback followed TX_DONE by 147 ms for K2 and 159 ms for K3; readiness
was reported 547 ms and 741 ms after the respective readbacks. The successive
write was accepted using restored readiness. The owner observed no USB restart
or replay, and confirmed the other setpoints and Air mode remained unchanged.
Offset 86 of report21 remained 0A throughout these trials; its meaning remains
unknown.

Invalid frames and Frame errors both reached 2, corresponding to the two
checksum rejections. The owner confirmed 10-second publication of the age sensors.
The recognized-interruption counter still needs hardware validation during a
future energy cycle; its classification has native test coverage only.
These results are the owner's observations; raw logs for this run were not
provided with the validation report.

## Controlled optimistic display — 27 November 2026

Native host tests cover immediate accepted publication for all six zone targets
and both mode selects, with Air mode mirrored by climates. Pre-delivery matching
reports cannot confirm a write; mismatching reports update the real observations
without overwriting the requested display. Tests exercise concurrent/invalid
request rejection, malformed frames, report staleness while USB is pending,
external temperature updates, post-confirmation observations, and rollback after
both deadlines, suspend, shutdown, checksum faults, failed TX and failed deferred
endpoint claim. Missing fields cannot replace the last valid rollback values.
Rollback is immediate even without available observations; the next ordinary
publication resumes freshness-based invalidation.

`./scripts/test.sh` passes the protocol, capture/vector, USB driver and actual
adapter suites under AddressSanitizer/UndefinedBehaviorSanitizer. The 192 command
vectors still match the upstream builders byte for byte. No YAML was compiled,
no firmware was deployed, and no hardware/Home Assistant UI validation was run
for this presentation change.

Subsequently, the owner reported successful hardware validation of the
optimistic behavior. The scope of that report does not independently validate
every model or every Air/ECS mode.

## Passive return from report 24 — 27 November 2026

Owner-reported observations on the T.One AIR: diagnostic mode enabled, settings
writes and automatic energy polling disabled. The complete raw log has not been
provided for independent replay; timestamps, counts and comparisons below are
the owner's report. No component change or new test was performed for this record.

| Trial | Observed result |
|---|---|
| ACK23 from stable 21 | USB delivered; recognized interruption; new 21 |
| ACK22 from stable 21 | USB delivered; recognized interruption; new 21 |
| ACK21 from 21 | 20 |
| ACK20 from 20 | USB delivered after 67.8 s; 20 immediately followed by 21 |
| Subsequent ACK21 from 21 | Directly to 23 |
| ACK23 from 23 | 24 |

| Time | Observed report / state |
|---|---|
| 01:35:30.551 | Last 21 before navigation |
| 01:35:30.560 | 23 |
| 01:36:10.554 | First 24 |
| 01:49:30.521 | 41st and last 24 |
| 01:49:50.531 | Spontaneous return to 21 |
| 01:50:30.757 | `ready_read_only` |

The interval from first 24 to return 21 is 819.977 s (approximately 13 min
40 s), and the last 24 precedes the return by 20.010 s. No intervention,
outgoing command, USB reconnect, hardware recovery or new invalid frame was
logged during the waiting period. Setpoints in all 24 reports and the 21
reports before and after remained K1 18.5 °C, K2 18 °C, K3 16 °C
(`3A 07 08 07 40 06`); Air was Heating Comfort before and after. Only K1/K3
measured temperatures, clock and checksum differed between those 21 reports.

The owner reports four recognized interruptions and four invalid frames in
total, with no new frame error during the wait. This validates the recognized
interruption counter in this navigation test. The independent periodic energy
cycle check of the counter has not been reported. The return establishes one
passive occurrence without an observable effective setpoint change or gateway
intervention; a same-value internal notification remains possible. Its timing
does not establish a fixed timeout or a reproducible maximum.

## Independent developer and write controls

Native regression tests cover all combinations of developer and write settings,
manual ACK/write mutual exclusion through USB and readback, and exclusion of
manual navigation, resets and writes throughout a periodic energy cycle. An
awaiting-readback write prevents the periodic cycle from starting. Existing USB
budgets, readback confirmation and no-replay tests are retained. Hardware
validation of this change remains outstanding.

## Manual and automatic USB restart budgets

Native tests verify a five-second manual cooldown, including timer rollover,
manual resets with an exhausted automatic budget, unchanged NVS reservation
and refusal while automatic recovery is pending. A separate scenario exhausts
the three automatic restarts, observes an idle stopped stack until the hourly
release, and verifies the next loop restarts USB with one new durable reservation
and no settings replay. This separation has not yet been validated on hardware.

## Relevés matériels communiqués le 27 novembre 2026 au matin

Observations fournies par l’utilisateur ; heures locales Europe/Paris. Leur
relecture brute détaillée reste à compléter depuis le journal original.

- Vacances du 26 au 29 décembre à 09:00 : décodage FAT32 et UTC hivernal validés.
- Clear Vacation : relecture valide à 09:05:01.354, 60 ms après livraison USB,
  malgré une trame intermédiaire invalide. Le code invalide les deux entités
  lorsque le champ FAT est nul ; le test natif existant vérifie ces invalidations.
- Programme A lundi 12:00–14:00 : premier mot `003E0180` → `003E3180` ;
  les autres jours et programmes restent inchangés.
- Tarif HC 0,207 → 0,208 par Modbus suivi d’une transition spontanée 21 → 22 ;
  HP 0,214 et HC 0,159 ensuite publiés correctement.
- Abaissement actif 0 → 2 → 0 °C, avec retard d’un cycle dans chaque sens.
- Versions TOP 8134 et BOT 03 confirmées à l’IHM ; version IHM 195. Les
  identifiants IHM et Modbus diffèrent sur quatre bits de poids faible ;
  leurs valeurs ne sont pas reproduites.
- ACK 23 suivi de 20 ; retour spontané 24 → 21 à 09:29:21 après quatre
  minutes, sans changement observable des consignes. Une occurrence ne prouve
  pas un délai fixe.
- L’IHM affiche mardi 27 novembre alors que le 27 novembre 2026 est un vendredi.
  Cause inconnue ; ne pas attribuer le décalage à une conversion particulière.

## Retour de 0x24 et disponibilité des écritures — 27 novembre 2026

Observations matérielles communiquées par l'utilisateur, heures locales
Europe/Paris (UTC+01:00). Elles sont rapportées ici sans prétendre avoir
réanalysé des trames brutes ou les logs de cette séquence.

- Au démarrage sur `0x24`, une modification effective de K1 de 18 à 17,5 °C
  a été suivie du retour à `0x21`. La relecture à **10:11:41.311** a confirmé
  la consigne malgré une trame hybride intermédiaire. La livraison et la
  relecture restent deux événements distincts.
- La stabilisation initiale a été conservée : troisième rapport `0x21` à
  **10:12:21.166**, puis statut `ready` à **10:12:22.140**. Cette mesure ne
  démontrait pas à elle seule que le démarrage pouvait se passer de trois
  rapports ; l'essai ultérieur ci-dessous valide le nouveau comportement.
- Cycle énergétique **manuel** `0x21 → 0x26 → 0x21` validé : premier rapport
  de retour à **10:13:21.168**, `Writes available` ON et `ready` à
  **10:13:21.700**, soit **532 ms** après réception. L'interruption reconnue
  observée pendant cette séquence n'a pas révoqué la stabilisation.
- Le cycle énergétique **automatique** reste à valider sur matériel. Ne pas
  généraliser une occurrence manuelle à toutes les séquences ou variantes.

## Recalcul des coûts après modification des tarifs

Après modification des tarifs, le coût chauffage rapporté est passé de
**849,69 € pour 3147 kWh** à **673,67 € pour 3148 kWh** ; le coût climatisation
est passé de **32,13 €** à **25,47 € pour 119 kWh**. Ces valeurs concordent
avec l'application des tarifs 0,270 puis 0,214 €/kWh aux cumuls :
3147 × 0,270 = 849,69 ; 3148 × 0,214 = 673,672 ;
119 × 0,270 = 32,13 ; 119 × 0,214 = 25,466, affichés au centime.

Ces observations indiquent un **recalcul rétroactif des coûts cumulés** sur
cette installation, et non une conservation des dépenses au tarif historique.
Elles ne démontrent pas la formule générale HP/HC, le traitement de tous les
registres ni le comportement des autres variantes. Les kWh et les coûts affichés
restent des estimations de l'équipement ; ne pas assimiler ces derniers à une
facture historique réelle.

## Mode OFF individuel — vérifications logicielles initiales

Lors de ces tests initiaux, l'option expérimentale était désactivée par défaut. Les tests
natifs vérifient le masque de commande zéro des six zones, les modes et la
restauration, l'absence de modification du mode global, les valeurs observées
de l'extérieur, la persistance par entité, une mémoire corrompue et un échec
d'écriture suivi d'une nouvelle tentative. Ils couvrent également une relecture
différente suivie d'un timeout, le rollback vers la dernière valeur réelle et
l'absence de rejeu. Les tests utilisent des doubles de préférences ESPHome :
ils ne prouvent pas la durabilité flash après coupure de courant.

Ces tests ne constituaient pas une validation matérielle ; les observations
ultérieures sont indiquées ci-dessous.

## Mode OFF individuel — validation matérielle en chauffage

Relevés communiqués par l'utilisateur le 27 novembre 2026, sur K1 installée,
en chauffage ; heures locales Europe/Paris. Ces observations sont rapportées
sans prétendre avoir réanalysé les trames brutes de cette séquence.

| Événement | Observation |
|---|---|
| Arrêt USB | K1 passe de 17,5 à 0 °C, confirmé à 10:39:31.333 et indépendamment par Modbus. |
| Réactivation | Restauration à 17,5 °C, confirmée à 10:41:51.334 et par Modbus. |
| Nouvel arrêt | Confirmé à 10:43:11.333. |
| Redémarrage ESP32 | À 10:43:42.694 ; premier `0x21` à 10:43:51.236 avec K1 à zéro. Le Climate est OFF et affiche la consigne mémorisée 17,5 °C. |
| Réactivation après redémarrage | Confirmée à 10:45:31.342. |
| Sens inverse Modbus → USB | Arrêt et réactivation correctement reflétés par le Climate, selon l'utilisateur. |

Le mode global et les autres zones sont restés inchangés. La publication
optimiste et la récupération après checksum intermédiaire ont fonctionné.
La persistance est validée après **redémarrage logiciel** ; une coupure
d'alimentation, le refroidissement, les autres zones et installations restent
à valider. L'option expérimentale est supprimée après cette validation ;
l'autorisation d'écriture `allow_writes` reste indépendante.

## Démarrage rapide et feedback utilisateur — validation matérielle

Observations communiquées par l'utilisateur le 27 novembre 2026, sur
l'installation T.One AIR de référence ; heures locales Europe/Paris. Les
trames brutes de cette séquence n'ont pas été réanalysées ici.

| Événement | Observation |
|---|---|
| Premier rapport `0x21` valide | 11:12:31.125. |
| Écritures disponibles | `Writes available` ON et `ready` à 11:12:32.059, soit 934 ms après le premier rapport. |
| Première écriture | K1 de 16 à 16,5 °C, acceptée à 11:12:47.850 et confirmée à 11:12:51.253. |
| Troisième rapport | Reçu à 11:13:11.122, après la confirmation de la première écriture. |
| Restauration | K1 à 16 °C, confirmée à 11:14:11.265. |

Le démarrage rapide est ainsi validé sur cette installation : l'écriture a été
acceptée et confirmée avant le troisième rapport. Une demande COOL incompatible
a été refusée sans transmission USB ni modification du mode global. La
publication optimiste, la sérialisation et la récupération après checksum
intermédiaire ont continué à fonctionner ; aucune régression n'a été observée.

Les messages suivants ont été observés dans `Last message` :

- `Connected. Ready.`
- `Thermostat K1: Request accepted. Waiting for delivery.`
- `Thermostat K1: Sent. Waiting for confirmation.`
- `Thermostat K1: Change confirmed.`
- `Thermostat K1: Not sent. Use Global air mode to select heating or cooling.`

La récupération après une véritable déconnexion et les messages associés,
notamment la progression des trois rapports, restent à valider sur matériel.

## Session IHM de midi — 27 novembre 2026

Les quatre sondes AIR et la post-ventilation sont confirmées par les [trames et relevés](report24-reverse-engineering.md#validation-ihm-complémentaire--27-novembre-midi). Le rapport 0x24 commence à 11:47:11 et revient spontanément à 0x21 à 11:49:31, après environ 2 min 20 s, sans ACK de sortie ni changement de consigne observable. K3 passe de 15,25 à 15,43 °C entre les rapports 0x21 entourant l'excursion : une actualisation des thermostats pourrait expliquer le retour, sans preuve causale. K1 est remis à 16 °C vers 11:55 alors que 0x21 est déjà actif ; ce n'est pas une preuve de transition. K2 et K3 sont OFF. Les écritures redeviennent disponibles dès le retour observé.

Des intervalles d'environ 80 s entre rapports 0x20, avec refus d'ACK20 faute de fraîcheur et disponibilité PAC temporairement OFF, sont observés. Les réceptions de logs parfois groupées et retardées limitent la précision temporelle. Horloges Aldes, iPhone et Home Assistant concordantes en heure d'hiver ; l'IHM affiche toutefois mardi 27 novembre alors que le 27 novembre 2026 est un vendredi. Versions TOP 0x8134 et BOT 0x03 confirmées.


## Acquisitions automatiques — après-midi du 27 novembre 2026

Journal fourni de 14:31 à 14:47 : 47 trames complètes vérifiées en longueur et
checksum (44 × 0x21, 2 × 0x20, 1 × 0x26). ACK25 automatique à 14:32:24.475,
0x26 et ACK26 à 14:32:30, puis retour 0x21. ACK21 à 14:33:31.002 mène à 0x20 ;
ACK20 à 14:33:51.904 est livré après 78 997 ms. À 14:35:10.912, 0x20 précède
0x21 de 8 ms ; écritures disponibles à 14:35:11.748. Deux interruptions reconnues,
aucun nouveau rejet protocolaire après ce retour. Les informations réseau et
identifiants du journal ne sont pas recopiés dans les captures publiques.

La temporisation technique est de quinze minutes depuis le départ, non depuis
le retour : admissibilité dès 14:48:31, après la fin du journal joint. Le départ
ultérieur à 14:48:50 est compatible avec une acquisition énergétique prioritaire
vers 14:47:30–50 suivie du repos d'une minute, mais cette séquence intermédiaire
n'est pas vérifiée faute de journal correspondant.

Compléments rapportés par l'utilisateur, hors du journal brut disponible :
parcours 21 → 22 → 23 → 24 à partir de 14:48:50 ; limites PAC 16–24 °C chauffage,
22–31 °C refroidissement. Premier 24 à 14:49:50, deuxième à 14:50:10 suivi d'une
suspension sans variation K1 envoyée, troisième à 14:50:30. Retour spontané à 21
à 14:50:50, écritures et statut ready à 14:50:51 : 60 s sur 24, excursion 120 s.
K1/K2 restent à 16 °C et K3 OFF. K3 passe de 17,25 à 17,75 °C : compatible avec
l'hypothèse d'actualisation des thermostats, sans preuve causale.

Tous les rapports utiles ont donc été acquis automatiquement sur cette AIR.
Le retour transactionnel K1 de cette implémentation reste non validé matériellement.
Le message de suspension pouvait rester affiché malgré un retour opérationnel.
La branche de retour regroupait plusieurs refus sous un message unique ; le
journal manquant ne permet pas d'isoler un prédicat. La réconciliation ultérieure
est compatible avec un journal enregistré avant refus de soumission. Les
événements pendant commit NVS sont désormais un report de soumission testé,
avec raisons distinctes pour les refus permanents et message de retour normal.

Décision v0.1.0 : 21 permanent, 26 automatique ; technique à la demande. Voir
[acquisition](automatic-acquisition.md) et [inventaire/politique des données](data-policy.md).


## Component cleanup — 27 November 2026

This is a software validation, not a new hardware result. The three Advance
buttons, K6 writes and unchanged-K1 rewrite are removed. K1 ±0.5 °C remain as
manual debug primitives with explicit write permission, fresh same-generation
setting/mode evidence and the applicable effective limits. Their YAML keys are
retained. See [developer tools and HA migration](development.md).

The actual native driver suite runs with detailed tracing both enabled and
disabled. Disabled mode forwards IRQ registration parameters, callback and
return code directly, takes no EP0 snapshots, and retains the same descriptor,
CDC, RX/TX, ZLP, overflow, reset/reconnect and no-replay assertions. Enabled mode
retains the read-only register, original-callback-once and bounded-trace checks.
The component suite checks the four developer/raw combinations, raw RX/TX
visibility, ordinary write bytes/readback and acquisition/return sequences.
Manual K1 tests cover permission refusal, unknown/off mode, stale evidence,
invalid steps, current/target bounds, PAC versus fallback limits, busy state,
reset generations, framing faults, logging delays and timer rollover.

The five acquisition-controller functions were compared with the workspace
snapshot taken before cleanup: their logic is unchanged after accounting for
removed Advance-only guards, shared helper/origin renames and log wording.
The shared K1 session admission is renamed, without changing its implementation.
Persistent return journals, timing, admission, reconciliation and recovery
budgets remain covered by the existing tests. No firmware was uploaded and no
Home Assistant registry/history was changed.

Executed after cleanup: native ASan/UBSan suites passed; 51 YAML validation
cases passed; six ESP32-S3/ESP-IDF builds passed without compiler warnings:
user AQUAAIR example (INFO), all four developer/raw combinations (DEBUG), and
the personal AIR configuration with fictional credentials (DEBUG). The real
personal YAML also passed schema validation. Compilation used an isolated
staging directory and never contacted or uploaded to a device.


## Reported follow-up — manual acquisitions and technical monitoring

The owner reports successful bounded manual-acquisition retries and automatic
monitoring exit with confirmed K1 restoration on the reference T.One AIR.
During monitoring, 17:10:02–17:20:02, K1/K2/K3 temperatures changed from
19.62/18.50/19.00 °C to 19.25/18.37/17.93 °C without an observed spontaneous
0x21 return. The automatic exit changed K1 from 16 to 16.5 °C and restoration
to 16 °C was confirmed. The exact internal update time is unknown; an
event-triggered temperature navigation hypothesis remains unproven. Full raw
logs for this particular session have not been independently inspected here.
The ten-minute client timer starts with the first valid 0x24; it is not a PAC
timeout. See [navigation findings](usb-navigation-findings.md).
