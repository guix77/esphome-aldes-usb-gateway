# Entity catalogue

Keys below are relative to `aldes_usb`. This catalogue describes current entity
behavior. Detailed protocol mappings and evidence are in [research](../research/reports/README.md).
The configuration [reference](configuration.md) covers scalar settings.

## How to read this catalogue

The same standard Aldes entities are used by Web distribution and model packages.
The developer package adds technical reports and tools. **Standard + developer**
means the entity can be declared in either mode; **Developer** means it is rejected
without developer mode. Package presence and initial HA activation are separate.
Existing HA registry choices take precedence over firmware defaults; explicit
`disabled_by_default` overrides are supported. Optional schema entities not
supplied by a package are identified in the descriptions below.

**P21** means refreshed on a valid active report 21, unavailable on page change, trust/USB loss or
age >60 s. **P24** means live report 24 only, immediately NaN on leaving the page,
explicit monitoring exit, communication/freshness loss (>60 s). **Retained** means
last received valid value remains in RAM between reports and PAC disconnection,
without TTL or flash copy, and starts unknown after ESP32 reboot. **Local** means
controller/USB state; recalculated about once per second and on events, changed
publications only; age fields at most once per 10 s. These are publication rules,
not HA Recorder retention; see [availability and persistence](architecture.md#availability-and-persistence).

All values use actual observations. Only accepted settings get a bounded climate/
select display overlay; true report values still exclusively authorize writes and
confirm readback. Command buttons are stateless, never a persistent queue.
**AIR evidence** is limited to the [validation record](../research/validation/validation.md).
AquaAIR and K4–K6 remain experimental even if an entity is enabled by default.

## Normal controls and readings

| Key | Function / source / unit | Mode; category; enabled by default | Availability / action |
|---|---|---|---|
| `zones.climate` <!-- entity: zones.climate --> | Zone target and current temperature; PAC or external temperature source | Standard + developer; Normal; yes | P21; guarded setting and individual Off/restore; one confirmed nonzero target saved in preferences. Incompatible global mode is refused. |
| `zones.temperature` <!-- entity: zones.temperature --> | PAC zone temperature; °C | Standard + developer; Normal; yes | P21; zero and FFFF readings are unavailable. |
| `air_mode` <!-- entity: air_mode --> | Global Air mode: Off, heating or cooling modes | Standard + developer; Normal; yes | P21; guarded mode change affects all zones. |
| `ecs_mode` <!-- entity: ecs_mode --> | AquaAIR domestic hot water mode: Off / On / Boost | Standard + developer; Normal; yes | P21; guarded mode change; omitted from AIR packages. |
| `ecs_level` <!-- entity: ecs_level --> | AquaAIR domestic hot water gauge; % | Standard + developer; Normal; yes | P21; not a temperature or measured volume. |
| `unknown_25_26` <!-- entity: unknown_25_26 --> | Unidentified report 21 word at offsets 25–26; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_27_28` <!-- entity: unknown_27_28 --> | Unidentified report 21 word at offsets 27–28; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_29_30` <!-- entity: unknown_29_30 --> | Unidentified report 21 word at offsets 29–30; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_31_32` <!-- entity: unknown_31_32 --> | Unidentified report 21 word at offsets 31–32; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_65_66` <!-- entity: unknown_65_66 --> | Unidentified report 21 word at offsets 65–66; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_67_68` <!-- entity: unknown_67_68 --> | Unidentified report 21 word at offsets 67–68; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_69_70` <!-- entity: unknown_69_70 --> | Unidentified report 21 word at offsets 69–70; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_71_72` <!-- entity: unknown_71_72 --> | Unidentified report 21 word at offsets 71–72; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_75_76` <!-- entity: unknown_75_76 --> | Unidentified report 21 word; raw numeric value | Developer; Diagnostic; yes | P21; no unit or semantic label; see the report 21 research. |
| `unknown_83` <!-- entity: unknown_83 --> | Unidentified report 21 byte; raw numeric value | Developer; Diagnostic; yes | P21; no semantic label or vent-position claim; see the report 21 research. |
| `pac_clock` <!-- entity: pac_clock --> | PAC local clock as UTC ISO8601 timestamp | Standard + developer; Diagnostic; yes | P21; requires time_id and a valid time source/timezone; invalid or nonexistent local dates are unavailable. Read-only. |
| `vacation_departure` <!-- entity: vacation_departure --> | Vacation departure as UTC timestamp | Standard + developer; none; yes | Retained; zero or invalid field clears it. Requires time_id and a valid time source. |
| `vacation_return` <!-- entity: vacation_return --> | Vacation return as UTC timestamp | Standard + developer; none; yes | Retained independently of departure; zero or invalid field clears it. Requires time_id and a valid time source. |
| `clear_vacation` <!-- entity: clear_vacation --> | Clear both vacation dates | Standard + developer; Configuration; yes | Fresh write-ready P21 and idle/healthy persistence; one send, matching post-delivery readback, no replay. |
| `last_message` <!-- entity: last_message --> | Connection, request, refusal and result feedback | Standard + developer; Diagnostic; yes | Retained until the next relevant event; not live telemetry. No NVS. |

Ordinary settings require mounted current USB generation, healthy persistence,
fresh active 21, admissible mode/target and no competing operation.
A clean startup may enable writes on the first report; genuine faults require
three fresh reports; normal navigation on a stabilized connection needs one.
USB pending ≤90 s, then readback ≤60 s; no automatic retry. Targets use exact 0.5 °C
steps and effective mode limits. Special zero is only individual OFF.

## Acquisition actions

Developer-only Diagnostic buttons, enabled when configured. Read-request
navigation can require a guarded temporary K1 return
because the destination is not deterministic. All share the serialization, access budget and fresh-evidence checks described in
[architecture](architecture.md#acquisition-and-return-to-normal-operation).

| Key | Target / effect | Mode; category; enabled by default | Behavior |
|---|---|---|---|
| `refresh_system_information` <!-- entity: refresh_system_information --> | Request new 0x20 | Developer; Diagnostic; yes | Bounded request; check Last message. A requested destination or return is not guaranteed. |
| `refresh_tariffs_and_limits` <!-- entity: refresh_tariffs_and_limits --> | Request new 0x22 | Developer; Diagnostic; yes | Bounded request; check Last message. A requested destination or return is not guaranteed. |
| `refresh_weekly_schedules` <!-- entity: refresh_weekly_schedules --> | Request new 0x23 | Developer; Diagnostic; yes | Bounded request; check Last message. A requested destination or return is not guaranteed. |
| `start_technical_monitoring` <!-- entity: start_technical_monitoring --> | Request new 0x24 | Developer; Diagnostic; yes | Bounded request; check Last message. A requested destination or return is not guaranteed. |
| `resume_normal_operation` <!-- entity: resume_normal_operation --> | Request new 0x21 / return to normal operation | Developer; Diagnostic; yes | Bounded request; check Last message. A requested destination or return is not guaranteed. |

## Effective local limits

| Key | Source / unit | Mode; category; enabled by default | Availability |
|---|---|---|---|
| `effective_heating_min` <!-- entity: effective_heating_min --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Developer; Diagnostic; yes | Local effective limit; no PAC limit write. |
| `effective_heating_max` <!-- entity: effective_heating_max --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Developer; Diagnostic; yes | Local effective limit; no PAC limit write. |
| `effective_cooling_min` <!-- entity: effective_cooling_min --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Developer; Diagnostic; yes | Local effective limit; no PAC limit write. |
| `effective_cooling_max` <!-- entity: effective_cooling_max --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Developer; Diagnostic; yes | Local effective limit; no PAC limit write. |
| `temperature_limits_source` <!-- entity: temperature_limits_source --> | Text report_22 / persistent / yaml / builtin | Developer; Diagnostic; yes | Local effective limit; no PAC limit write. |

## Secondary numeric entities

All are read-only. The unit, device class and statistical class below are schema
metadata; no state class is implied when `—` is shown. Numeric accuracy is two
decimals except tariffs (three) and fan speed (one). Energy and cost totals are
PAC-provided cumulative readings; totals sum the DHW, cooling and heating values,
and cost estimates can decrease. Values refresh only on the
corresponding valid report; periodic energy is 15 min in packages, technical
acquisition is developer-only and remains on demand by default. Report 24 values
of −40 are unavailable; zero fan speed is valid. AIR packages omit DHW entities.

| Key | Function; unit / device class / state class | Mode; category; enabled by default | Lifetime |
|---|---|---|---|
| `secondary.top_version` <!-- entity: secondary.top_version --> | Top version; — / — / — | Developer; Diagnostic; yes | Retained; PAC-provided value. |
| `secondary.bottom_version` <!-- entity: secondary.bottom_version --> | Bottom version; — / — / — | Developer; Diagnostic; yes | Retained; PAC-provided value. |
| `secondary.heating_minimum` <!-- entity: secondary.heating_minimum --> | Heating minimum; °C / temperature / measurement | Developer; Diagnostic; yes | Retained; PAC-provided value. |
| `secondary.heating_maximum` <!-- entity: secondary.heating_maximum --> | Heating maximum; °C / temperature / measurement | Developer; Diagnostic; yes | Retained; PAC-provided value. |
| `secondary.cooling_minimum` <!-- entity: secondary.cooling_minimum --> | Cooling minimum; °C / temperature / measurement | Developer; Diagnostic; yes | Retained; PAC-provided value. |
| `secondary.cooling_maximum` <!-- entity: secondary.cooling_maximum --> | Cooling maximum; °C / temperature / measurement | Developer; Diagnostic; yes | Retained; PAC-provided value. |
| `secondary.peak_energy_tariff` <!-- entity: secondary.peak_energy_tariff --> | Peak energy tariff; €/kWh / — / — | Developer; Diagnostic; yes | Retained; PAC-provided value. |
| `secondary.off_peak_energy_tariff` <!-- entity: secondary.off_peak_energy_tariff --> | Off peak energy tariff; €/kWh / — / — | Developer; Diagnostic; yes | Retained; PAC-provided value. |
| `secondary.outside_temperature` <!-- entity: secondary.outside_temperature --> | Outside temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; model availability as configured. |
| `secondary.indoor_fan_speed` <!-- entity: secondary.indoor_fan_speed --> | Indoor fan speed; rpm / — / measurement | Developer; Diagnostic; yes | P24; model availability as configured. |
| `secondary.air_coil_th5_temperature` <!-- entity: secondary.air_coil_th5_temperature --> | Air coil TH5 temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AIR only. |
| `secondary.air_coil_th6_temperature` <!-- entity: secondary.air_coil_th6_temperature --> | Air coil TH6 temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AIR only. |
| `secondary.gas_line_th3_temperature` <!-- entity: secondary.gas_line_th3_temperature --> | Gas line TH3 temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AIR only. |
| `secondary.outdoor_exchanger_thor1_temperature` <!-- entity: secondary.outdoor_exchanger_thor1_temperature --> | Outdoor exchanger ThoR1 temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AIR only. |
| `secondary.compressor_target_frequency` <!-- entity: secondary.compressor_target_frequency --> | Compressor target frequency; Hz / frequency / measurement | Developer; Diagnostic; yes | P24; AIR only. |
| `secondary.compressor_frequency` <!-- entity: secondary.compressor_frequency --> | Compressor frequency; Hz / frequency / measurement | Developer; Diagnostic; yes | P24; AIR only. |
| `secondary.dhw_top_temperature` <!-- entity: secondary.dhw_top_temperature --> | DHW top temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AquaAIR only; hardware unqualified. |
| `secondary.dhw_bottom_temperature` <!-- entity: secondary.dhw_bottom_temperature --> | DHW bottom temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AquaAIR only; hardware unqualified. |
| `secondary.gas_temperature` <!-- entity: secondary.gas_temperature --> | Gas temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AquaAIR only; hardware unqualified. |
| `secondary.outside_exchanger_temperature` <!-- entity: secondary.outside_exchanger_temperature --> | Outside exchanger temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AquaAIR only; hardware unqualified. |
| `secondary.compressor_outlet_temperature` <!-- entity: secondary.compressor_outlet_temperature --> | Compressor outlet temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AquaAIR only; hardware unqualified. |
| `secondary.dhw_energy` <!-- entity: secondary.dhw_energy --> | DHW energy; kWh / energy / total_increasing | Standard + developer; Normal; yes | Retained; PAC-provided value. |
| `secondary.cooling_energy` <!-- entity: secondary.cooling_energy --> | Cooling energy; kWh / energy / total_increasing | Standard + developer; Normal; yes | Retained; PAC-provided value. |
| `secondary.heating_energy` <!-- entity: secondary.heating_energy --> | Heating energy; kWh / energy / total_increasing | Standard + developer; Normal; yes | Retained; PAC-provided value. |
| `secondary.total_energy` <!-- entity: secondary.total_energy --> | Total energy; kWh / energy / total_increasing | Standard + developer; Normal; yes | Retained; sum of PAC-provided values. |
| `secondary.dhw_cost` <!-- entity: secondary.dhw_cost --> | DHW cost; EUR / monetary / total | Standard + developer; Normal; yes | Retained; PAC-provided value. |
| `secondary.cooling_cost` <!-- entity: secondary.cooling_cost --> | Cooling cost; EUR / monetary / total | Standard + developer; Normal; yes | Retained; PAC-provided value. |
| `secondary.heating_cost` <!-- entity: secondary.heating_cost --> | Heating cost; EUR / monetary / total | Standard + developer; Normal; yes | Retained; PAC-provided value. |
| `secondary.total_cost` <!-- entity: secondary.total_cost --> | Total cost; EUR / monetary / total | Standard + developer; Normal; yes | Retained; sum of PAC-provided values. |

## Weekly schedules

| Key | Function | Mode; category; enabled by default | Lifetime |
|---|---|---|---|
| `secondary.program_a` <!-- entity: secondary.program_a --> | Program A; raw hourly schedule | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |
| `secondary.program_a_schedule` <!-- entity: secondary.program_a_schedule --> | Program A schedule; formatted Comfort periods | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |
| `secondary.program_b` <!-- entity: secondary.program_b --> | Program B; raw hourly schedule | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |
| `secondary.program_b_schedule` <!-- entity: secondary.program_b_schedule --> | Program B schedule; formatted Comfort periods | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |
| `secondary.program_c` <!-- entity: secondary.program_c --> | Program C; raw hourly schedule | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |
| `secondary.program_c_schedule` <!-- entity: secondary.program_c_schedule --> | Program C schedule; formatted Comfort periods | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |
| `secondary.program_d` <!-- entity: secondary.program_d --> | Program D; raw hourly schedule | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |
| `secondary.program_d_schedule` <!-- entity: secondary.program_d_schedule --> | Program D schedule; formatted Comfort periods | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |

Formatted schedules group equal consecutive days. Non-Comfort means Eco in A/B
and Off in C/D. When ranges exceed 255 characters, a complete 24-character timeline
per day uses C / .; no hours are truncated. Raw schedules are developer-only even
when YAML declares them. No schedule write is implemented.

## Operational and developer diagnostics

All diagnostic sensors are session counters (unit —, integer, no statistical
state class) except the age sensors (s, one decimal). No persistent history is
implied. Exposed `recovery_attempts` reflects the durable safety budget. Read the
transport [investigation](../research/topics/usb-enumeration/README.md) for descriptor/CDC requests.

| Key | Exact meaning / source | Mode; category; enabled by default | Update / lifetime |
|---|---|---|---|
| `diagnostics.report_age` <!-- entity: diagnostics.report_age --> | Age of last valid report 21 (s), NaN before report 21 | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.rx_packets` <!-- entity: diagnostics.rx_packets --> | RX packets copied by USB driver | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.valid_frames` <!-- entity: diagnostics.valid_frames --> | Complete checksum-valid assembled frames | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.invalid_frames` <!-- entity: diagnostics.invalid_frames --> | Aggregate rejected + truncated, includes recognized interruptions | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.usb_errors` <!-- entity: diagnostics.usb_errors --> | USB RX errors plus rearm errors | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.queue_overflows` <!-- entity: diagnostics.queue_overflows --> | USB receive-queue losses | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.get_line_coding` <!-- entity: diagnostics.get_line_coding --> | Host CDC GET_LINE_CODING requests, not a command | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.set_line_coding` <!-- entity: diagnostics.set_line_coding --> | Host CDC SET_LINE_CODING requests | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.set_control_line_state` <!-- entity: diagnostics.set_control_line_state --> | Host CDC SET_CONTROL_LINE_STATE requests | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.send_break` <!-- entity: diagnostics.send_break --> | Host CDC SEND_BREAK requests | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.recovery_attempts` <!-- entity: diagnostics.recovery_attempts --> | Session recovery reservations / safety budget | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.device_descriptors` <!-- entity: diagnostics.device_descriptors --> | USB device-descriptor requests | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.configuration_descriptors` <!-- entity: diagnostics.configuration_descriptors --> | USB configuration-descriptor requests | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.string_descriptors` <!-- entity: diagnostics.string_descriptors --> | USB string-descriptor requests | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.trace_drops` <!-- entity: diagnostics.trace_drops --> | Bounded USB trace queue drops | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.bus_resets` <!-- entity: diagnostics.bus_resets --> | Observed USB bus resets | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.last_report_age` <!-- entity: diagnostics.last_report_age --> | Age of last valid report of any type (s) | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.recognized_interruptions` <!-- entity: diagnostics.recognized_interruptions --> | Incomplete report replaced by complete valid frame at packet boundary | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.frame_errors` <!-- entity: diagnostics.frame_errors --> | Rejected + truncated minus recognized interruptions | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.report24_age` <!-- entity: diagnostics.report24_age --> | Age since last valid report 24 (s) | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.report26_age` <!-- entity: diagnostics.report26_age --> | Age since last valid report 26 (s) | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.status` <!-- entity: diagnostics.status --> | Current protocol/controller status token | Standard + developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.active_page` <!-- entity: diagnostics.active_page --> | Last active report as 0xNN, or none | Standard + developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.last_command` <!-- entity: diagnostics.last_command --> | Current/last session transaction status, not Last message | Standard + developer; Diagnostic; no in standard; yes in developer | Local; session state or counter. |
| `diagnostics.usb_mounted` <!-- entity: diagnostics.usb_mounted --> | Current mounted USB bus state | Standard + developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.data_available` <!-- entity: diagnostics.data_available --> | Any current valid report; 100 s on 20, 60 s elsewhere | Standard + developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.command_pending` <!-- entity: diagnostics.command_pending --> | Session ordinary setting transaction pending | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.report21_fresh` <!-- entity: diagnostics.report21_fresh --> | Session report 21 availability/freshness, not write permission | Developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.writes_available` <!-- entity: diagnostics.writes_available --> | Current setting aptitude including limits/session/transport/persistence/serialization | Standard + developer; Diagnostic; no in standard; yes in developer | Local; session state or counter. |

## Debug commands

All require developer mode, are Diagnostic and **enabled by default when created**.
This is distinct from user diagnostics that default disabled. They are supervised
research primitives, not guaranteed navigation or automatically undone operations.

| Key | Operation | Mode; category; enabled by default | Preconditions / outcome |
|---|---|---|---|
| `ack_20` <!-- entity: ack_20 --> | One 8-byte ACK control: opcode 0x40, report byte 0x20 | Developer; Diagnostic; yes | Idle USB, fresh admissible communication and spacing. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_21` <!-- entity: ack_21 --> | One 8-byte ACK control: opcode 0x41, report byte 0x21 | Developer; Diagnostic; yes | Idle USB, fresh admissible communication and spacing. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_22` <!-- entity: ack_22 --> | One 8-byte ACK control: opcode 0x42, report byte 0x22 | Developer; Diagnostic; yes | Idle USB, fresh admissible communication and spacing. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_23` <!-- entity: ack_23 --> | One 8-byte ACK control: opcode 0x43, report byte 0x23 | Developer; Diagnostic; yes | Idle USB, fresh admissible communication and spacing. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_24` <!-- entity: ack_24 --> | One 8-byte ACK control: opcode 0x44, report byte 0x24 | Developer; Diagnostic; yes | Idle USB, fresh admissible communication and spacing. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_25` <!-- entity: ack_25 --> | One 8-byte ACK control: opcode 0x45, report byte 0x25 | Developer; Diagnostic; yes | Idle USB, fresh admissible communication and spacing. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_26` <!-- entity: ack_26 --> | One 8-byte ACK control: opcode 0x46, report byte 0x26 | Developer; Diagnostic; yes | Idle USB, fresh admissible communication and spacing. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_27` <!-- entity: ack_27 --> | One 8-byte ACK control: opcode 0x47, report byte 0x27 | Developer; Diagnostic; yes | Idle USB, fresh admissible communication and spacing. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_28` <!-- entity: ack_28 --> | One 8-byte ACK control: opcode 0x48, report byte 0x28 | Developer; Diagnostic; yes | Idle USB, fresh admissible communication and spacing. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `pong_13` <!-- entity: pong_13 --> | One 7-byte Pong opcode 0x13 | Developer; Diagnostic; yes | Exact valid Ping 0x4A first, busy/freshness/spacing guards. Not a reliable return from 24; no speculative automatic Pong. |
| `experimental_k1_plus` <!-- entity: experimental_k1_plus --> | One masked K1 +0.5 °C write | Developer; Diagnostic; yes | Configured K1, ≤60 s same-generation 21/24 K1, known active 21 heating/cooling mode, half-degree current and target in effective limits, persistence healthy and idle. No return journal or automatic undo. New matching 21 confirms readback, not causation. |
| `experimental_k1_minus` <!-- entity: experimental_k1_minus --> | One masked K1 −0.5 °C write | Developer; Diagnostic; yes | Configured K1, ≤60 s same-generation 21/24 K1, known active 21 heating/cooling mode, half-degree current and target in effective limits, persistence healthy and idle. No return journal or automatic undo. New matching 21 confirms readback, not causation. |
| `reconnect_usb` <!-- entity: reconnect_usb --> | Soft USB detach/attach, at least 1 s apart | Developer; Diagnostic; yes | Idle, healthy persistence, no concurrent restart/acquisition/transaction. No application frame or replay. No guaranteed PAC return to 21. |
| `reset_usb` <!-- entity: reset_usb --> | Full esp_tinyusb uninstall/install, ≥1 s off, ≥5 s manual cooldown | Developer; Diagnostic; yes | Idle/healthy persistence; independent of automatic 3/hour restart budget. No settings replay, failed teardown fatal; reset does not guarantee navigation. |

Manual ACK/Pong spacing is five seconds. Logging never relaxes safety guards.
Developer mode creates tools; detailed traces
also require `raw_logging` and DEBUG level. See [developer tools](development.md#developer-tools) for the current tool set.

## Discovery-only USB diagnostics

The `DISCOVERY` profile has its own strict schema and independent adapter.
These root keys are optional Diagnostic entities, enabled by default when declared;
the Discovery package declares all of them. They are native HA status/counters,
not equipment telemetry. Counters publish on change about once per second and on
capture loss; no PAC report or developer mode is required. No values are restored
from NVS. A disconnected API independently makes them unavailable in HA.

| Key | Source / meaning / metadata | Availability and limits |
|---|---|---|
| `capture_status` <!-- entity: discovery.capture_status --> | Local text: waiting_for_host, capturing, capture_loss, stopped | Startup, loss and periodic refresh; capture_loss includes USB RX/trace queue loss/errors, not every logger/collector failure |
| `usb_mounted` <!-- entity: discovery.usb_mounted --> | Driver mounted state; binary | Current USB lifecycle, false after shutdown; not proof of application data |
| `rx_packets` <!-- entity: discovery.rx_packets --> | USB driver: Successful bulk OUT packets, including ZLP; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `usb_errors` <!-- entity: discovery.usb_errors --> | USB driver: Receive plus rearm errors; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `queue_overflows` <!-- entity: discovery.queue_overflows --> | USB driver: Dropped transport events; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `trace_drops` <!-- entity: discovery.trace_drops --> | USB driver: Dropped instrumentation events; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `bus_resets` <!-- entity: discovery.bus_resets --> | USB driver: Observed USB resets; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `device_descriptors` <!-- entity: discovery.device_descriptors --> | USB driver: Device descriptor requests; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `configuration_descriptors` <!-- entity: discovery.configuration_descriptors --> | USB driver: Configuration descriptor requests; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `string_descriptors` <!-- entity: discovery.string_descriptors --> | USB driver: String descriptor requests; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `get_line_coding` <!-- entity: discovery.get_line_coding --> | USB driver: CDC GET_LINE_CODING requests; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `set_line_coding` <!-- entity: discovery.set_line_coding --> | USB driver: CDC SET_LINE_CODING requests; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `set_control_line_state` <!-- entity: discovery.set_control_line_state --> | USB driver: CDC SET_CONTROL_LINE_STATE requests; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |
| `send_break` <!-- entity: discovery.send_break --> | USB driver: CDC SEND_BREAK requests; integer, no unit/device/statistical class | Session counter; Diagnostic, enabled; reset on firmware reboot, no lifetime-history claim |

Raw payloads and boot replay are logs, not HA entities; see the [Discovery guide](discovery.md). The eight candidate report 21 words are exposed raw only in developer mode; report 24 bytes 55–56 have no entities. Their hypotheses remain in the report byte maps.

## Web firmware update

| Key | Availability and behaviour |
| --- | --- |
| `web.firmware_update` <!-- entity: web.firmware_update --> | Web firmware only; native HA Update entity using the ESPHome HTTP updater. An update can interrupt an Aldes operation; K1 journal recovery applies after reboot. |

Web and model packages expose the same standard 0x21 controls, 0x26 energy/cost data and operational diagnostics. The developer package adds acquisition buttons, technical reports and detailed diagnostics. Distribution adds the stock firmware update entity until adoption.

## Experimental T.Flow readings

These keys apply only to `profile: TFLOW`. See [T.Flow configuration and limits](tflow.md)
and the [community mapping](../research/topics/tflow/README.md#community-mapping).
All report readings start unknown and expire after >60 seconds or immediately on
observed USB/RX trust loss. Diagnostics are local. Ventilation fields are omitted
from the default package. No entity is a control; no developer mode is required.
Energy counters deliberately have no state class pending reset/rollover evidence.

| Key | Interpretation | Unit; category |
|---|---|---|
| `dhw_setpoint` <!-- entity: tflow.dhw_setpoint --> | Observed ECS setpoint | °C; normal |
| `hp_temperature` <!-- entity: tflow.hp_temperature --> | Heat-pump temperature | °C; normal |
| `vmc_temperature` <!-- entity: tflow.vmc_temperature --> | Optional ventilation temperature | °C; diagnostic |
| `evaporator_temperature` <!-- entity: tflow.evaporator_temperature --> | Evaporator temperature | °C; normal |
| `dhw_top_temperature` <!-- entity: tflow.dhw_top_temperature --> | Tank top temperature | °C; normal |
| `dhw_bottom_temperature` <!-- entity: tflow.dhw_bottom_temperature --> | Tank bottom temperature | °C; normal |
| `hp_power` <!-- entity: tflow.hp_power --> | PAC electrical power | W; normal |
| `state_raw` <!-- entity: tflow.state_raw --> | Composite state byte | None; diagnostic |
| `heating_mode_code` <!-- entity: tflow.heating_mode_code --> | Mode code; no label | None; diagnostic |
| `dhw_level_raw` <!-- entity: tflow.dhw_level_raw --> | Raw level 0–3; not percent | None; diagnostic |
| `counter_1_raw` <!-- entity: tflow.counter_1_raw --> | Unidentified LE16 counter | None; diagnostic |
| `counter_2_raw` <!-- entity: tflow.counter_2_raw --> | Unidentified LE16 counter | None; diagnostic |
| `off_peak_input_raw` <!-- entity: tflow.off_peak_input_raw --> | HC input byte; polarity unknown | None; diagnostic |
| `comp_c` <!-- entity: tflow.comp_c --> | Community C value / 2; unit unknown | None; diagnostic |
| `comp_r` <!-- entity: tflow.comp_r --> | Community R value / 2; unit unknown | None; diagnostic |
| `dp_raw` <!-- entity: tflow.dp_raw --> | Raw DP; unit unknown | None; diagnostic |
| `ventilation_flow` <!-- entity: tflow.ventilation_flow --> | Optional community flow; unit unknown | None; diagnostic |
| `ventilation_speed` <!-- entity: tflow.ventilation_speed --> | Optional presumed ventilation speed | rpm; diagnostic |
| `vmc_energy` <!-- entity: tflow.vmc_energy --> | Optional VMC energy counter | kWh; diagnostic |
| `hp_energy` <!-- entity: tflow.hp_energy --> | PAC energy counter | kWh; normal |
| `resistance_energy` <!-- entity: tflow.resistance_energy --> | Resistance energy counter | kWh; normal |
| `total_energy` <!-- entity: tflow.total_energy --> | Sum VMC + PAC + resistance | kWh; normal |
| `dhw_energy` <!-- entity: tflow.dhw_energy --> | Sum PAC + resistance | kWh; normal |
| `filter_wear` <!-- entity: tflow.filter_wear --> | Optional filter wear; no replacement-interval claim | %; diagnostic |
| `hp_active_raw` <!-- entity: tflow.hp_active_raw --> | Raw PAC-active byte | None; diagnostic |
| `resistance_request` <!-- entity: tflow.resistance_request --> | Resistance request bit 0x40 | Boolean; diagnostic |
| `hp_request` <!-- entity: tflow.hp_request --> | PAC request mask 0x30 | Boolean; diagnostic |
| `resistance_active` <!-- entity: tflow.resistance_active --> | Supposed resistance logical feedback, bit 0x08 | Boolean; diagnostic |
| `hp_active` <!-- entity: tflow.hp_active --> | PAC active: 00/FF; other codes unknown | Boolean; diagnostic |
| `software` <!-- entity: tflow.software --> | Raw software version as two hexadecimal characters | Text; diagnostic |

### T.Flow diagnostics

Keys are nested under `diagnostics` in this profile. Capture loss is cumulative;
fresh-report availability and the current reception status are separate.

| Key | Function |
|---|---|
| `rx_packets` <!-- entity: tflow.diagnostics.rx_packets --> | Same USB transport counter as Discovery |
| `usb_errors` <!-- entity: tflow.diagnostics.usb_errors --> | Same USB transport counter as Discovery |
| `queue_overflows` <!-- entity: tflow.diagnostics.queue_overflows --> | Same USB transport counter as Discovery |
| `trace_drops` <!-- entity: tflow.diagnostics.trace_drops --> | Same USB transport counter as Discovery |
| `bus_resets` <!-- entity: tflow.diagnostics.bus_resets --> | Same USB transport counter as Discovery |
| `device_descriptors` <!-- entity: tflow.diagnostics.device_descriptors --> | Same USB transport counter as Discovery |
| `configuration_descriptors` <!-- entity: tflow.diagnostics.configuration_descriptors --> | Same USB transport counter as Discovery |
| `string_descriptors` <!-- entity: tflow.diagnostics.string_descriptors --> | Same USB transport counter as Discovery |
| `get_line_coding` <!-- entity: tflow.diagnostics.get_line_coding --> | Same USB transport counter as Discovery |
| `set_line_coding` <!-- entity: tflow.diagnostics.set_line_coding --> | Same USB transport counter as Discovery |
| `set_control_line_state` <!-- entity: tflow.diagnostics.set_control_line_state --> | Same USB transport counter as Discovery |
| `send_break` <!-- entity: tflow.diagnostics.send_break --> | Same USB transport counter as Discovery |
| `valid_frames` <!-- entity: tflow.diagnostics.valid_frames --> | Structurally valid reconstructions; publication may be withheld after a fault |
| `invalid_frames` <!-- entity: tflow.diagnostics.invalid_frames --> | Rejected structural/checksum candidates |
| `truncated_frames` <!-- entity: tflow.diagnostics.truncated_frames --> | Abandoned partial reconstructions |
| `report_age` <!-- entity: tflow.diagnostics.report_age --> | Age of last accepted report in seconds; unknown until first report |
| `status` <!-- entity: tflow.diagnostics.status --> | Current reception state |
| `capture_status` <!-- entity: tflow.diagnostics.capture_status --> | Cumulative USB capture health |
| `usb_mounted` <!-- entity: tflow.diagnostics.usb_mounted --> | Current USB mounted and not suspended |
| `data_available` <!-- entity: tflow.diagnostics.data_available --> | Fresh valid report; individual fields may be unknown |
