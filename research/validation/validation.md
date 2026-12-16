# Software and hardware validation record

Chronological record beginning 24 November 2026. The initial sections describe
software-only work; later sections record AIR hardware trials, owner reports and
community hardware feedback.
Old counts, artifact paths and procedures are historical, **not** final-release
evidence. Current reproducible commands are in [development](../../docs/development.md),
and the current support statement is [compatibility](../../README.md#hardware-and-compatibility).

The first positive community T.Flow hardware feedback (10 December 2026, local
CDC fix) and its limits are retained in the
[T.Flow evidence record](../topics/tflow/README.md#first-community-hardware-feedback--10-december-2026).
The [15 December T.Flow feedback](../topics/tflow/README.md#native-cdc-and-migration-feedback--15-december-2026)
extends that evidence for the same installation.
The [13 December AIR LINE_CODING trial](../topics/usb-enumeration/README.md#line-coding-standardization--13-december-2026)
separately qualifies the initial 115200/8N1 reply, without an observed SET.

## Continuous monitoring on AIR and AquaAIR — 15–16 December 2026

The [supplied complete-log analysis](../captures/technical-monitoring-2026-12-16.json)
corroborates automatic P24 resumption after all 13 periodic returns on the
three-zone AIR and all eight direct returns on arreus's six-zone AquaAIR B.
The [transition record](../topics/report-transitions/README.md#continuous-monitoring-on-air-and-aquaair-1516-december-2026)
owns timings, route details, logging-gap limits and the shared half-hour mechanism
interpretation. These are supplied analysis results from two installations, not
a new local hardware trial or an endurance guarantee. Aarklendoia's reported
heating/DHW sequence remains contextual; its matching complete USB log was not
inspected for this handoff.

Active protocol investigations are closed. Existing evidence and unresolved
limits remain in the topics and report audits; no further capture campaign is
requested. Hardware validation of supported behavior remains separate, including
T.Flow and experimental InspirAIR. Historical Discovery and custom-driver entries
below describe removed implementations, not current installation options.

## ESPHome USB identity — 13 December 2026

The maintainer confirms reception on the reference T.One AIR with ESPHome USB
identity, including after USB identity changes by OTA without restarting the PAC.
The [USB enumeration record](../topics/usb-enumeration/README.md#usb-identity-and-ota-on-tone-air--13-december-2026)
contains the experiment, provenance and qualification limits. Other models remain
to be qualified with the new identity; earlier hardware results below used the
previous identity.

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
| Public capture | Complete112-byte 22 from HACF #505,64+48 framing and checksum; never promoted to report 21 |
| Session | Three-report readiness, stale/page-change invalidation, one pending operation, USB completion distinct from application readback, only post-delivery reports confirming, mismatch/late readback, no automatic settings retry,32-bit timer rollover |
| Recovery | Fresh-page allowlist, per-page reservation, no 21/23/24/4A controls, three 21 readiness, deadline, hourly cap, persisted attempts, interrupted-episode block, no replay after restoration |
| Actual USB driver | Descriptors/string pointers, both interface opens, zero GET_LINE_CODING after SET, line-state/break requests, independent receive copy, immediate rearm, claim/submit/completion errors, exact lengths/ZLP, old-generation deferred rejection, suspend refusal, bounded queue overflow, uninstall/restart without resubmission |
| Actual adapter | Passive startup with no application IN, missing/stale native entity states, independent current temperature absent by default, settings guarded in read-only mode, actual readback publication, suspend during IN cancels the stack, durable reservation before TX, NVS commit failure/corruption blocking TX, checksum fault abort,90 s timeout and three per hour USB restart cap |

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
gate, authentication, TCP/main interaction, USB TX/ZLP/90 s cancellation,
single-send client,20 s/89.5 s completion, disconnect/no-retry and provisioning
storage scenarios. This reuses upstream regression evidence; those TCP and
provisioning services are not included in the new firmware. Neither suite
accessed a PAC. Both clone working trees remained clean afterwards.

The checked-in vectors let the new tests run after deleting or omitting
`.references/`. No test claims that a synthetic report is a private or complete
captured live report 21.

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

At that original software-only stage, remaining acceptance work was the sequence in
[archived hardware procedure](#archived-hardware-validation-procedure): PC enumeration, PAC bus and
power, passive readback, bounded recovery, one reversible command with IHM
confirmation, all zones, optional AquaAIR functions, interruption behavior,
native Home Assistant UI/services and endurance. Later entries below supersede that initial pending status.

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

See [usb-diagnostics.md](../topics/usb-enumeration/README.md) for the compatibility mechanism,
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

## Complete report 21 exposure — 26 November 2026

Compared Alexandre's report 21.py and report_clock.py with all exposed fields.
ECS select/gauge and vacation text were already optional native entities; added
an optional diagnostic timestamp text_sensor for Device clock (time_id required).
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

Firmware compilation evidence is retained in build/validation/report 21-*.log.
No hardware upload or PAC setting change is performed by this task. The invalid
frame reportedly seen at 15:58:12 cannot be diagnosed retroactively without its
raw bytes; the new logs record future rejection reasons and captured content.

Following the user's final scope correction, standalone setpoint number support
was removed from the schema, C++ entities, examples and test HAL. Only climate
entities expose setpoints. The schema suite rejects the old setpoint key.

## Final report 21 configuration — 26 November 2026

Replaced combined Vacation dates with independent vacation_departure and
vacation_return timestamp text sensors (normal category). They share the PAC
clock's ESPTime conversion helper, timezone source, calendar/DST validation,
zero/stale invalidation and unchanged-state suppression. Clear vacation and its
command/guard path are preserved. Ambient temperature sensor schema now sets
state_class measurement without a diagnostic category or climate-source change.

The expanded AquaAIR validation fixture contains: K1–K6, ECS select/gauge, global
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
K2 remained 19C, K3 remained 18C, global Heating Comfort unchanged. Nine valid21
reports after reconnect retained the setting; USB recovery completed without
replaying the command. This validates that hardware write, not its initial
software readback confirmation: after TX_DONE at 23:43:20.613, the adapter stopped
USB at 23:43:20.624 and recorded delivery_unknown_no_retry. No rejected bytes
were available, so report interruption/corruption remains an unproven cause.
The corrected first post-reconnect90-byte 21 has a valid checksum; K1 measured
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

See [raw evidence and byte comparison](../captures/writes-2026-11-27.md).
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
Offset 86 of report 21 remained 0A throughout these trials; its meaning remains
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

## Owner-reported morning observations,27 November2026

Europe/Paris times; supplied observations, not a fresh independent reanalysis of
full raw logs. Vacation26–29 December09:00 decoded FAT/winterUTC correctly.
Clear vacation got valid readback09:05:01.354,60 ms after delivery despite an
intermediate invalid frame; zero-field invalidation is also covered natively.
Monday programA12:00–14:00 changed first word 003E0180→003E3180, other days/programs
unchanged. Off-peak0.207→0.208 by Modbus preceded spontaneous21→22; later HP0.214
and HC0.159 published. Active setback0→2→0°C lagged one report. IHM confirmed
TOP8134/BOT03/IHM195; identifying values are withheld. IHM/Modbus identifiers
differed in four low bits, without a generalized format claim.
ACK23 preceded20; spontaneous24→21 at 09:29:21 after 4 min with unchanged observed
targets is one occurrence, not a fixed timeout. IHM displayed Tuesday27 November
although27 November2026 is Friday; cause unknown, no conversion blamed without evidence.

## Return from 24 and write readiness,27 November

Owner report, no full raw reanalysis here. On startup24, actual K1 18→17.5°C
preceded21; readback10:11:41.311 confirmed despite an intermediate hybrid.
Third21 at 10:12:21.166 then ready10:12:22.140 reflected the then-current initial
stabilization. This alone did not establish fast-start readiness.
A **manual** energy cycle21→26→21 returned10:13:21.168; writes ON/ready10:13:21.700,
532 ms later. Recognized interruption did not revoke stabilization. At that stage
automatic cycles still needed further observation; later entries provide it.

## Cost recalculation after tariff change

Heating changed849.69 EUR for 3147 kWh to 673.67 EUR for 3148 kWh; cooling32.13 EUR
to 25.47 EUR for 119 kWh. Calculations agree with 3147×0.270=849.69,
3148×0.214=673.672,119×0.270=32.13,119×0.214=25.466 rounded to cents.
This supports retroactive cumulative-cost recalculation on this installation,
not a historical bill or a general HP/HC formula for all variants. It motivates
v0.1.0 cost state class `total`; energy remains `total_increasing`.

## Individual OFF: native checks and heating hardware trial

Initial optional implementation was software-tested first: zero masks across all
six zones, mode/restore, untouched global mode, external observations, per-entity
preferences/corruption, failed write then explicit request, mismatch/timeout,
rollback and no replay. Preference doubles do not establish flash power-loss durability.

Owner-reported AIR K1 heating trial,27 November, Europe/Paris:

| Event | Observation |
|---|---|
| USB OFF | 17.5→0°C at 10:39:31.333, independently Modbus confirmed |
| Reactivation | 17.5°C at 10:41:51.334, Modbus confirmed |
| OFF again | Confirmed10:43:11.333 |
| Software restart |10:43:42.694; first 21 at 10:43:51.236 K1 zero, climateOFF with remembered17.5°C |
| Reactivate after restart | Confirmed10:45:31.342 |
| External Modbus→USB | OFF/reactivation correctly reflected, owner report |

Other zones/global mode unchanged; optimistic display and intermediate-checksum
recovery worked. The old experimental option was removed after this check;
The existing transaction guards remain required. Abrupt power loss, cooling and other zones/devices
remain unqualified, unlike the demonstrated software restart.

## Fast startup and feedback hardware check

Owner-reported AIR trial, full raw sequence not independently reanalysed:
first valid21 at 11:12:31.125, writesON/ready11:12:32.059 (934 ms later).
K1 16→16.5 accepted11:12:47.850, confirmed11:12:51.253, **before** third21
at 11:13:11.122. Restore16 confirmed11:14:11.265. Incompatible COOL request was
refused with noUSB TX/global-mode change. Optimistic display, serialization and
checksum recovery continued; no regression observed in this scenario.

Observed Last message values: `Connected. Ready.`,
`Thermostat K1: Request accepted. Waiting for delivery.`,
`Thermostat K1: Sent. Waiting for confirmation.`,
`Thermostat K1: Change confirmed.`,
`Thermostat K1: Not sent. Use Global air mode to select heating or cooling.`
This does not qualify genuine-disconnect three-report recovery/feedback on hardware.

## Noon IHM session,27 November

Four AIR probes and post-ventilation were corroborated against the
[noon corpus](../reports/0x24.md#validation-ihm-complémentaire--27-novembre-midi).
24 began11:47:11 and spontaneously returned21 at 11:49:31 (2min20 s), no exitACK
or observed target change. K3 measured temperature15.25→15.43°C across surrounding21
could fit an update-trigger hypothesis but does not establish causation. K1 reset16
around 11:55 when21 already active is not transition evidence; K2/K3OFF. Writes
became available on observed return. Slow20 intervals around 80 s caused staleACK20
refusals and temporary availability loss; grouped/delayed logs limit exact timings.
Winter clocks agreed; IHM weekday mismatch persisted. TOP0x8134/BOT0x03 confirmed.

## Afternoon automatic acquisitions,27 November

Supplied14:31–14:47 log yielded 47 complete valid frames:44×21,2×20,1×26.
AutomaticACK25 at 14:32:24.475,26/ACK26 at 14:32:30, then21. ACK21 at 14:33:31.002
led20; ACK20 at 14:33:51.904 delivered after 78997 ms. At 14:35:10.912,20 preceded21
by8 ms; writes available14:35:11.748. Two recognized interruptions, no new protocol
rejection after return. Network/identifiers were not copied to public captures.
Technical interval measured15 min from departure, not return; eligible14:48:31,
after supplied log. Later departure14:48:50 could fit priority energy14:47:30–50
then1 min rest, but missing intermediate logs do not verify that sequence.

Owner follow-up outside raw corpus:21→22→23→24 from 14:48:50; limits16–24 heating,
22–31 cooling. First 24 at 14:49:50, second14:50:10 followed by suspension without
K1 TX, third14:50:30. Spontaneous21 at 14:50:50, ready14:50:51:60 s on 24,
120 s excursion. K1/K2=16,K3OFF; K3 measured17.25→17.75°C is compatible with an
update trigger but not proof. Useful reports were acquired automatically on this AIR.
At that historical stage journaled K1 return remained unqualified, later follow-up
below supersedes it. Missing logs prevented isolating the refusal predicate.

A stale suspension message could remain after normal return. USB events during
NVS commit now defer submission with rechecking; permanent refusals have distinct
reasons and normal return clears suspension feedback. These changes are native-tested.
Daily v0.1.0 policy is 21 normal,26 automatic, technical on demand; see
[acquisition](../../docs/architecture.md#acquisition-and-return-to-normal-operation) and [data policy](../../docs/architecture.md#availability-and-persistence).

## Component cleanup — 27 November 2026

This is a software validation, not a new hardware result. The three Advance
buttons, K6 writes and unchanged-K1 rewrite are removed. K1 ±0.5 °C remain as
manual debug primitives with fresh same-generation
setting/mode evidence and the applicable effective limits. Their YAML keys are
retained. See [developer tools and HA migration](../../docs/development.md).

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
timeout. See [report transition findings](../topics/report-transitions/README.md).

## Historical checkpoint before Discovery integration

Release preparation preserves the existing C++ transport/controller behaviour.
Only Python entity metadata changes functionally: cumulative costs are `total`,
energies remain `total_increasing`. The native ASan/UBSan suites passed, including
192 golden commands, 50,000 noisy packets, actual driver with tracing on/off and
adapter safety/acquisition/restoration cases. 55 schema cases and 21 package cases
passed on ESPHome 2026.11.0. All four current-checkout ESP32-S3 builds passed:
AIR/AquaAIR with/without developer tools, including six/sparse zones and external
sensors. The isolated build hashes associate these checks with component sources,
not an older artifact. No device was contacted or uploaded during these checks.

The release checker also verifies 400 complete public capture entries, internal
Markdown links/anchors, 103 entity-key markers, version coherence and private-note
exclusion. These software checks do not create new hardware qualifications.
GitHub workflow execution and **real public-tag resolution** remain gates after
the reviewed sources/tag are published; they are not claimed as already successful.

## Discovery integration and final local checks

The current checkout passed the native ASan/UBSan suites, including the existing
T.One driver/controller tests and independent Discovery tests. Discovery tests
exercise arbitrary payloads, complete 64-byte packets, zero-length packets,
old-generation events, overflow reporting, reset/reconnect and journal isolation.
Application TX is refused both without an authorization define and with conflicting
T.One/Discovery defines. Standard USB control responses remain exercised. JSONL
export tests cover replay duplicates, timestamp rollover, loss records, network-log
exclusion and rejection of truncated payloads.

On ESPHome 2026.11.0, 57 schema cases and 39 package cases passed. Five
current-checkout ESP32-S3/ESP-IDF firmware configurations compiled successfully:
AIR and AquaAIR with and without developer tools, plus passive Discovery. Generated
code checks confirm the intended adapter and compile-time TX policy. These builds
use fictional credentials and record SHA-256 hashes of the validated public sources.

The shared USB trace formatter was compared with its previous implementation:
its body is unchanged. Ten T.One acquisition, write admission, ACK and durable
return methods were also compared with HEAD and are unchanged. This source review
supplements the regression tests; it does not establish hardware equivalence.

The release checker validates 400 complete public capture entries, 32 Markdown
files, 116 entity-key markers, versions, README structure and private-note exclusion.
K7–K10 and report24 bytes 55–56 are documented hypotheses, not HA entities.

No device was contacted, flashed or otherwise written during these checks. Existing
AIR hardware results are retained; at this checkpoint Discovery had **not** been
qualified on hardware or on T.Flow. A targeted check of enumeration, raw capture/export, reconnect and
capture-loss reporting remains necessary before claiming that qualification.
GitHub Actions execution and resolution of the real public release tag also remain
publication checks; local compilation does not satisfy those external checks.

## Standard Web distribution — local software validation

The standard Web configuration was validated on ESPHome 2026.11.0 for fourteen
AIR/AquaAIR variants (0–6 zones). Resolved YAML assertions verify writes enabled,
developer/recovery/secondary polling and temporary K1 return disabled, no technical
acquisition buttons, no credentials/static API key, dynamic HA timezone and TLS
verification. All fourteen Web firmware variants compiled without compiler warnings.
The first variants were rebuilt after the final admission guards; source fingerprints
were compared with the final checkout. The five AIR/AquaAIR/Discovery reference
configurations also compiled without warnings and their source hashes match.

The complete Web artifact check passed: model/zone channels, manifest versions,
factory/app image correspondence, OTA checksums, source fingerprints, project and
dependency license notices, and current site files. The browser UI was checked
locally both with missing artifacts (installation unavailable) and with generated
AIR/AquaAIR manifests (correct version/zone selection and Connect button). No serial
connection or browser flash was attempted. GitHub Pages has not been deployed.

The native ASan/UBSan suites at that time included an update admission adapter.
That adapter was subsequently removed; those admission checks do not describe the
current HTTP updater. The interrupted K1 journal tests remain applicable.

The installed ESPHome time.cpp and posix_tz.cpp passed a separate native conversion
test covering UTC, winter/summer dates, the spring gap, the autumn repeated hour
(standard-time interpretation), and replacement of timezone rules at runtime. The
component suite verifies timestamps remain unavailable with an invalid time source.
Explicit-timezone packages retain their existing configuration.

The 57 component-schema cases and 39 existing package cases passed, as did all
fourteen Web policy cases. Release checks passed for 400 complete captures, 33
Markdown files and 117 entity keys; Python syntax and whitespace checks passed.

These are software results only. First Wi-Fi/API provisioning on two real boards,
individual keys, credential preservation through Web-to-adopted configuration
changes, interrupted Aldes operations, reconnect behaviour and the actual PAC
session still require targeted hardware qualification. No device
was contacted or flashed. Public-tag resolution and GitHub Actions execution remain
external publication checks.


## Discovery: owner-reported T.One AIR hardware observation

The owner reports that Discovery was tested on the reference T.One AIR, with
regular frame reception and functioning diagnostics. The report does not include
a raw capture, exact test date or separate evidence for every counter, export,
reconnect or loss scenario. It does not establish hardware qualification on T.Flow
or other equipment.

## Historical developer tools and Home Assistant migration

The following notes preserve the developer-tool removal and entity migration record. They describe the changes at that development checkpoint, not a current migration requirement for every installation.

### Retired tools

Remove these YAML blocks; they are no longer accepted:

- `navigation_test`, `advance_page22`, `advance_page23`.
- `rewrite_current_setpoint`.
- `experimental_k6_16`, `experimental_k6_zero`.

Advance 0x22/0x23 sent the same bytes as the corresponding ACK with different
freshness/repetition guards. Advance 0x21 added an old multi-step 0x21/0x20
navigation experiment. Its separate state machine has been removed; individual
ACKs remain for research and functional sequences belong to the acquisition
controller. No artificial Advance coverage for 0x20–0x28 is added.

K6's zero action sent zero rather than restoring an observed original value.
The unchanged-K1 rewrite could not establish causation from an already-equal
readback. Historical observations and capture fixtures remain in the protocol
and validation documents; those notes do not describe currently supported tools.

### Home Assistant migration

Names use sentence case, including after `Debug`, while preserving acronyms and
technical references such as USB, CDC, PAC, ACK, DHW, K1 and 0x4A. Unknown mappings
retain `(unconfirmed)`. No `Debug` prefix is added to the five user actions.
Entity YAML keys, explicit ESPHome IDs, diagnostic indices and the device name
are preserved. These are distinct from the name-derived native API identity.

The installed ESPHome 2026.11 implementation computes the entity object-ID hash
from `sanitize(snake_case(name))`; `snake_case` replaces spaces and lowercases.
A casing-only rename therefore preserves that hash. Adding `Debug`, inserting
`0x` or adding descriptive words changes it. An explicit YAML `id` does not
freeze the name-derived hash. The standard entity schema has no `object_id`
override; this component does not patch ESPHome's private identity machinery.

| Previous reference name | New reference name | Name-derived identity |
|---|---|---|
| `Indoor Fan Speed` | `Indoor fan speed` | Preserved |
| `Dhw Energy` | `DHW energy` | Preserved |
| `ACK 0x20` … `ACK 0x28` | `Debug ACK 0x20` … `Debug ACK 0x28` | Changes; the old 0x24 suffix `experimental` is also removed |
| `Pong 0x13` | `Debug pong 0x13` | Changes |
| `Experimental K1 +0.5 C` / `-0.5 C` | `Debug K1 +0.5 °C` / `-0.5 °C` | Changes |
| `Reconnect USB`, `Reset USB stack`, `Restart ESPHome` | Corresponding `Debug reconnect/reset/restart …` names | Changes |
| `Program A` … `Program D` | `Debug program A raw schedule` … `D` | Changes |
| `Report 21 age`, `Report 21 fresh` | `Report 0x21 age`, `Report 0x21 fresh` | Changes |
| `GET LINE CODING` and other CDC counters | `USB CDC get line coding requests`, etc. | Changes |
| The five user action names | Unchanged | Preserved |

Before a future firmware update, record enabled developer entities and their HA
entity IDs. For renamed identities, inspect newly discovered entities and update
cards, automations and explicit Recorder rules that reference old IDs. Preserve
old registry/history entries until their references have been reviewed; no
registry deletion, history purge or HA write is performed by this cleanup.
Disabled-by-default changes do not disable entities already enabled in HA.
The K1–K6 climate names are unchanged, preserving their name-based preference
identity and remembered nonzero settings.

Air-mode option strings also change to sentence case, e.g. `Heating Comfort` →
`Heating comfort`, `Heating Program A` → `Heating program A`. Their numeric
protocol indices are unchanged. Update automations comparing or selecting these
literal strings. Valve-routing labels likewise use `Domestic hot water` and
`Safety standby`; stable protocol/status tokens are not renamed.


The following write and readiness notes are preserved as a historical development checkpoint. For current behavior consult the architecture and entity references; for evidence use the linked hardware records.

## Write validation and availability update

The owner validated the read-only entities on AIR after OTA, and the energy
loop twice, including increasing energy/cost values. Package energy polling is
15 min; periodic technical polling is disabled in the daily reference configuration. Native tests remain separate from the hardware write evidence recorded below.

Settings writes keep the observed masked88-byte template: only the targeted
setpoint/mode or vacation dates change. No RX frame is copied into a write.
AIR rejects ECS writes; AquaAIR accepts configured ECS entities. Valid22 bounds, bound persistent cache, optional YAML limits and finally
mode-specific Aldes fallback are applied, with half-degree steps. USB completion only starts readback
waiting; only a newer matching21 can confirm the setting. Consultations and
writes are serialized; no automatic retry occurs on uncertain delivery.

The former unchanged-K1 rewrite and experimental K6 write tools have been
retired, along with the three Advance buttons. Manual Debug K1 ±0.5 °C remain
available with fresh K1 evidence and mode-specific
effective limits. See [current developer tools](../../docs/development.md) for their guards
and the distinction between elementary commands and acquisition orchestration.
Historical experiments below retain their original observations.

USB mounted, recent valid PAC communication, fresh21, and write readiness
are separate diagnostics. Report age is now labelled Report 21 age; last valid
report age includes secondary pages. Valid communication never bypasses the
21 readiness requirement for writing.

A spontaneous 24→21 return with unchanged observed setpoints has now been
reported after about 13 min 40 s (see the hardware validation). Its trigger and
repeatability remain unknown, including the possibility of a same-value internal
notification. Earlier spontaneous setpoint changes also predate the USB gateway.
No automatic navigation or corrective heuristic is justified by this occurrence.

## Write readiness and diagnostic refinements after the 27 November trials

A clean initial connection earns session-local transport stabilization on its
first valid fresh21 report. A genuine transport fault, disconnect or subsequent
USB reset revokes it and requires three fresh21 reports.
After normal navigation, it survives valid secondary reports and recognized
interruptions: the first new valid, fresh21 restores write availability. A
secondary page never itself authorizes a write. The separate recovery readiness and its budgets retain
their three-report rule. Admission is also snapshotted across a settings write,
so a matching readback can restore aptitude after an isolated checksum rejection.
The rejected frame is never accepted or repaired: TX_DONE and a newer, valid,
matching21 are still required.

The initial enumeration reset is distinguished from later USB resets. Native
tests exercise this distinction. Fast startup and a confirmed write before the
third report were validated on the reference hardware; recovery after an actual
disconnect remains to be validated. See the [hardware record](validation.md#fast-startup-and-feedback-hardware-check).
No configuration option changes these rules.

Only one checksum rejection after TX_DONE qualifies for fast restoration. A
second rejection, another framing fault, stale origin report, timeout, transport
fault, reset or disconnect revokes eligibility. A secondary report during a
pending write revokes pending restoration eligibility; it cannot confirm a
write. A recognized interruption is not treated as a transport fault. The
energy loop finishes on the first fresh21 after its return command, while the
normal transaction and USB-idle guards continue to apply. No retry or command
replay is added, and write aptitude does not reset recovery budgets or blocks.

Writes available, actual settings admission, and Protocol status use a shared
readiness predicate covering write enable, persistence, live USB/generation,
queued events, shutdown/reset/reconnect, freshness and all concurrent operations.
`ready` means writes are available, including through the readback aptitude;
while pending, status is `usb_pending` or `awaiting_readback`. Active manual or
energy transactions report `protocol_transaction`. `Last command result` still
reports application confirmation separately. Ordinary diagnostics retain their
one-second cadence; age publication does not delay them.

Diagnostic counters are cumulative since boot and do not change frame acceptance:

| YAML key / entity name | Meaning |
|---|---|
| `invalid_frames` / Invalid frames | Existing aggregate, invalid + truncated, including recognized interruptions. Key, name and entity generation remain unchanged to preserve HA identity/history. |
| `recognized_interruptions` / Recognized report interruptions | Partial reports replaced by a complete, length/terminator/checksum-valid frame at a USB packet boundary. |
| `frame_errors` / Frame errors | Existing aggregate minus recognized interruptions: checksum, framing and incomplete-frame errors. |

The captured energy/write sequence therefore yields5 /2 /3 respectively. An
unverified prefix or mere header resemblance never counts as a recognized
interruption. Existing rejected-frame logs, validation and resynchronization
rules remain in effect.

Report 21 age (`report_age`) and Last valid report age (`last_report_age`) are
sampled for publication initially and at most once per10 seconds thereafter,
including diagnostic publications triggered by buttons/settings requests.
Unchanged values are suppressed as before. Internal clocks, the60-second
freshness threshold, transaction deadlines and binary availability checks are
unchanged; age display can lag the internal state by up to one sampling period.
All elapsed-time calculations retain unsigned rollover handling.

The owner subsequently validated successive K2 and K3 writes, rapid readiness,
the two error counters and 10-second age publication on the T.One AIR. See the
[hardware results](validation.md#hardware-validation-of-successive-writes-and-diagnostics).
Hardware validation of the recognized-interruption counter remains pending a
future energy cycle.


The noon27 November session corroborates four AIR probes and a spontaneous
24→21 return without an established cause, plus roughly80 s report 20 intervals;
see [validation](validation.md#noon-ihm-session27-november). Grouped log timestamps
do not guarantee actual receive times.


## Archived hardware validation procedure

The following procedure is preserved as a research record. It may describe earlier preparation or controls; use the current installation, troubleshooting and developer guides for present-day procedures.

### Prepare away from the PAC

Record board/module, PAC model and IHM/TOP/BOT firmware, thermostats, cable and
power arrangement. Identify USB/UART separately from native OTG (GPIO19/20).
Use the [installation guide](../../docs/installation.md) or local standard/developer configurations,
with local ignored secrets. Validate/compile the **current sources**, not an old
`build/artifacts` binary. Initial flashing uses the board's USB/UART connector
with PAC disconnected; subsequent OTA uses Wi-Fi. Confirm API, network logs and
connectivity first. Wi-Fi/API `reboot_timeout: 0s` keeps PAC operation independent
of a client/log subscriber. No desired settings are sent at boot.

For a fully passive capture, use developer/raw logging and DEBUG, settings and
automatic recovery false, **energy_poll_interval: 0 s**, secondary polling false,
and do not press acquisition/ACK/Pong buttons or issue setting commands. Use
the then-available passive capture profile (since removed).

### USB and power

A PC-host enumeration check may compare `usb_descriptors.h`: VID/PID0483:5740,
67-byte configuration, no IAD, bulk OUT01/IN81 at 64 bytes and interrupt82/8 bytes.
GET_LINE_CODING returns seven zeros even after SET. A PC may bind a CDC serial
driver; no report 21 is expected there and arbitrary serial traffic is not useful.
PC enumeration establishes only compatibility with that host, not the PAC.
Detailed logs cover control requests and lifecycle events, not every electrical
ACK/NAK; use a USB analyzer for bus-level conclusions.

For the first connection on **T.One AIR and AquaAIR**, **switch off the PAC’s
electrical supply, wait 5 minutes, connect the ESP32-S3 native OTG port to the
PAC’s USB port, then restore power to the PAC**. This is currently the only known
procedure that ensures a correct initial state of the PAC’s USB host. Subsequent
OTA updates leave the PAC powered on and the gateway connected; they do not
require repeating this procedure. See the [USB investigations](../topics/usb-enumeration/README.md).

Connect the PAC host to native OTG with a known-good data cable. Check supply
stability through ESP32 boot/Wi-Fi peaks. The cloned descriptor advertises100 mA
and self-powered; it does not measure real board consumption or PAC capacity.
No external USB host shield, VBUS monitor or extra PCB is required by the reference
design, but alternative boards/power paths need electrical verification. Avoid
unverified simultaneous supplies. USB suspend is treated as unmounted to avoid a
misleading bus-powered state without VBUS sensing.

If no requests arrive, check port, cable, power and the initial five-minute
shutdown/connection sequence above. Upstream issue3 reports an AquaAIR requiring
PAC startup for enumeration; HACF612 reports cable-specific failure. These
observations do not establish the underlying host/device cause. Follow the PAC’s
shutdown/start procedure and check its clock afterward. The gateway never
power-cycles the PAC.

### Passive observations and narrow recovery

Inspect mounted state, RX packets, complete frames, errors/queue loss, active page
and ages. Compare zone mapping and global mode with IHM. A quiet bus alone does
not prove an ESP32 write fault. Stop diagnosis at persistent RX loss, brownout or
teardown failure rather than expanding retries.

If known startup pages repeat, `automatic_recovery: true` permits only bounded
fresh20/25/26/27/28 recovery controls while settings remain false. Reservations
persist; repeated ESP32 restarts do not renew them. Unsupported23/24/4A stop
this narrow recovery; use the acquisition guide for a deliberate authorized
excursion, not a guessed reset/ACK sequence. A fresh21 restores normal observation;
clean-start writing and recovery stabilization have different readiness rules.

### Deliberate setting roundtrip

After stable readings, explicitly enable writes. Choose one reversible in-range
half-degree target and record the original. Submit once, then distinguish:

1. `usb_pending`: accepted request display may be optimistic; real reports remain separate.
2. `awaiting_readback`: USB delivered, not yet application confirmation.
3. `confirmed_by_readback`: newer matching21 after USB completion.
4. Independent IHM/thermostat confirmation, followed by a separate explicit restore.

Nonmatching observations never falsely confirm. Failure/expiry rolls the display
back to real values, then normal freshness rules apply. USB receipt waits90 s;
readback60 s. USB timeout stops the stack and leaves delivery unknown; a bounded
restart may follow30 s later, never replaying the setting. Inspect actual IHM state
before any new request. Observe untargeted zones/modes as well as the chosen field.
Global Air mode affects all rooms. ECS needs separate AquaAIR qualification.
Vacation clear is only appropriate when the owner wants those dates removed;
creation is not implemented. Individual OFF/restore follows its [specific design](../../docs/usage.md#stop-and-restart-one-zone).

### Interruption and integration checks

Confirm API/log disconnection does not interrupt USB. At an appropriate time,
check board restart, cable reconnect and Wi-Fi loss, preserving evidence of
budgets, invalidation and absence of replay. Do not interrupt an unresolved K1
restoration to perform an unrelated test. Native HA clients may display both
HEAT/COOL due to static traits; incompatible requests are refused. No vent opening,
fan mode or climate action is invented.

Live21/24 stale values should become unavailable within 60 s;24 also invalidates
immediately on another page/exit. This differs from retained energy/configuration
observations. Compare IHM readings with their actual time and source, not a flat
HA statistic assumed to be a new measurement. Long-run power/memory/cadence
observations qualify that installation only.

### Evidence

Retain exact source/build hashes and ESPHome version, sanitized YAML flags,
board/PAC versions, cable/power context, complete timestamped RX/TX, command
submission/completion/readback and independent IHM values. Clearly label reported
versus replayable captures and failures. [Debug tools](../../docs/development.md) send one
primitive, not a deterministic page selector: ACK24 can lead to Ping4A and Pong
back to 24; neither is a guaranteed21 return. The [report transition record](../topics/report-transitions/README.md)
retains successful and failed experiments, including spontaneous transitions.

## User-command queue hardware validation — 3 December 2026

The owner completed a supervised campaign on the reference **T.One AIR with three
zones, K1–K3, no ECS**, using the local queue/control-retention implementation.
The exact tested firmware/build hash and an independent Modbus recording were
not supplied. This qualifies the observed installation and scenarios; it is not
AquaAIR, cooling, K4–K6 or general USB timing qualification. The
[selected captures and chronology](../captures/README.md#user-command-queue-3-december-2026)
link a normalized corpus with complete frames, partial excerpts and their limits.

| Scenario | Hardware result |
|---|---|
| Rapid same-zone changes | Three K1 requests, two writes. The waiting intermediate 17 °C intention was replaced by 17.5 °C; the already submitted 16.5 °C transaction completed first. |
| Multizone serialization | Validated with near-immediate successive completions and approximately 20-second host-paced delivery. The fast selected excerpt spans 79 ms between three confirmations, without its initial submission timestamps. |
| Energy excursion with requests | `0x26` residence 20.063 s. All three zones accepted 16 °C requests during acquisition, with first setting TX after valid return to `0x21`; all three confirmed. |
| Control usability during energy | Validated by the owner; the traces show three requests accepted during `0x26`. They do not independently record uninterrupted visual availability or retention expiration. |
| Global mode followed by zones | Heating comfort → Heating eco, then three zone targets. Four confirmations span 153 ms from first to last, after an initial mode delivery wait of roughly ten seconds. |
| Physical change after confirmation | K2 confirmed at 18 °C, later observed/published at physical 19 °C and preserved across three further reports, approximately 60 s. No stale correction was observed. |
| Isolated checksum mismatch / recognized interruption | Successful readback despite the known rejected-checksum pattern; energy sequence includes two recognized interrupted prefixes without abandoning the transactions. No invalid frame is accepted or repaired. |
| Automatic resend / untimely recovery | None observed by the owner in these trials. Selected excerpts are not a complete negative audit of all USB activity. |

**Important boundary:** the physical change was first observed after the queued
K2 request had already completed. No still-waiting conflicting intention existed
at that point, so these captures do **not** validate hardware cancellation of
such an intention. That path remains covered by automated tests, as do expiry,
USB discontinuity, uncertain results and protection of independent zones. Do not
upgrade software coverage into a hardware claim. No new K1 journal/restoration
experiment or queued vacation/DHW trial is established by this campaign.

At the `737e028` checkpoint, two separate follow-ups remained: optimistic display
for intentions still waiting, and explicit HA reactivation of an individually off
zone with no saved nonzero target. The K3 sample demonstrates the original refusal.
Subsequent implementation and validation are recorded below and in
[TODO](../../TODO.md#user-command-reliability). Existing half-degree, mode/limit,
external-change and no-replay guards remain in force.

The public evidence retains 37 distinct payloads, with `0x21` vacation/clock bytes
masked and original checksum syndromes preserved. Rejected frames retain `0xCE`;
two prefixes remain incomplete. Native adapter replay checks four captured
sequences and the actual outgoing bytes; corpus validation checks fixture
provenance and recorded timeline arithmetic. See the capture notes for selected
versus complete evidence and the two simulated startup stabilization reports.
The implementation's native suite and seven reference ESP32-S3 builds were
validated on the same component/package sources; pre-commit checks re-run native
replay, corpus/documentation/release consistency and confirm those source hashes.
No firmware version bump, release, tag or device upload accompanies this commit.

## Queued settings optimistic display — 3 December 2026

The owner reports completed hardware validation of the optimistic-display
follow-up on the reference **T.One AIR with three zones**:

| Scenario | Hardware result |
|---|---|
| Waiting target | Latest accepted target displayed immediately. |
| Waiting-intention replacement | New intention displayed without an intermediate visual rollback. |
| Multizone display | Optimistic targets and thermostat modes validated across the three zones. |
| Periodic energy acquisition | Optimistic display validated while settings wait during acquisition. |

These are owner-reported visual/functional results. They supplement the original
queue campaign above; no new capture was requested for this documentation update.
Cancellation, expiry and failure rollback remain covered by automated tests and
are not newly hardware-qualified by this report. These results do not extend
qualification to cooling, K4–K6 or AquaAIR/DHW mode selects.

This fix's component, header and test sources match the prepared optimistic-display
patch. Existing native ASan/UBSan, protocol-vector and capture-corpus results are
reused; documenting this report does not rerun compilations or tests. No release,
tag or push accompanies this update.

## Zone reactivation — 3 December 2026

The owner reports completed reactivation trials on the same reference
**T.One AIR with three zones**:

| Scenario | Validation |
|---|---|
| Reactivation restoring a remembered target | Hardware validated. |
| Reactivation by directly changing an off thermostat's temperature | Hardware validated. |
| Reactivation strictly without any remembered target | Automated tests only; not hardware-qualified by these trials. |
| Combined mode + explicit temperature call | Automated tests only; not hardware-qualified by these trials. |

Direct temperature reactivation does not establish that the tested thermostat
had no remembered target. The earlier K3 refusal in the queue campaign is not
reclassified as a successful no-memory trial. Compatible confirmed targets still
support guarded restoration; no fallback temperature is invented. Mode/limit,
observation-only confirmation and no-replay safeguards are unchanged.

This record uses the owner's results and the existing automated validation
identified above. No new capture, compilation or test run was needed; the
corresponding component and test sources are unchanged from the prepared patches.
No release, tag or push accompanies these two fixes.

## Heating setback — 3 December 2026

On T.One AIR, the owner reports several successive Heating eco/Heating comfort
alternations with unchanged zone setpoints. Report `0x21` offsets 75–76 read
`C8 00` in Eco (UInt16 LE 200, 2 °C) and `00 00` in Comfort (0 °C). The update
was sometimes delayed by one `0x21` report. These controlled observations
corroborate Aldes' documented 2 °C Eco reduction, as reported by the owner.

This qualifies the AIR field interpretation for Eco/Comfort. AquaAIR, programmed
modes and cooling behavior remain unqualified. The new standard **Heating setback**
entity replaces developer `unknown_75_76`, publishes the observed UInt16 /100 in
°C, is read-only, Diagnostic and disabled by default, including in Web profiles.
It uses ordinary P21 availability, without energy-cycle measurement retention.
The PAC applies the setback; climate targets and acquisition behavior are unchanged.
The owner subsequently confirmed hardware validation of the standard Heating
setback entity on AIR. Before committing, its presentation was aligned with other
temperature sensors using `mdi:thermometer` and `accuracy_decimals: 1`. These are
presentation-only adjustments: decoding remains UInt16 LE /100, without internal
rounding; Diagnostic category and disabled-by-default status are preserved.
Existing native decoding/availability tests are reused, with targeted schema and
entity-generation checks for the presentation change. AquaAIR, programmed modes
and cooling remain unqualified. See the [report analysis](../reports/0x21.md#heating-setback-at-7576).
No release, tag or push accompanies this feature.

Separately, offset 86 of report `0x21` has also been observed at `0x0B` (11).
This additional observation receives no interpretation or entity mapping.

## First community hardware validation: Hugz, six-zone reading — 4 December 2026

Source: [Hugz's HACF post #11](https://forum.hacf.fr/t/esphome-aldes-usb-gateway-piloter-les-appareils-aldes-en-local-avec-un-esp32-s3/86295/11),
4 December 2026. This is the first community hardware validation of this ESP32-S3
port, complementing the maintainer's three-zone AIR installation.

Hugz reports successful installation and USB operation on the first attempt.
His Home Assistant screenshots show the entities, including six climates and
six PAC temperature sensors for K1–K6. The maintainer accepts this feedback as
validation of T.One AIR with six thermostats. The exact PAC reference and
PAC/gateway firmware versions are not specified.

Hugz also flags the half-degree control step, prompting the change to a 1 °C
target step described in [usage](../../docs/usage.md#zones-and-global-air-mode).

## AquaAIR field feedback — 6 December 2026

**Owner-reported hardware validation of this gateway v0.3.2**, without raw logs
available for independent replay. Source: field account supplied to the maintainer
in the [AIR/AquaAIR discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/1)
context and [K1 issue #6](https://github.com/guix77/esphome-aldes-usb-gateway/issues/6).
This covers one T.One AquaAIR with DHW, five thermostats K1–K5, IHM 197,
TOP 8136, BOT 03; ESP32-S3 DevKitC-1 N16R8 in an enclosure with external antenna,
ESPHome YAML/Docker 2026.11.0, AquaAIR profile and developer package enabled.
The IHM used single tariff 0.150 EUR/kWh.

| Observed comparison | Reported result and validation limit |
|---|---|
| Enumeration and passive traffic | Protocol ready, active `0x21`, writes available, no frame or USB errors reported. This does not validate every write. |
| Device clock | PAC initially one hour ahead, still on summer time. Manual correction on IHM brought gateway clock into agreement. No USB time write validated. |
| Zone temperatures | Within 0.5 °C of independent Netatmo probes in each room; K4 updates explicitly confirmed. The IHM does not display measured zone temperatures. This does not validate zone target writes or additional zones. |
| DHW Off/On/Boost from HA | Each owner-commanded mode read back in about 20 seconds and agreed with IHM. This does not qualify queued contention/expiry cases. |
| DHW gauge | HA 24% matched approximately a quarter bar; 100% after overnight heating. No volume or temperature equivalence inferred. |
| Energy and costs | Energy counters matched integer IHM readings to within 1; reported costs equalled energy × 0.150 EUR/kWh. No independent raw tariff acquisition or historical period validation. |
| Active heating setback | HA 0.0 °C while configured IHM “Réduit mode ECO” was 2.0 °C, no active schedule. Consistent with applied versus configured setback; no AquaAIR Eco transition validation. |
| K1 targets | Half-degree and integer changes reportedly falsely confirmed. After the 22 → 21 °C request, the hand icon disappeared while the IHM still showed 22 °C; see [issue #6](https://github.com/guix77/esphome-aldes-usb-gateway/issues/6). The later raw-log follow-up below distinguishes transient readback from lasting application. |
| Developer acquisitions | `0x22` refused by the AquaAIR temporary-return guard. Technical `0x24` button had no visible message/change; active report stayed `0x21` and technical probes stayed unknown. Versions, tariffs and min/max remained unknown, with effective built-in limits. No acquisition or probe validation. |
| Unknown fields at heating idle, full tank, no DHW production | `unknown_21_83 = 2`, `unknown_21_86 = 9`; blocks 25–32 and 65–72 all zero. No meaning or transition inferred. |

The IHM also showed household composition 4 and anti-legionella Off, and offered
an anode reset. These observations do not identify their USB fields or commands.

**v0.3.3 follow-up with local developer components:** Edtech's
[issue #6 report](https://github.com/guix77/esphome-aldes-usb-gateway/issues/6#issuecomment-7458098270)
and [discussion update](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/1#discussioncomment-20181905)
supersede the earlier lack of acquisition evidence above. The discussion reports
flashing v0.3.3 at 13:58; its clock labels below are reproduced as supplied,
without assuming a timezone or merging them with the issue's UTC timeline. The
[attached raw log](https://github.com/user-attachments/files/35938281/aldes-issue.log)
covers the technical acquisition return; its [selected normalized frames and events](../captures/tone-field-evidence-2026-12.json) are retained locally in the repository. The separate ordinary HA changes and
IHM/thermostat observations below are owner-reported, not independently captured.

| Observed comparison | Result and validation limit |
|---|---|
| Whole-degree enforcement | The owner reports rejection of 21.5 °C with “Not sent. Choose a valid temperature.” and no transmission to the PAC. Ordinary HA K1 changes 21 → 22 → 21 °C worked at 13:06–13:07 UTC; this does not establish reliability for all command sequences. |
| Active heating setback | The owner accepts 0.0 °C as the applied setback with no active schedule, distinct from the IHM's configured 2.0 °C Eco setback. This resolves the reported discrepancy, not AquaAIR Eco-transition validation. |
| Report `0x22` | Acquisition succeeded. Peak tariff 0.150 EUR/kWh matched the IHM; off-peak read 0.120 EUR/kWh on a single-tariff installation, without independent confirmation of that value's origin or use. Reported heating limits were 16–24 °C and cooling limits 22–31 °C. TOP/BOTTOM versions remained unknown; `0x20` acquisition is not validated by this result. |
| Technical acquisition and temperatures | Acquisition of `0x24` succeeded. The complete frame at 13:15:30 UTC carries tank top/bottom and outside readings reported as 49.8/47.8/4.5 °C. The discussion corroborates the tank readings and clarifies that the IHM displayed outside as 4 °C. It also reports exchanger 8.4 °C, gas 30.3 °C, compressor outlet 31.6 °C and fan 0 as coherent, without independent IHM comparisons for those additional fields. This does not validate all technical fields. |
| Acquisition latency and intermediate reports | In the discussion, the `0x24` button press at 14:10:56 was followed by `0x22`, then `0x21`, then `0x24` at 14:12:50 (114 seconds). This is an owner-reported sequence, not a raw capture proving which controls or retries caused each transition, nor a fixed PAC delay. |
| Return to normal reports | After the automatic temporary K1 write to 20 °C, a valid `0x21` read back that target and the gateway sent restoration to 21 °C. An interrupted frame still contained 20 °C, followed by a valid `0x21` at 21 °C. Thus navigation `0x24 → 0x21` occurred; it does not establish lasting restoration or neutral navigation. |
| Restoration persistence and manual correction | Two complete valid `0x21` reports read K1 = 21 °C at 13:16:10 and 13:16:30 UTC, followed by 20 °C at 13:16:50, without a new gateway setpoint command in the log. The owner saw 20 °C on the IHM without the hand/manual-override icon and corrected K1 to 21 °C on the room thermostat. Matching readbacks therefore do not establish lasting application. The delayed-reversion bug investigation remains in [issue #9](https://github.com/guix77/esphome-aldes-usb-gateway/issues/9). |
| Hourly energy acquisition and HA availability | At each reported xx:43:30 acquisition, `0x21` sensors became unknown in HA for about 20 seconds. The owner describes about 15 seconds before the `0x26` acknowledgement was sent and an interrupted `0x21` at the transition. No additional raw energy-cycle log is supplied with this update; the report does not identify which entities were affected or establish a failure of retained climate/mode controls. |
| DHW gauge | The owner reports 25-percentage-point steps, including 100 → 75 at 12:19 after drawing water. This is observed display behavior, not proof of a universal resolution or a calibrated tank volume. |
| Unknown fields during water draw | `unknown_21_83` remained 2 during the draw. `unknown_21_86` changed 9 → 10 at 13:23, with no apparent association to DHW or outside temperature. A recharge/heating-to-DHW transition capture was planned, but no result was supplied; water draw alone does not establish a routing transition. At the time neither field was identified; byte 83 is now [household composition](../reports/0x21.md#household-composition-at-83). |

**Unconfirmed explanations:** reassertion by the room thermostat or IHM, and the
same mechanism causing the earlier v0.3.2 22 → 21 °C failure, are the owner's
hypotheses. Closely spaced temporary/restoration writes are another hypothesis,
not an established cause. The icon observation does not identify which device
changed the target. No supplied hardware result validates the subsequent
60-second pre-restoration hold or passive post-restoration watch. The suggestion
that the unused off-peak tariff is retained in PAC memory is also a hypothesis;
its display does not establish billing behavior on a single-tariff installation.

### AquaAIR overnight capture — 6–7 December 2026

Source: [Edtech's overnight report in issue #6](https://github.com/guix77/esphome-aldes-usb-gateway/issues/6#issuecomment-7476395841)
and supplied `aldes-aquaair-night-sample.log`, selected original lines from
`aldes-nuit-v0.3.3.log.gz`. The [selected normalized corpus](../captures/tone-field-evidence-2026-12.json)
preserves the sample's useful frames and energy timing events, with source digests
and the [redaction/scope policy](../captures/README.md#selected-airaquaair-field-evidence-67-december-2026).
The sample contains 16 independently reconstructed,
length/framing/checksum-valid frames: 12 P21, one P22 and three P26. The supplied
whole-file summary reports 4,105 P21 frames, 24 energy requests/returns and 96
P21 frames in 01:23–01:54 UTC; those totals were not independently recomputed
from the sample. The source includes v0.3.2 before reflash, notably the byte-86
transition. Times below are UTC; omitted excerpts are not continuous observation.

| Useful evidence | Observation and limit |
|---|---|
| P21 83/86 | Byte 86 changes 9 → 10 between 12:22:50 and 12:23:10 on 6 December, with unchanged targets/modes/gauge in the bracketing frames. Byte 83 remains 2. During the reported recharge, the sample retains (83,86) = (2,10); the whole-file summary reports this pair in all 96 interval frames. This contradicts straightforward use of these bytes as live Air/ECS routing labels on this installation, without establishing their actual meanings or the cause of the increment. |
| P22 39–40 | The 13:11:10 frame contains `C8 00` = 200. Its initial comparison with a configured Eco setback did not establish a mapping; the later [configuration comparison](../reports/0x22.md#public-hst-comparison) favors candidate `DebitInter`. The captured raw value is unchanged. |
| ECS gauge | Sample sequence: 24 before recharge, then 25 at 01:24:09, 50 at 01:35:49, 25 at 01:38:49, 50 at 01:41:29, 75 at 01:43:49 and 100 at 01:53:49. The gauge is neither restricted to exact multiples of 25 nor monotonic during this recharge; no volume calibration or physical cause of the decrease is inferred. |
| Cumulative energy | P26 at 01:01, 02:01 and 03:01 gives ECS 870 → 871 → 872 kWh and cost 130.500 → 130.650 → 130.800 EUR; cooling/heating stay 462/2553 kWh. This supports the implemented ECS counter/cost association and 0.150 EUR per added kWh in this interval, not a universal billing formula or historical block dates. |
| Normal energy cycles | Sample A: ACK25 entry about 4 ms, ACK26 submission about 5 s later, USB delivery 14,919 ms later. Sample B: ACK25 delivery 19,842 ms, ACK26 delivery about 5 ms. Both return to valid P21 about 20 s after the initial request; interrupted prefixes precede valid frames. The owner reports 16 A / 8 B cycles. Timing supports host-polling dependence but does not establish that changing ACK pacing would improve it. |
| Other fields and scheduling | All sample P21 bytes 33–52 are zero; the supplied summary reports this for all 4,105 frames. The owner reports hourly acquisition phase changing after reflash and subsequent roughly 20-second shifts. This is consistent with the controller's elapsed-time/readiness scheduling, not a PAC wall-clock appointment. |

A later developer-research excerpt from the same compressed source supplies
64 complete records, all independently framing/checksum-checked: 28 selected P21,
one P22, two identical P23, all nine P24 and all 24 P26. The retained
[research sequence](../captures/tone-field-evidence-2026-12.json) adds only the
needed P21 endpoints, P24 series and P26 chronology, reusing earlier payloads.
Full-file constancy of the three new P21 Unknowns remains an attributed 4,105-frame
result; [P21 limits](../reports/0x21.md#entities-and-remaining-hypotheses),
[P24 dependencies](../reports/0x24.md#aquaair-nine-frame-series-6-december-2026)
and [energy-block updates](../topics/energy-history/README.md#aquaair-block-updates-67-december-2026)
are maintained in their respective analyses. The source reports compressed-log
SHA-256 `9ef09b21e7254016c63a6fa445ec011330d0e7bb27255d20d64bde41fc292879`;
this digest is supplied provenance, not independently checked against the full log.

The report identifies temporary HA unavailability of P21 measurement sensors
and Unknowns while climates/mode controls already had bounded display retention.
The extension of that same retention to P21 telemetry is a software change;
this older capture does not hardware-validate the extension or the new Unknown
entities. For the later nominal AquaAIR delayed-restoration evidence, see the
[v0.4.0 sample](#aquaair-v040-validation-sample--78-december-2026).

## AIR K1 restoration — 7 December 2026

Local hardware run on the three-zone T.One AIR, ESPHome 2026.11.0, project
v0.3.3 with local experimental changes. Source: user-supplied filtered excerpt
`aldes-air-k1-restoration-2026-12-07.log`, 08:02:16–08:05:36 UTC. Its 12 complete
RX frames have valid lengths, framing and checksums; their
[normalized payloads and selected timing events](../captures/tone-field-evidence-2026-12.json)
are retained with source provenance. This is not a full capture.

| Useful evidence (UTC) | Observation |
|---|---|
| 08:02:16–08:02:36 | `0x24` K1 = 16 °C; automatic temporary write to 17 °C, followed by valid `0x21` K1 = 17 °C (`A4 06`, bytes 13–14). An interrupted `0x24` precedes that valid report. |
| 08:02:36–08:03:56 | Five matching temporary-target reports span about 80 seconds before the restoration write. The report near 60 seconds is slightly before the threshold; the next report permits restoration. This satisfies the 60-second minimum, not a programmed 80-second delay. |
| 08:03:56–08:05:36 | Restoration to 16 °C is confirmed by valid `0x21` (`40 06`), with writes available and status ready. Six reports including confirmation retain 16 °C for about 100 seconds, spanning the passive watch without observed reversion. |

The owner confirms this AIR test succeeded. It validates the nominal delayed
return/restoration on this AIR installation, not the warning-on-reversion path.
The later [v0.4.0 sample](#aquaair-v040-validation-sample--78-december-2026)
supports the nominal path on AquaAIR. Unknown 0x21 86 is recorded in its
[existing history](../reports/0x21.md#reported-chronology-and-passive-history).


## AquaAIR v0.4.0 validation sample — 7–8 December 2026

Source: owner-supplied `aldes-aquaair-v0.4.0-validation-sample.log`, attributed
to Edtech/Aarklendoia, selected lines of `aldes-v0.4.0-redacted.log.gz`.
[Capture provenance and retained excerpts](../captures/README.md#aquaair-v040-selection-78-december-2026)
record the independently computed sample digest and attributed upstream digest.
All 70 supplied full-frame records independently pass length/framing/checksum
checks: 45 P21, 22 P26 and one each P22/P23/P24. This is one five-zone AquaAIR
field capture, not a new hardware experiment or family-wide qualification.
The source labels the run v0.4.0 and says two P21 precede OTA; no version banner
is supplied. Whole-file totals of 38,260 lines, 3,909 valid frames (3,883 P21)
and 1,820 post-restoration P21 are source-reported, not recomputed here.
Times below are UTC; midnight advances to 8 December.

### Delayed K1 restoration: nominal path supported by raw readbacks

| Time, 7 December UTC | Observed evidence |
|---|---|
| 21:47:09.885 | Valid technical P24 with all five targets at 21 °C. |
| 21:47:18.439 → 21:47:30.014 | Automatic temporary K1 = 2000 request followed by valid P21 K1 = 20 °C. |
| 21:47:30.014–21:48:49.855 | Five complete matching P21 at 20 °C span **79.841 s**. The report at 21:48:29.860 is only 59.846 s after the first; restoration follows the next report. This meets the minimum 60 s hold, rather than implying an 80 s policy. |
| 21:48:49.879 → 21:48:49.910 | Restoration request to 2100, then valid P21 K1 = 21 °C, 31 ms later; this is request-to-readback, not a measured USB-completion delay. Completion message and writes ON at 21:48:50.014. |
| 21:49:09.849–21:50:29.857 | Five subsequent valid P21 retain 21 °C, extending 99.947 s beyond restoration confirmation and spanning the 60 s passive watch. K2–K5 stay 21 °C in all selected temporary/restored readbacks. |
| 21:55:09.851 and 07:55:29.380 next day | Selected later readbacks still show 21 °C; last is 10 h 6 min 39.470 s after confirmation. The source reports every one of 1,820 post-restoration P21 at 21 °C; omitted records cannot be independently checked. |

This supports the **nominal delayed-restoration path on this AquaAIR**, including
persistence across the watch in sampled readbacks. It does not prove that the
underlying reversion cause is identified or permanently fixed, qualify every
acquisition, or exercise the warning-on-reversion path. There is no new independent
thermostat/IHM override-icon comparison. Keep the bug investigation in [issue #9](https://github.com/guix77/esphome-aldes-usb-gateway/issues/9);
this section records field evidence, not a parallel bug chronology.

### P21 energy-display retention: validated behavior and capture scope

The 14:21 cycle is the discriminating supplied example: last valid P21 at
14:21:29.211, ACK25 submitted 29.393, USB completion after 19,804 ms,
P26 at 14:21:49.221, ACK26 submitted 49.247 and delivered after 19,949 ms,
then valid P21 at 14:22:09.229. P21-to-P21 gap is **40.018 s**. Writes are
OFF at 14:21:29.495 and ON at 14:22:09.311. This validates the observed
21→26→21 transport/guard recovery for this cycle, separately from sensor display.
The earlier cycle at 10:21 has a fast ACK25 delivery (4 ms) and ACK26 submission
about 5 s later, but its destination-return event is not selected.

No P21 sensor unavailable/NaN events or continuous HA availability series are
included. Absence of such events in a selection cannot establish uninterrupted
P21 display, Unknown retention or a frozen clock. In particular PAC clock bytes
are redacted in the retained corpus. These are limits of independent reproduction
from this selection, not an outstanding request to revalidate the nominal fix.

**Maintainer confirmation, 8 December 2026:** both v0.4.0 fixes, delayed K1
restoration and bounded P21 display retention during normal energy cycles, are
validated. This confirmation is distinct from the raw evidence retained above;
no additional HA history or hardware run was supplied with it. The fixes are not
changed or reopened for v0.4.1. Source/cycle expiry, fault cancellation and the
warning-on-reversion path remain separate edge-case coverage, not failures of
the validated nominal behavior.

Technical field candidates are assessed in the [P24 analysis](../reports/0x24.md#aquaair-active-sample-7-december-2026-candidate-identities);
P21 unknowns in the [P21 analysis](../reports/0x21.md#v040-aquaair-follow-up-78-december-2026),
and block chronology in the [energy investigation](../topics/energy-history/README.md#aquaair-follow-up-78-december-2026).

## AquaAIR v0.4.1 validation sample — 8–9 December 2026

Source: Aarklendoia/Edtech’s supplied sample of `aldes-v0.4.1-redacted.log.gz`,
covering selected UTC intervals from 8 December 07:55 to 9 December 08:10.
[Provenance, hashes and retained evidence](../captures/README.md#aquaair-v041-selection-89-december-2026)
record the independently matched sample digest and reported upstream gzip digest.
Only the local sample was inspected; the linked GitHub discussion was not opened.
This concerns the same reported five-zone AquaAIR, not a new independent model
qualification. OTA completion is logged at **15:02:04.261 UTC on 8 December**;
reboot follows at 15:02:04.365. The owner confirms v0.4.1 afterward via HA, but
no post-reboot version banner is supplied. The pre-OTA portion is reported v0.4.0.

| Scope | Independently checked from the sample | Supplied full-source analysis / limits |
|---|---|---|
| Frames | 83 complete P21 and 25 complete P26; all pass framing, length, terminator and checksum checks. | 42,552 lines, 4,359 complete P21 and 25 P26, all complete RAW valid. The full gzip was not supplied. |
| Receive discontinuities | 28 recognized packet-boundary interruptions and one 64-byte incomplete-frame timeout. | These counts also appear in the full-source summary; equality does not prove there are no omitted events. A separate trailing excerpt fragment is not a PAC error. |
| Unknowns/gauge | Byte-86 bracket, byte 83 = 2 in all 83 supplied P21, and selected gauge transitions including 24. | Full-population counts/constancy and 853 consecutively unchanged gauge values remain attributed; see [P21 analysis](../reports/0x21.md#v041-aquaair-follow-up-89-december-2026). |
| Energy payloads | All 25 P26 decoded; seven-block diversities [1,1,1,1,1,4,18]. | No new independent IHM reading, accounting period or tariff experiment; see [energy research](../topics/energy-history/README.md#aquaair-follow-up-89-december-2026). |

### Normal energy acquisition and P21 display scope

All 25 supplied cycles retain `21 → ACK25 → 26 → ACK26 → 21`, complete P21/P26
bytes, both ACK transmissions, USB completion messages and observed-return events.
Seven occur before the OTA and eighteen afterward. This strengthens hardware
validation of the normal energy controller on this AquaAIR across the two reported
versions; it does not qualify every navigation or failure path.

Submission of ACK25 to the ACK26 **observed-report message** is **9.867–39.977 s**.
Using the subsequent `RX page=0x21` line instead gives **9.871–39.986 s**; these
are distinct software-log timestamps, not inconsistent USB measurements. Logged
ACK25 completion durations are **3–19,966 ms**, and ACK26 **3–19,965 ms**, each
across 25 controls. No PAC processing-time guarantee follows from USB completion.
The owner additionally reports no interruption of P21 sensors in Home Assistant.
That is user feedback: the selected logs do not independently supply continuous
HA availability or Recorder history. The already validated nominal display fix
is not reopened, and no functional controller change follows from this sample.

### Passive recovery after an incomplete P21

| 8 December UTC | Retained evidence |
|---|---|
| 18:12:50.377 | Incomplete-frame timeout; rejected preview is 64 bytes of P21 (RAW preview logged at .386). |
| 18:12:50.485 | `recovery_blocked`, writes OFF; data also becomes unavailable. |
| 18:13:18.883 | First subsequent complete valid P21; feedback reports 1 of 3 checks. |
| 18:13:38.868 | Second complete valid P21; 2 of 3 checks. |
| 18:13:58.869 | Third complete valid P21. |
| 18:13:58.975 | `ready`, writes ON after restored-connection feedback. |

The contiguous supplied incident excerpt was inspected for all ACK and settings
transmissions; none appears. The public corpus retains its complete protocol
selection and original/sample line references, without unrelated climate/clock
publications. This supports **passive three-report recovery after this incident
on owner-confirmed v0.4.1**. It is not hardware validation of v0.4.2’s new active
ACK recovery, nor proof of electrical USB silence or recovery from every fault.

### Queued Air commands: pre-OTA v0.4.0

| 8 December UTC | Retained evidence |
|---|---|
| 13:41:25.105 | Complete settings command requests Air Off; Air byte 81 = 0. |
| 13:41:27.835 | Heating comfort is reported queued while the first command remains in progress. |
| 13:41:29.245 | Matching new P21 confirms Off; the retained valid frame has Air = 0. |
| 13:41:29.259 | Second complete settings command requests Heating comfort; Air byte 81 = 1. |
| 13:41:49.249 | Matching new P21 confirms Heating comfort; the retained valid frame has Air = 1. |

USB completion alone is not the confirmation: both settings are matched by later
valid P21. This supports waiting and serialized transmission of two ordinary Air
commands on this AquaAIR. It occurs **before the OTA**, so it must not be presented
as a v0.4.1-only trial. There is no demonstrated replacement/coalescing of multiple
still-unsent intentions, and provisional climate displays are not PAC readbacks.
The existing queue and firmware are unchanged.


## Automatic recovery lockups resolved — v0.4.2

**Maintainer confirmation received on 10 December 2026:** community feedback
confirms that v0.4.2 resolves the reported automatic-recovery lockups.

This is community field feedback relayed by the maintainer. No additional raw
logs or per-scenario timeline accompanied the confirmation; exhaustive startup
and transport-fault coverage remain outside its scope.

## AquaAIR ECS and navigation handoff, 10 December 2026

Completed analysis supplied for arreus (Yanis), T.One AquaAIR 6, gateway v0.4.1.
No new hardware test, original-log reanalysis or discussion review was performed.
Input provenance, reported population counts and selected verbatim fixtures are
in the [capture index](../captures/README.md#aquaair-ecs-handoff-10-december-2026).

The [P24 comparison](../reports/0x24.md#aquaair-ecs-comparison-10-december-2026)
adds independently labeled, approximately timed IHM corroboration of existing
probe/frequency mappings, signed pressure evidence and actual valve angles;
target roles are inferred from leading USB values. This validates the supplied
v0.4.1 observations, not an installed v0.4.3 decoder or every model/operating state.
The internal-state word remains raw; no fan, room-damper, Temp_HP or compressor
outlet identity is independently established here.

The [evening navigation record](../topics/report-transitions/README.md#aquaair-evening-navigation-10-december-2026)
provides another reported matching-P21 confirmation of temporary K1 and restoration
on this AquaAIR. It does not establish a neutral return or deterministic ACK route.
The [shared P20/P22 slice](../reports/0x20.md#shared-aquaair-configuration-slice-10-december-2026)
and [ECS gauge feedback](../reports/0x21.md#aquaair-ecs-gauge-feedback-10-december-2026)
retain their single-installation and calibration limits. No navigation, climate,
gauge or AIR semantic change follows from this handoff.

## AquaAIR native CDC confirmation — 15 December 2026

Aarklendoia (five zones) and arreus (six zones) confirm v0.6.0 with native CDC.
See the [transport record and limits](../topics/usb-enumeration/README.md#aquaair-native-cdc-feedback--15-december-2026)
for the community provenance and unqualified cases. These confirmations do not
validate the subsequent optimized-return or continuous-monitoring features;
the later [monitoring record](#continuous-monitoring-on-air-and-aquaair--1516-december-2026)
provides separate scoped evidence.
