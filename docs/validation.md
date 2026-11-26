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
Endpoint control and DMA behavior still require real USB traffic.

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
