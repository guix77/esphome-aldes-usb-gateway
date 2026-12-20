# Connection checks and troubleshooting

Use this guide if the gateway cannot be installed, is unavailable in Home
Assistant, or cannot communicate with the PAC. The checks apply to T.One AIR and
AquaAIR installations using either Web firmware or a personal ESPHome configuration.

For T.Flow connection precautions and diagnostics, use the [T.Flow guide](tflow.md).
For the experimental read-only InspirAIR Top profile and its hardware limits,
use the [InspirAIR guide](inspirair.md).

## USB connections and power

The recommended board is an ESP32-S3 DevKitC-1 with a WROOM-1 N16R8 module.
Identify its two connectors before connecting anything:

- **COM / USB-UART** connects to a computer for the initial firmware installation.
- **USB / OTG**, the ESP32-S3 native USB port, connects to the PAC's USB port
  using a data cable. It is not the port used for the initial flash.

For the first connection to a T.One AIR or AquaAIR, leave the PAC disconnected
while flashing. Then **switch off the PAC's electrical supply and wait five
minutes**. Disconnect the computer, connect the board's USB/OTG port to the PAC
while the PAC is still off, and restore PAC power. This is currently the only known
procedure that ensures a correct initial state of the PAC's USB host. Check the
PAC clock after restarting it. Subsequent network updates do not require this
shutdown procedure or disconnecting the board.

Use a known-good USB **data** cable and a stable, suitable power arrangement. Do
not connect the computer and PAC as simultaneous power sources without first
checking the board's wiring and power paths. The emulated USB descriptor's power
value does not establish the board's actual consumption or the PAC's available
capacity. Alternative boards and power arrangements require their own electrical
verification. See [installation](installation.md) for the full setup steps.

## Start with the device status

In Home Assistant, open **Settings → Devices & services → ESPHome**, select the
gateway and look at its diagnostic entities. Names can differ if customized.

| Entity | What it tells you |
|---|---|
| **USB mounted** | Whether the gateway currently sees its native USB connection as mounted. It does not by itself prove that PAC data is being received. |
| **Data available** | Whether the gateway has recently received a valid report. It does not by itself mean that zone controls are ready. |
| **Recovery diagnostic** | Automatic recovery summary, disabled by default: latest ACK attempt, TX request/drain outcome, first subsequent report and current wait reason. |
| **Last message** | The latest connection, command or acquisition message, including refusal reasons when available. It can be replaced by a later event. |
| **Active report** | Disabled by default; enable it in the device entity settings. The report currently observed by the gateway; `none` means no active report. |
| **Protocol status** | A technical indication of the current connection or operation state. |
| **Writes available** | Whether a settings request can currently be accepted. This diagnostic is disabled by default in the standard configuration; enable it in the device's entity settings if needed. |
| **Last command result** | The current or last transaction status. It is also disabled by default in the standard configuration. |

The [usage guide](usage.md#check-the-result-of-a-command) explains command
feedback and the difference between **Last message** and **Last command result**.
An unavailable entity in Home Assistant may also mean that Home Assistant cannot
reach the gateway, rather than a failure of that individual sensor.

## The board is not found during installation

1. Make sure the PAC is disconnected and the computer is connected to the board's
   **COM / USB-UART** port, not USB/OTG. Try a known-good USB data cable and port.
2. For the Web installer, use Chrome or Edge on a computer over HTTPS and select
   the board's serial port in the browser. Check the installer for a firmware
   availability message before trying to connect.
3. If using Device Builder, ensure that the computer or host performing the flash
   has access to the serial port. If the Device Builder host cannot access the
   board, download the factory image and use ESPHome Web on the connected computer.
4. If the serial port still does not appear, check the board's power and the
   computer's USB/UART driver. Consult the board manufacturer's instructions for
   entering its flashing mode if necessary.

Follow the [installation guide](installation.md) for the chosen Web or ESPHome
path. A successful flash alone does not establish communication with the PAC.

## The gateway is offline or not discovered

1. Check that the board is powered and that its Wi-Fi network is available. If it
   cannot connect after a personal build, check the Wi-Fi credentials in its YAML
   or secrets.
2. Check that Home Assistant and the gateway can communicate on the local network.
   In Home Assistant, open **Settings → Devices & services → ESPHome**; if the
   gateway is not discovered, add the ESPHome integration using the gateway's IP
   address or hostname.
3. If Home Assistant asks for an encryption key, use the gateway's existing API
   key. A key generated by Home Assistant can be transferred to Device Builder;
   the [adoption guide](installation.md#find-the-existing-api-key) explains how
   to retrieve it if necessary. Do not generate a replacement and assume it is the
   key already stored on the gateway.
4. For Web provisioning, reset an **unprovisioned** board to reopen its ten-minute
   provisioning window. Reinstallation or erasure may remove credentials and
   recovery data: do not erase while a command or restoration is unresolved.

If the whole gateway is offline, its last values in Home Assistant do not establish
its current state. Restore connectivity before using them to decide whether to
send a command.

## The gateway is online but PAC data is missing

1. Check **USB mounted**. If it is off, check that the PAC is powered, the cable
   is a data cable, and it connects the PAC to the board's native **USB / OTG**
   port. Check the power arrangement described above.
2. If **USB mounted** is on but **Data available** is off, the USB connection alone
   has not established that a valid PAC report is being received. Wait for data and
   inspect **Last message** and enable **Active report** if needed. Check the selected model and the
   cable; an unsupported device or a cable that works with a computer is not proof
   of PAC compatibility.
3. If **Data available** is on but commands are refused, wait for
   fresh normal zone data. The gateway may be receiving another report during energy or
   technical acquisition; valid data of any kind does not necessarily make zone
   commands admissible. Inspect **Last message**, **Active report** and, if enabled,
   **Writes available**.
4. If communication remains impossible, including after unplugging and reconnecting
   the gateway, repeat the five-minute PAC shutdown and connection procedure in
   [USB connections and power](#usb-connections-and-power). This is the currently
   tested hardware recovery procedure; it does not guarantee a solution for every
   installation. After restoring power, wait for the connection and fresh readings.
5. If a connection is recovering, let it complete its checks. Persistent errors,
   unstable board power or repeated disconnects require investigation of the cable,
   power and equipment; do not repeatedly restart the PAC or send diagnostic ACKs
   in an attempt to force a report.

The gateway can perform [bounded automatic recovery](architecture.md#recovery-and-update-boundaries).
Temporary retry limits renew automatically; the gateway then waits for fresh PAC
data before trying again. An old recovery budget does not require an NVS erase or
PAC power cycle after updating the firmware. Recovery cannot resolve every USB or
PAC fault. For a persistent problem, collect the context described below.

## A reading is missing, old or unexpected

- **A zone is missing:** check the model, number of configured thermostats and
  K1–K6 mapping in the selected variant or personal YAML. Zero configured zones
  creates no zone entities. Check whether the entity is disabled in Home Assistant.
- **A climate or mode is unknown, or a displayed setting cannot be changed:**
  check that valid data has been received and the ESPHome API is connected.
  Functional entities keep their last valid states during acquisitions or PAC
  communication loss. Commands still require fresh trusted data; check availability,
  report age, write readiness and **Last message**.
- **An energy or cost total remains visible:** it may be the last received value
  rather than a fresh measurement. Standard configurations request energy every
  one hour, subject to other activity. PAC cost values are estimates and may
  decrease after a tariff change.
- **A clock or vacation date looks wrong or is unavailable:** compare the PAC's
  own clock with local time. Web/distribution configurations use the Home Assistant
  timezone; model-package configurations can set `pac_timezone` explicitly. After
  changing the Home Assistant timezone, reload the ESPHome integration. The gateway
  does not set the PAC clock.
- **A technical measurement is unavailable:** check that the developer package is
  installed and that the required technical data is being received. These readings
  start unknown and keep their last valid value after monitoring ends. See [technical readings](usage.md#technical-readings-and-actions).

An external temperature sensor follows its own source. See the [usage guide](usage.md)
for the difference between current readings, retained values and Home Assistant
history.

## A command is refused or its result is uncertain

Read **Last message** first. A request can be refused because current PAC data is
not ready, another operation is in progress, the requested temperature or mode is
not allowed, or storage or connectivity needs attention. Check the reported cause
and wait for current data before trying again. For a zone, choose the correct
**Global air mode** and use a valid whole-degree target. An explicit temperature
can reactivate an individually stopped zone, either alone or with the matching
Heat/Cool mode. See [zone reactivation](usage.md#stop-and-restart-one-zone) for
activation defaults when no target is saved.

If the message says **Sent but not confirmed** or **Delivery uncertain**, check
the physical thermostat or PAC interface before requesting another change. The
gateway does not automatically retry ordinary settings. **Last command result**,
if enabled, can show whether a transaction is waiting for delivery or readback.
See [command feedback](usage.md#check-the-result-of-a-command) for the status
meanings.

If a technical acquisition or K1 restoration is unresolved, check K1 on the
physical thermostat or PAC interface. A confirmed restoration can still be
followed by a return to the temporary target; see the
[passive restoration watch](usage.md#technical-readings-and-actions).
If that warning appears, check and correct the physical thermostat's target;
the gateway does not automatically rewrite it. Do not erase the gateway or interrupt it for
an unrelated test while the operation is unresolved. The Web firmware updater does
not check for a command or acquisition in progress; wait until operations are
complete before starting an update.

## Clock diagnostic

**Clock out of sync** is enabled by default for T.One AIR and AquaAIR. ON means
that the latest valid comparison exceeded 120 seconds; OFF means it did not.
Check the PAC clock on its interface, the existing Home Assistant time source and
`pac_timezone` if it is ON. Enable **Device clock** (disabled by default) to inspect
the reported timestamp. See the [entity catalogue](entities.md#normal-controls-and-readings)
for comparison and retention rules. This diagnostic never sets the PAC clock or
requests another report; a retained state does not establish current synchronization.

## Retrieve startup logs

The T.One (AIR and AquaAIR) and T.Flow developer packages include a
**Replay startup logs** diagnostic button and a DEBUG startup buffer. Compile
and flash with the appropriate developer package enabled, open ESPHome network
logs, then press the button in Home Assistant. Replay is on demand: the native
`Replaying boot logs (... bytes used, ... lines dropped)` message marks its start,
and `=== Startup replay ends ===` marks its end. Connecting to the API does not
trigger it in these profiles.

Replayed lines include `@...ms`, the original time since boot. Capture starts
when the logger starts and stops at the first replay; the same snapshot can be
replayed again until the ESP restarts or loses power. This uses native ESPHome
functionality available since 2026.11.0.

The buffer keeps the first 16 kB and drops new lines once full; the replay
summary reports the dropped count. DEBUG includes enabled raw frame and UART
debug output, which can fill the buffer quickly. Only messages allowed by the
active logger and per-tag levels are captured. Logs preceding logger
initialization and logs from a previous reboot cannot be recovered. Save the
output before rebooting and review it for private information before sharing.
See the [ESPHome logger documentation](https://esphome.io/components/logger/#loggerreplay_boot_logs-action)
for custom capture levels.

## Recovery diagnostic

Navigation ACK logs are emitted after the UART request. `requested_at` is the
monotonic request time and `rx_to_request` measures time from buffered-byte
consumption, not physical USB receipt. Report logs/dumps can appear later because
presentation follows ACK admission; `consumed_at` retains the observation time.
UART submission does not prove bus delivery or that the PAC's receive window was open.

The standard firmware exposes **Recovery diagnostic** without developer mode,
disabled by default. Enable it in the device entity settings before investigating
recovery. **Active report**, **Valid frames**, **Frame errors**, **Recognized report
interruptions** and **Last valid report age** are also available there without
the developer package and default disabled.
It identifies the latest ACK request, local buffer progress, first subsequent
report, wait reason and retries in the current ten-minute budget.
The first automatic ACK of each page in a navigation episode is free; only
revisits consume retries. See the [recovery rules](architecture.md#recovery-and-update-boundaries). `buffers drained; delivery
unknown` never means physical delivery or a page change. Only received reports
establish the observed application state. Retries are charged at `TX requested`;
pre-submission cancellation does not consume a retry.

The summary covers automatic recovery, not manual ACKs or acquisition controls,
and resets on gateway restart. **Last message** provides readable feedback.
`tx_halted_restart_required` means a pending transmission became uncertain:
check PAC settings and explicitly restart before sending another command.
Native bytes already submitted cannot be cancelled by the component and may
arrive late before restart. There is no automatic USB-stack restart.

## Information to include when asking for help

Record the PAC model, board/module, firmware version, installation method, number
of configured thermostats, cable and power arrangement. Include the relevant
diagnostic states, **Recovery diagnostic**, the exact **Last message**, what you
expected and what the PAC interface or physical thermostat showed. State whether a command was sent,
confirmed or uncertain.

Remove Wi-Fi credentials, API keys, network addresses, identifiers and private
information before sharing configuration or logs. For protocol captures and their
limits, follow the [log collection guide](development.md#collect-and-export-a-capture) and [evidence policy](../research/reports/README.md#reproduce-and-contribute-evidence).
