# Experimental T.Flow telemetry and controls

Share trial results in the [T.Flow discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2).

`profile: TFLOW` receives the known 77-byte Aldes T.Flow report, logs raw USB
events and exposes community-decoded values through ESPHome's native Home
Assistant API. A first positive community hardware report covers one B200-FAN
T.Flow Hygro+ 200 L with a local CDC fix. It does not establish universal model
or firmware compatibility or hardware validation of the integrated patch. See
the [hardware evidence and limits](../research/topics/tflow/README.md#first-community-hardware-feedback--10-december-2026).

Native temperature and mode commands are experimental and **not hardware-validated
on this ESP32-S3 gateway**. They require explicit user actions and fresh telemetry.
There is no startup command, automatic restoration, periodic TX, report request,
application ACK/Pong, debug command or retry after error. No command or duration
is persisted in NVS. Standard USB enumeration and CDC responses remain enabled:
the heater is the host and the gateway emulates a USB device, not an electrical
tap. T.Flow retains the seven `SET_LINE_CODING` bytes at ACK and returns them in
`GET_LINE_CODING`; T.One and Discovery keep returning seven zeros.

## Install from an experimental checkout

Use a complete checkout containing this profile, ESPHome **2026.11.0** or newer,
and the project's ESP32-S3 DevKitC-1 N16R8 / ESP-IDF configuration. T.Flow uses
the checkout-based reference below and is not a Web installer variant.

[tflow.yaml](../tflow.yaml) is the local development configuration.
[firmware/tflow.yaml](../firmware/tflow.yaml) is a checkout-based
user reference with relative paths to the component and package: keep it in that
checkout instead of copying the file alone into Device Builder. Both use
[packages/tflow.yaml](../packages/tflow.yaml). Do not combine with
T.One, Discovery, `tone-common.yaml` or `tone-developer.yaml`.

Create an ignored root `tflow.local.yaml` for personal settings:

```yaml
packages:
  device: !include tflow.yaml
  # Optional: expose the eight additional raw diagnostics.
  # developer: !include packages/tflow-developer.yaml
substitutions:
  device_name: aldes-tflow
```

Put `wifi_ssid`, `wifi_password` and a unique `api_encryption_key` in private
`secrets.yaml` next to the top-level configuration, following
[secrets.yaml.example](../secrets.yaml.example). From the checkout root:

```sh
docker compose run --rm esphome config tflow.local.yaml
docker compose run --rm esphome compile tflow.local.yaml
```

These commands do not upload. For an agreed hardware trial, flash through the
board's **COM / USB-UART** port with the equipment disconnected. The separate
USB/OTG port and GPIO19/20 are reserved for the heater. Determine cable, power
paths and connection/shutdown procedure from that T.Flow's documentation; the
T.One procedure has not been qualified for T.Flow. Check power arrangements
before connecting simultaneous sources.

DEBUG logging is required. Collect network logs privately using the
[Discovery collection/export workflow](discovery.md#collect-and-export-a-capture).
The same `CAPTURE`/`CAPTURE_LOSS` formats and
[extract-discovery.py](../scripts/extract-discovery.py) work for T.Flow. Unknown
payloads, ZLPs and old-generation events are logged before decoding filters.
Boot-log replay duplicates are preserved by the exporter. Logs are bounded,
collection can lose data, and no persistent capture archive exists on the board.

## Model and integrated ventilation

One component and [main package](../packages/tflow.yaml) support four
compile-time combinations. Set substitutions in the private override:

```yaml
substitutions:
  model: HYGRO_PLUS
  integrated_vmc: 'true'
```

Defaults match Benjamin's B200-FAN Hygro+ with integrated ventilation. Choose
`model: NANO` for Nano and/or `integrated_vmc: 'false'` without integrated VMC.
This selects entities and command bounds; it does not establish hardware
compatibility. No automatic model identification field is known. A firmware
change requires regeneration and installation; no runtime model detection occurs.
With VMC enabled, the package includes ventilation temperature, speed, flow,
energy and filter wear. With VMC disabled, these entities are omitted; configuring
them manually is rejected. Flow has no confirmed physical unit.

## Native commands

The main package includes these entities without a separate enable option:

| Entity | Behavior |
|---|---|
| `target_temperature` | Number, 0.5 °C steps; Hygro+ 45–65 °C, Nano 50–65 °C |
| `operating_mode` | Select: Auto, Boost, Comfort, Vacation |
| `comfort_days` | Local duration draft, initially 1 day |
| `vacation_days` | Local duration draft, initially 2 days |
| `diagnostics.last_command` | Local acceptance, USB delivery, telemetry confirmation or failure |

Set the duration **before** selecting Comfort or Vacation. Drafts accept whole
values 1–254 days; their effective acceptance by the heater is unvalidated.
Changing a draft sends nothing and does not change an already submitted command.
00 and FF are reserved. The display's unlimited duration (-1) is unavailable
because its USB encoding is unknown. A matching mode cannot confirm a duration.

Commands require a mounted, idle, healthy transport, no undrained USB events,
and a valid report no older than 60 seconds. Only one transaction is accepted
at a time; additional requests are rejected rather than queued. Accepted requests
immediately update the Number/Select optimistically. The separate observed
setpoint and raw mode sensors continue to reflect actual telemetry. Reports
received before delivery or still showing the old value do not undo optimism.

The result distinguishes local acceptance from successful USB delivery and
application readback. The confirmation deadline is 30 seconds **after USB
delivery**; a separate 30-second delivery timeout bounds deferred/armed requests.
Only a complete post-delivery report can confirm the requested field. Temperature
readback uses `report[8] / 2 - 20`, unlike TX's `temperature * 2`. The provisional
mode mapping is `report[6] & 7`: 1 Auto, 2 Boost, 3 Comfort, 4 Vacation, inferred
from the community encoder. Unknown codes remain available in `heating_mode_code`
and leave the Select unknown; they are not coerced into a known mode. Mode
readback is provisional and never confirms days. The official notice describes
Boost returning automatically to Auto; ordinary telemetry updates reflect that.

Failure or timeout ends the transaction and resynchronizes controls to valid
observed telemetry, or makes them unknown if transport trust is lost. No command
is resent. Deferred TX rejects changed generation, RX/rearm/overflow/reset counters
or an expired lifetime. If cancellation still owns a USB transfer, the controller
is stopped and enumeration restarted with a new mount required, so a later host
poll cannot deliver the abandoned request. There is no application recovery or
restoration command. T.One behavior and Discovery's TX prohibition are unchanged.

## Telemetry

Existing readings remain available: observed ECS setpoint, tank top/bottom,
heat-pump and evaporator temperatures, PAC electrical power, experimental energy
counters, raw mode/level/software version and request/feedback indicators.
Level 0–3 is not a percentage; software version is two hexadecimal characters.
Resistance active is supposed logical feedback, not a validated physical
measurement. PAC request uses mask `0x30`, whose individual bits remain
unqualified. PAC active accepts only byte 27 codes `00` (active) and `FF`
(stopped); other codes become unknown.

Energy counters are interpreted as W·min divided by 60000. Total includes VMC,
PAC and resistance; hot-water energy includes PAC and resistance. Raw 32-bit
counters are summed in 64 bits before conversion. Display precision is three
decimals; final ESPHome states have standard float precision. No state class is
assigned until counter reset/rollover semantics are observed, so these default
counters are not yet eligible for the HA Energy dashboard. No costs, daily
counters, persistent correction or historical readings are synthesized.

The optional [developer package](../packages/tflow-developer.yaml), included
alongside the main package as shown above, adds `state_raw`, `counter_1_raw`, `counter_2_raw`,
`off_peak_input_raw`, `comp_c`, `comp_r`, `dp_raw` and `hp_active_raw`.
It supports both models with or without integrated VMC, preserves the main
package's hardware settings and uses the existing required DEBUG logging.
These entities are enabled by default and classified as diagnostics; no T.One
`developer_mode` or `raw_logging` option is used.
No unverified physical units are assigned. `comp_c`/`comp_r` use the community
division by two; they are not labelled as temperatures. Counter physical roles
and HC polarity are unknown. See the
[entity catalogue](entities.md#experimental-tflow-readings) for every key.

Provisional conservative exclusions: raw `FF` temperatures, flow `00`/`FF`, speed
`FF`, and filter wear above 100 become unknown. Zero RPM remains valid. These are
field-specific conventions awaiting hardware evidence, not universal sentinel
semantics; other raw diagnostics retain their byte values. Original bytes remain
in capture output.

## Freshness and transport losses

All readings start unknown. A complete valid report makes them available for
60 seconds from its USB receive timestamp; identical reports refresh that time.
They become unknown after more than 60 seconds, disconnect/suspend, reset or
generation change, RX/rearm error or queue overflow. Binary/software readings
are also invalidated. No telemetry is restored from flash or HA history.

Transport counters are checked on **every loop even with no incoming event**,
during queue draining and before/after report publication. A continuity number
assigned before enqueue additionally identifies gaps. On receive loss the reader
abandons reconstruction and logs the queued backlog without decoding it. Decoding
resumes after the queue drains; a newly completed report is required for fresh
readings. A pre-loss report still queued cannot republish old measurements.
No USB recovery or application request is sent.

Trace loss is separate: it affects capture diagnostics but does not invalidate
correctly received measurements. Corrupt/unknown application data is logged
without publishing its contents; the last valid report ages normally. Partial
reconstruction expires after 1.5 seconds between fragments. Short USB packets
and ZLPs are not application delimiters.

`diagnostics.status` reports `waiting_for_host`, `waiting_for_report`, `receiving`,
`rx_loss`, `stale` or `stopped`. `data_available` means a fresh valid report,
not that every optional field is known. `capture_status` retains `capture_loss`
after any RX or trace loss until restart. `report_age` remains the age of the
last accepted report even after invalidation and starts unknown. `valid_frames`
counts reconstructed valid frames, including a staged frame withheld after a
later transport fault. Rejected candidates and abandoned fragments are separate.

## Further hardware trials

Record exact model, integrated-VMC variant, software version, cable and power
arrangement. Collect logs from connection/startup where possible; observe
enumeration, several spontaneous cycles, cadence and losses. Compare readings
against heater displays without inducing arbitrary thermal changes. Keep raw
originals private and review before sharing.

If silent, investigate USB/CDC using passive diagnostics; do not use commands
as initialization probes. Experimental writes need separate hardware validation.
Host tests and firmware compilation do not establish
physical compatibility; hardware observations belong in the research record.
