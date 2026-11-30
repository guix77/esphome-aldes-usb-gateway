# Hardware checks and troubleshooting

The reference AIR has completed the [documented trials](../research/validation/validation.md).
This procedure is for a new installation or a focused regression check; it is
not a claim that every stage is pending or that all models were tested.
Reference platform and evidence limits are in [compatibility](compatibility.md).

## Prepare away from the PAC

Record board/module, PAC model and IHM/TOP/BOT firmware, thermostats, cable and
power arrangement. Identify USB/UART separately from native OTG (GPIO19/20).
Use the [installation guide](installation.md) or local standard/developer configurations,
with local ignored secrets. Validate/compile the **current sources**, not an old
`build/artifacts` binary. Initial flashing uses the board's USB/UART connector
with PAC disconnected; subsequent OTA uses Wi-Fi. Confirm API, network logs and
connectivity first. Wi-Fi/API `reboot_timeout: 0s` keeps PAC operation independent
of a client/log subscriber. No desired settings are sent at boot.

For a fully passive capture, use developer/raw logging and DEBUG, settings and
automatic recovery false, **energy_poll_interval: 0 s**, secondary polling false,
and do not press acquisition/ACK/Pong buttons or issue setting commands. Use
the Discovery profile for a passive capture enforced by the USB transport.

## USB and power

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
require repeating this procedure. See the [USB investigations](../research/usb/usb-diagnostics.md).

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

## Passive observations and narrow recovery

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

## Deliberate setting roundtrip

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
creation is not implemented. Individual OFF/restore follows its [specific design](../research/protocol/individual-zone-off-plan.md).

## Interruption and integration checks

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

## Evidence

Retain exact source/build hashes and ESPHome version, sanitized YAML flags,
board/PAC versions, cable/power context, complete timestamped RX/TX, command
submission/completion/readback and independent IHM values. Clearly label reported
versus replayable captures and failures. [Debug tools](development.md) send one
primitive, not a deterministic page selector: ACK24 can lead to Ping4A and Pong
back to 24; neither is a guaranteed21 return. The [navigation record](../research/protocol/usb-navigation-findings.md)
retains successful and failed experiments, including spontaneous transitions.
