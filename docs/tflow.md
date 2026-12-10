# Experimental T.Flow reader

Share trial results in the [T.Flow discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2).

`profile: TFLOW` receives the known 77-byte Aldes T.Flow report, logs raw USB
events and exposes community-decoded values through ESPHome's native Home
Assistant API. A first positive community hardware report covers one B200-FAN
T.Flow Hygro+ 200 L with a local CDC fix. It does not establish universal model
or firmware compatibility or hardware validation of the integrated patch. See
the [hardware evidence and limits](../research/topics/tflow/README.md#first-community-hardware-feedback--10-december-2026).

Application transmission is prohibited in both transport submission paths,
including with an accidentally conflicting T.One TX define. There are no report
requests, ACKs, Pong, settings, active diagnostics, recovery or restoration.
Standard USB enumeration and CDC responses remain enabled: the gateway emulates
a USB device and the heater is the host. T.Flow retains the seven bytes of
`SET_LINE_CODING` at the ACK stage and returns them in `GET_LINE_CODING`; T.One
and Discovery keep returning seven zeros. This is not an electrical tap.

## Install from an experimental checkout

Use a complete checkout containing this profile, ESPHome **2026.11.0** or newer,
and the project's ESP32-S3 DevKitC-1 N16R8 / ESP-IDF configuration. T.Flow uses
the checkout-based reference below and is not a Web installer variant.

[aldes-tflow.yaml](../aldes-tflow.yaml) is the local development configuration.
[firmware/aldes-tflow.yaml](../firmware/aldes-tflow.yaml) is a checkout-based
user reference with relative paths to the component and package: keep it in that
checkout instead of copying the file alone into Device Builder. Both use
[packages/aldes-tflow.yaml](../packages/aldes-tflow.yaml). Do not combine with
T.One, Discovery, `tone-common.yaml` or `tone-developer.yaml`.

Create an ignored root `aldes-tflow.local.yaml` for personal settings:

```yaml
packages:
  device: !include aldes-tflow.yaml
substitutions:
  device_name: my-tflow-experimental
```

Put `wifi_ssid`, `wifi_password` and a unique `api_encryption_key` in private
`secrets.yaml` next to the top-level configuration, following
[secrets.yaml.example](../secrets.yaml.example). From the checkout root:

```sh
docker compose run --rm esphome config aldes-tflow.local.yaml
docker compose run --rm esphome compile aldes-tflow.local.yaml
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

## Readings and optional ventilation

The default package exposes observed ECS setpoint, tank top/bottom, heat-pump and
evaporator temperatures, PAC electrical power, experimental energy counters,
raw mode/level/software version and request/feedback indicators. All are readings.
Level 0–3 is not a percentage; mode labels are not inferred from command encoding;
software version is two hexadecimal characters. Resistance active is supposed
logical feedback, not a validated physical measurement. PAC request uses mask
`0x30`, whose individual bits remain unqualified. PAC active accepts only byte
27 codes `00` (active) and `FF` (stopped); other codes become unknown.

Energy counters are interpreted as W·min divided by 60000. Total includes VMC,
PAC and resistance; hot-water energy includes PAC and resistance. Raw 32-bit
counters are summed in 64 bits before conversion. Display precision is three
decimals; final ESPHome states have standard float precision. No state class is
assigned until counter reset/rollover semantics are observed, so these default
counters are not yet eligible for the HA Energy dashboard. No costs, daily
counters, persistent correction or historical readings are synthesized.

Some variants have no integrated ventilation motor, so ventilation fields are
omitted by default. For an appropriate model, add selected fields to the private
override, for example:

```yaml
aldes_usb:
  vmc_temperature:
    name: Experimental ventilation temperature
  ventilation_speed:
    name: Experimental ventilation speed
  ventilation_flow:
    name: Experimental ventilation flow without confirmed unit
  vmc_energy:
    name: Experimental ventilation energy
  filter_wear:
    name: Experimental filter wear
```

Other optional diagnostic keys are `state_raw`, `counter_1_raw`, `counter_2_raw`,
`off_peak_input_raw`, `comp_c`, `comp_r`, `dp_raw` and `hp_active_raw`.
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

If silent, investigate USB/CDC using passive diagnostics. Application TX remains
outside this prototype. Host tests and firmware compilation do not establish
physical compatibility; hardware observations belong in the research record.
