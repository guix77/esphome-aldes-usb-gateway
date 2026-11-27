# Progressive hardware validation

No stage below has been performed on ESP32/PAC hardware. Software tests and
builds are recorded separately in [validation](validation.md). The target is
ESP32-S3-WROOM-1-N16R8 on a DevKitC-1, with a T.One AIR and three configured
zones. Do not infer AquaAIR support from a T.One AIR-only trial.

## 1. Prepare and flash away from the PAC

Record the exact board/module, PAC model, IHM/TOP/BOT versions, configured
zones and cable. Identify the USB/UART connector and the separate native
OTG connector. GPIO19/20 must remain dedicated to USB.

Fill `examples/secrets.yaml` and build with
`./scripts/compile.sh --secrets examples/secrets.yaml`. Keep:

```yaml
developer_mode: true
allow_writes: false
automatic_recovery: false
raw_logging: true
```

Flash `build/artifacts/firmware.factory.bin` at address 0 using the board's
USB/UART programming connector and ESPHome/esptool. OTA subsequently uses
`firmware.ota.bin` over Wi-Fi. The default build-only binaries contain fake
credentials; recompile with the actual secrets before this stage.

Confirm Wi-Fi, encrypted native API discovery, network logs and OTA before
connecting the PAC. The gateway should stay running without an API client or
log subscriber (`reboot_timeout: 0s` on Wi-Fi/API). No desired settings are
restored after reboot. Initial measurement entities should be unavailable.

## 2. Inspect USB enumeration on a PC

Connect the board's **native** OTG connector to a PC USB host. Compare its USB
device/configuration/string descriptors with `usb_descriptors.h` and the
HACF #505 capture. Expected 0483:5740,67-byte configuration, no IAD, OUT01/IN81
bulk64 and interrupt82/8. Check zero GET_LINE_CODING, including after any
SET_LINE_CODING. CDC diagnostic counters and USB mounted should change.

The PC is not a PAC: receiving no report21 there is expected. Operating systems
may attempt CDC requests or bind a serial driver. Do not use a serial terminal
to send arbitrary bytes. Enumeration on PC establishes descriptor compatibility
with that host only, not PAC compatibility.

Enumeration diagnostics now include actual control SETUPs (including the
descriptor requests) and mount/unmount/suspend/resume. See
[USB diagnostics](usb-diagnostics.md) for the Reconnect USB button and counters.
For packet-level comparison, use a USB protocol capture or analyzer: these
firmware logs do not capture every USB ACK/NAK or prove electrical bus behavior.

## 3. Connect to the PAC, passively

Disconnect the PC after programming. Connect only the PAC host port to the
board's native OTG connector, using a short known-good data cable. This is the
intended one-cable power/data arrangement. No extra PCB, USB host shield or
external VBUS monitor is part of the design.

Observe network logs and these diagnostics: USB mounted, GET_LINE_CODING,
RX packets, valid/invalid frames, USB errors, queue overflows, active page and
report age. The passive configuration must not log a settings or recovery
submission, including if an HA control is pressed: it must report rejection.

Do not interpret a quiet bus as proof of an ESP32 write bug. Issue #3 reports
an AquaAIR that enumerated only at PAC startup; HACF #612 reports cable-related
failure. If no requests ever arrive, first verify the native connector, cable
and supply. If a PAC restart is necessary, choose a suitable maintenance
window and follow its normal shutdown/start procedure. The issue reports
loss of PAC clock at power cut; check the IHM time afterwards. Power cycling
is a human installation step, never a gateway action.

Record supply stability during ESP32 boot/Wi-Fi activity. The cloned USB
descriptor advertises100 mA and self-powered, like the ConnectBox; that does
not establish the board's real current consumption or PAC port capacity.
One-cable reliability, brownouts and cable voltage drop must be measured.

## 4. Enable bounded report recovery, still without settings

If only known startup pages repeat, enable `automatic_recovery: true` while
keeping writes disabled. Rebuild/OTA. The only permitted
automatic IN frames are the five controls in [protocol](protocol.md).

Check an actual fresh complete page precedes each control, only one attempt
occurs on each page, and no frames are transmitted after 21 becomes active.
Three fresh 21 reports should produce `ready_read_only`. Compare all three
zone setpoints and the global mode with the IHM. Change one value on the IHM
and check its independent appearance in the gateway. Repeat for each zone
to establish K1/K2/K3 room mapping.

If recovery reaches23,24,4A or another unsupported page, or reports
`recovery_blocked`, preserve logs and stop at diagnosis. There is no generic
safe page-exit command in this project. Do not invent one or enable a settings
write merely to escape a page. Repeated reboots do not erase reservations.

Stop on rising RX errors/queue loss or unstable enumeration. Check cable,
power and actual USB capture before extending timings or retries. A component
failure during USB shutdown requires investigation of pending delivery before
resuming a test.

## 5. First explicit settings roundtrip

Only after passive readings are stable, set:

```yaml
allow_writes: true
automatic_recovery: true
```

Choose one reversible setpoint change inside the IHM's valid range. Record the
original value. Make **one** HA request and watch:

1. `usb_pending`: the accepted value appears immediately in HA; actual PAC
   observations and protocol diagnostics remain independent.
2. `awaiting_readback`: the requested value remains displayed; receipt completed,
   but this is not application confirmation.
3. A later complete21 with the exact requested value: `confirmed_by_readback`.
4. Verify the IHM/physical thermostat independently; then restore the original
   setting with a separate request and verify its own readback.

If the value rounds or differs, retain the actual observation separately and
leave the command awaiting readback until its deadline. On failure or expiry,
verify rollback to the latest real value, followed by normal freshness handling.
A 90 s USB timeout uninstalls the stack, leaves delivery
unknown and schedules a bounded restart after30s. A 60 s readback timeout ends
as `unconfirmed_no_retry`. Neither automatically repeats the setting. Confirm
the real IHM state before making a new explicit request after uncertainty.

Test each zone individually and verify all other setpoints/modes remain
unchanged. Only then test global air mode transitions, with awareness that they
affect **every room**. Confirm programs separately on the intended firmware.
For an AquaAIR, test ECS transitions/gauge in a separate recorded session.
Test vacation clear only when an occupant intentionally wants an existing
vacation removed. No zone OFF or vacation creation is offered.

## 6. Verify integration, interruptions and endurance

In Home Assistant, verify target-only zone climates, global mode mirroring,
setpoint services, candidate labels, explicit missing states and optional
independent temperature sensors. Some dashboards/voice clients assume a zone
can turn itself off; validate the actual intended frontend before exposing it
to automations. No louver opening or heating action is reported.

Confirm stale values disappear after60s, without a false OFF publication. Test
API/log client disconnection first: USB/protocol operation must continue.
Then, at a suitable time, test board reboot, cable disconnect/reconnect,
controlled PAC restart and Wi-Fi interruption. Check budgets survive reboot,
old values are not reused, and no settings are replayed. The PAC may require
manual enumeration at startup; no software-only guarantee is made.

Observe at least an overnight run: supply, uptime, memory, report cadence,
recovery count, duplicate submissions and setpoint persistence. Candidate
temperature validation needs IHM/independent thermometer comparison in every
zone, including startup and actual heating/cooling. Do not infer damper position
or physical zone shutdown from a setpoint value.

Capture experimental pages only when naturally received. An energy value seen
once at boot is an old sample; it must not become continuous HA telemetry.
Do not leave21 to test speculative polling during this acceptance sequence.

## Evidence to retain

Save the source/binary hashes from `build/artifacts/build-report.json`, exact
YAML flags (without secrets), board/PAC versions, cable and power observations,
timestamped frame/control traces, requested/observed/IHM values, unmodified
fields and recovery reservations. Mark each result as PC enumeration, ESP32/PAC
USB receipt, report readback or physical/IHM confirmation. Successful software
simulation remains a separate category.

## Observed spontaneous report transition

On the user's PAC, a valid report 0x22 was followed about 20 seconds later
by report 0x21 without an intervening visible application TX. This is one
observation, not a guaranteed transition or a command to request 0x21.
Manual advance buttons refuse concurrent transfers and repeat requests while
the same page remains active; a newly observed different page permits a later
attempt when the relevant page returns. Unknown delivery is not retried.

## Manual ACK experiments

Diagnostic-only ACK buttons send one selected 8-byte control on any fresh
valid active report. ACK 24 is extrapolated and experimental. A transaction
waits for USB delivery and a subsequent report, with a 5-second minimum
interval between manually initiated experiments and no automatic follow-up.
Observed on this installation: 41/21 was followed by 20, 22 or 23; 40/20 by
21 or 22; 42/22 by 21, 23 or 24; 43/23 by 24. These observations do not
prove whether the controls are acknowledgements or page selectors.

## Observed Ping after ACK 24

On the user's PAC, ACK 24 was delivered and followed by the exact 7-byte
Ping FA FD 07 FF 4A FE BB, repeated every 10 seconds. A manual diagnostic
button can send FD FA 07 FF 13 FE F2 after a fresh matching Ping. Its effect
and the next report are not yet validated; no automatic Pong is sent.
