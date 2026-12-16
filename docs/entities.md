# Entity catalogue

Keys below are relative to `aldes_usb`. This catalogue describes current entity
behavior. Detailed protocol mappings and evidence are in [research](../research/reports/README.md).
The configuration [reference](configuration.md) covers scalar settings.

All public profile packages also expose the native ESPHome **Restart** button
with its default Configuration category through the shared base package. It restarts the
gateway; it does not restart the PAC or only its USB connection. Restarting during
an operation can leave its result uncertain; see [update boundaries](architecture.md#recovery-and-update-boundaries).

## How to read this catalogue

For T.One, the same standard entities are used by Web distribution and model packages.
The T.One developer package adds technical reports and tools. All entities supplied
by developer packages are enabled by default. **Standard + developer**
means the entity can be declared in either mode; **Developer** means it is rejected
without T.One developer mode. T.Flow has separate package exposure rules in its
[section](#tflow-readings). Package presence and initial HA activation are separate.
Existing HA registry choices take precedence over firmware defaults; explicit
`disabled_by_default` overrides are supported. Optional schema entities not
supplied by a package are identified in the descriptions below.

**P21** means updated from a valid active report 21; **P24** means updated
from a valid report 24. Functional entities follow the native retention rules in
[availability and persistence](architecture.md#availability-and-persistence).
**P21-C** controls use P21 observations with valid optimistic intentions taking
precedence until confirmed, cancelled or expired. Retained displays never authorize
commands without fresh trusted protocol data.
**Retained** means
last received valid value remains in RAM between reports and PAC disconnection,
without TTL or flash copy, and starts unknown after ESP32 reboot. **Local** means
controller/stream state; recalculated about once per second and on events, changed
publications only; age fields at most once per 10 s. These are publication rules,
not HA Recorder retention; see [availability and persistence](architecture.md#availability-and-persistence).

All values use actual observations. Only submitted settings get a bounded climate/
select display overlay; true report values still exclusively authorize writes and
confirm readback. Unsent ordinary settings may wait in bounded volatile slots;
command buttons remain stateless and no intention survives reboot.
See [compatibility](../README.md#hardware-and-compatibility) for hardware support.

## Normal controls and readings

| Key | Function / source / unit | Mode; category; enabled by default | Availability / action |
|---|---|---|---|
| `zones.climate` <!-- entity: zones.climate --> | Zone target and current temperature; PAC or external temperature source | Standard + developer; Normal; yes | P21-C; guarded setting and individual Off/restore; one confirmed nonzero target saved in preferences. Incompatible global mode is refused. |
| `zones.temperature` <!-- entity: zones.temperature --> | PAC zone temperature; °C | Standard + developer; Normal; yes | P21; zero and FFFF samples are ignored. |
| `air_mode` <!-- entity: air_mode --> | Global Air mode: Off, heating or cooling modes | Standard + developer; Normal; yes | P21-C; guarded mode change affects all zones. |
| `ecs_mode` <!-- entity: ecs_mode --> | AquaAIR domestic hot water mode: Off / On / Boost | Standard + developer; Normal; yes | P21-C; guarded mode change; omitted from AIR packages. |
| `ecs_level` <!-- entity: ecs_level --> | AquaAIR domestic hot water gauge; 1–5, unit `/5`, zero decimals | Standard + developer; Normal; yes | P21; raw 24→1, 25→2, 50→3, 75→4, 100→5. Other codes are ignored: unknown until a recognized code, then retain the last valid level. No percentage or volume calibration; [LED correspondence remains a hypothesis](../research/reports/0x21.md#synchronized-gauge-comparison-and-led-level-hypothesis). |
| `unknown_21_25_26` <!-- entity: unknown_21_25_26 --> | Unidentified report 21 word at offsets 25–26; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_21_27_28` <!-- entity: unknown_21_27_28 --> | Unidentified report 21 word at offsets 27–28; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_21_29_30` <!-- entity: unknown_21_29_30 --> | Unidentified report 21 word at offsets 29–30; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_21_31_32` <!-- entity: unknown_21_31_32 --> | Unidentified report 21 word at offsets 31–32; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_21_65_66` <!-- entity: unknown_21_65_66 --> | Unidentified report 21 word at offsets 65–66; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_21_67_68` <!-- entity: unknown_21_67_68 --> | Unidentified report 21 word at offsets 67–68; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_21_69_70` <!-- entity: unknown_21_69_70 --> | Unidentified report 21 word at offsets 69–70; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `unknown_21_71_72` <!-- entity: unknown_21_71_72 --> | Unidentified report 21 word at offsets 71–72; unsigned raw value | Developer; Diagnostic; yes | P21; no unit or inferred meaning; see the report 21 research. |
| `heating_setback` <!-- entity: heating_setback --> | Active heating setback; UInt16 LE at 75–76 /100; °C, one display decimal, temperature icon | Standard + developer + Web; Diagnostic; developer only | P21; read-only PAC observation, sometimes one report late; never subtracted from climate targets. AquaAIR Eco transitions, programmed modes and cooling remain unqualified. |
| `household_composition` <!-- entity: household_composition --> | Household composition (text): `2`, `3`, `4`, `5`, `5+` people | AquaAIR; Diagnostic; no (yes in developer mode) | P21 UInt8 offset 83: codes 0–4 respectively. Read-only; unknown codes ignored, last valid state retained under the native retention policy. |
| `unknown_21_86` <!-- entity: unknown_21_86 --> | Raw UInt8 at report 21 offset 86; no unit | Developer only; Diagnostic; yes | P21; read-only, no inferred meaning; exposed for passive HA history. May belong to a wider field; see the report 21 research. |
| `installation_id` <!-- entity: installation_id --> | Installation ID; exact unsigned decimal text | Standard + developer + Web; Diagnostic; developer only | P22 bytes 5–8, U32LE. No unit or state class; last valid value retained natively until a new valid P22 or reboot. Disabled by default in user/Web profiles; redact from public captures and exported entity states. |
| `pac_clock` <!-- entity: pac_clock --> | PAC local clock as UTC ISO8601 timestamp | Standard + developer; Diagnostic; no in standard; yes in developer | P21; requires time_id and a valid time source/timezone; invalid or nonexistent local samples are ignored; the last valid timestamp is held. Read-only. |
| `clock_out_of_sync` <!-- entity: clock_out_of_sync --> | Clock out of sync; binary, problem class | Standard + developer; Diagnostic; yes | Compare each newly received valid P21 clock with the existing time source in the configured PAC timezone. ON for an absolute difference >120 s, OFF otherwise. Invalid, stale (>60 s) or missing observations are ignored; unknown until the first valid comparison, then retain the last state. Only changes are published. No extra acquisition or clock write. |
| `vacation_departure` <!-- entity: vacation_departure --> | Vacation departure as UTC timestamp | Standard + developer; none; yes | Retained; an explicit zero clears it, invalid samples are ignored. Requires time_id and a valid time source. |
| `vacation_return` <!-- entity: vacation_return --> | Vacation return as UTC timestamp | Standard + developer; none; yes | Retained independently of departure; an explicit zero clears it, invalid samples are ignored. Requires time_id and a valid time source. |
| `vacation_departure_draft` <!-- entity: vacation_departure_draft --> | Prepared departure datetime | Standard + developer; Configuration; yes | Local draft only; Program vacation sends both dates. |
| `vacation_return_draft` <!-- entity: vacation_return_draft --> | Prepared return datetime | Standard + developer; Configuration; yes | Local draft only; Program vacation sends both dates. |
| `program_vacation` <!-- entity: program_vacation --> | Program both prepared dates atomically | Standard + developer; Configuration; yes | Captures both drafts; may wait ≤90 s. Fresh write-ready P21, valid future period and timezone rechecked at dispatch; matching readback after local drainage; no replay. |
| `clear_vacation` <!-- entity: clear_vacation --> | Clear both vacation dates | Standard + developer; Configuration; yes | May wait ≤90 s; fresh write-ready P21 and idle/healthy persistence required at dispatch; one send, matching readback after local drainage, no replay. |
| `last_message` <!-- entity: last_message --> | Connection, request, refusal and result feedback | Standard + developer; Diagnostic; yes | Retained until the next relevant event; not live telemetry. No NVS. |

Ordinary settings can wait briefly during normal contention and energy acquisition.
Submission requires available current link, healthy persistence,
fresh active 21, admissible mode/target and no competing operation.
A clean startup may enable writes on the first report; genuine faults require
three fresh reports; normal navigation on a stabilized connection needs one.
Local TX drainage ≤90 s, then readback ≤60 s; no automatic retry. Climate controls expose
1 °C target steps in all AIR/AquaAIR profiles, for heating and cooling (see
[usage](usage.md#zones-and-global-air-mode)). The USB command layer rejects fractional-degree
requests rather than rounding them, including direct service calls, queued requests
and temporary K1 return writes. Effective mode limits still apply. Measured temperatures retain their precision;
climate controls display current temperatures in 0.1 °C steps. Special zero is only individual OFF.

## Acquisition actions

Developer-only Diagnostic buttons, enabled when configured. Read-request
navigation can require a guarded temporary K1 return
because the destination is not deterministic. All share the serialization, access budget and fresh-evidence checks described in
[architecture](architecture.md#acquisition-and-return-to-normal-operation).

| Key | Target / effect | Mode; category; enabled by default | Behavior |
|---|---|---|---|
| `report_system_information` <!-- entity: report_system_information --> | Request new 0x20 | Developer; Diagnostic; yes | Bounded request; check Last message. A requested destination or return is not guaranteed. |
| `report_tariffs_and_limits` <!-- entity: report_tariffs_and_limits --> | Request new 0x22 | Developer; Diagnostic; yes | Bounded request; check Last message. A requested destination or return is not guaranteed. |
| `report_weekly_schedules` <!-- entity: report_weekly_schedules --> | Request new 0x23 | Developer; Diagnostic; yes | Bounded request; check Last message. A requested destination or return is not guaranteed. |
| `recovery_switch` <!-- entity: recovery_switch --> | Automatic recovery, switch | Developer; Diagnostic; yes | Controls the existing bounded navigation recovery; initial state follows `automatic_recovery`. |
| `continuous_technical_monitoring` <!-- entity: continuous_technical_monitoring --> | Continuous technical monitoring (0x24), switch | Developer; Diagnostic; yes | Initially off, always off after reboot. Reacquire on the first valid P21 after each successful P24 session; no success quota or normal stabilization/cooldown. Existing transaction guards, acquisition limits and recovery budgets apply. Off requests normal return; incomplete/suspended acquisition pauses relaunches until off/on. See [usage](usage.md#technical-readings-and-actions). |
| `report_switch_to_technical_monitoring` <!-- entity: report_switch_to_technical_monitoring --> | Switch to 0x24 monitoring | Developer; Diagnostic; yes | Bounded acquisition, then indefinite residence while reports remain fresh; explicit normal-monitoring command exits. A destination or return is not guaranteed. |
| `report_switch_to_normal_monitoring` <!-- entity: report_switch_to_normal_monitoring --> | Request new 0x21 / return to normal operation | Developer; Diagnostic; yes | Bounded request; check Last message. A requested destination or return is not guaranteed. |

## Effective local limits

| Key | Source / unit | Mode; category; enabled by default | Availability |
|---|---|---|---|
| `effective_heating_min` <!-- entity: effective_heating_min --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Standard + developer; Diagnostic; no in standard; yes in developer | Local effective limit; no PAC limit write. |
| `effective_heating_max` <!-- entity: effective_heating_max --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Standard + developer; Diagnostic; no in standard; yes in developer | Local effective limit; no PAC limit write. |
| `effective_cooling_min` <!-- entity: effective_cooling_min --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Standard + developer; Diagnostic; no in standard; yes in developer | Local effective limit; no PAC limit write. |
| `effective_cooling_max` <!-- entity: effective_cooling_max --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Standard + developer; Diagnostic; no in standard; yes in developer | Local effective limit; no PAC limit write. |
| `temperature_limits_source` <!-- entity: temperature_limits_source --> | Text report_22 / persistent / yaml / builtin | Standard + developer; Diagnostic; no in standard; yes in developer | Local effective limit; no PAC limit write. |

## DHW activity diagnostic

| Entity key | Name / type | Profile; category; enabled by default | Behavior |
|---|---|---|---|
| `dhw_heating` <!-- entity: dhw_heating --> | DHW heating, binary sensor | AquaAIR developer only; Diagnostic; yes | True only when the same valid P24 has word 27–28 = 5, actual compressor frequency > 0 and both actual three-way valve angles = 90°; otherwise false. |

This experimental recharge indicator becomes unknown when P24 is no longer active,
its sample is older than 60 seconds, the link is unavailable, TX is halted, or
technical publication is suspended for the normal-return procedure. A new valid,
unsuppressed P24 is required to restore its state. It does not infer electric
backup or individual room activity and adds no polling or control. See the
[observational evidence and limits](../research/reports/0x24.md#aquaair-research-handoff-15-december-2026).

## Secondary numeric entities

All are read-only. The unit, device class and statistical class below are schema
metadata; no state class is implied when `—` is shown. Numeric accuracy is two
decimals except tariffs (three) and fan speed (one). Energy and cost totals are
PAC-provided cumulative readings; totals sum the DHW, cooling and heating values,
and cost estimates can decrease. Values refresh only on the
corresponding valid report; periodic energy is 1 hour in packages, technical
acquisition is developer-only and remains on demand by default. Report 24 values
of −40 are ignored; zero fan speed is valid. AIR packages omit DHW entities.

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
| `secondary.nominal_outlet_air_speed` <!-- entity: secondary.nominal_outlet_air_speed --> | Nominal outlet air speed; m/s / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.high_outlet_air_speed` <!-- entity: secondary.high_outlet_air_speed --> | High outlet air speed; m/s / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.defrost_airflow` <!-- entity: secondary.defrost_airflow --> | Defrost airflow; m³/h / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.k_off_airflow` <!-- entity: secondary.k_off_airflow --> | K-off airflow; m³/h / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.k_off_static_pressure` <!-- entity: secondary.k_off_static_pressure --> | K-off static pressure; Pa / pressure / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.plenum_leakage_airflow` <!-- entity: secondary.plenum_leakage_airflow --> | Plenum leakage airflow; m³/h / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.minimum_compressor_on_airflow` <!-- entity: secondary.minimum_compressor_on_airflow --> | Minimum compressor-on airflow; m³/h / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.low_noise_airflow` <!-- entity: secondary.low_noise_airflow --> | Low noise airflow; m³/h / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.maximum_airflow` <!-- entity: secondary.maximum_airflow --> | Maximum airflow; m³/h / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.nominal_airflow` <!-- entity: secondary.nominal_airflow --> | Nominal airflow; m³/h / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.nominal_static_pressure` <!-- entity: secondary.nominal_static_pressure --> | Nominal static pressure; Pa / pressure / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.intermediate_airflow` <!-- entity: secondary.intermediate_airflow --> | Intermediate airflow; m³/h / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.intermediate_static_pressure` <!-- entity: secondary.intermediate_static_pressure --> | Intermediate static pressure; Pa / pressure / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_opening_time` <!-- entity: secondary.outlet_opening_time --> | Outlet opening time; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closing_time` <!-- entity: secondary.outlet_closing_time --> | Outlet closing time; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_open_area_1` <!-- entity: secondary.outlet_open_area_1 --> | Outlet open area 1; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_open_area_2` <!-- entity: secondary.outlet_open_area_2 --> | Outlet open area 2; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_open_area_3` <!-- entity: secondary.outlet_open_area_3 --> | Outlet open area 3; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_open_area_4` <!-- entity: secondary.outlet_open_area_4 --> | Outlet open area 4; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_open_area_5` <!-- entity: secondary.outlet_open_area_5 --> | Outlet open area 5; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_open_area_6` <!-- entity: secondary.outlet_open_area_6 --> | Outlet open area 6; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_open_area_7` <!-- entity: secondary.outlet_open_area_7 --> | Outlet open area 7; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_open_area_8` <!-- entity: secondary.outlet_open_area_8 --> | Outlet open area 8; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_open_area_9` <!-- entity: secondary.outlet_open_area_9 --> | Outlet open area 9; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_open_area_10` <!-- entity: secondary.outlet_open_area_10 --> | Outlet open area 10; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closed_area_1` <!-- entity: secondary.outlet_closed_area_1 --> | Outlet closed area 1; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closed_area_2` <!-- entity: secondary.outlet_closed_area_2 --> | Outlet closed area 2; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closed_area_3` <!-- entity: secondary.outlet_closed_area_3 --> | Outlet closed area 3; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closed_area_4` <!-- entity: secondary.outlet_closed_area_4 --> | Outlet closed area 4; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closed_area_5` <!-- entity: secondary.outlet_closed_area_5 --> | Outlet closed area 5; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closed_area_6` <!-- entity: secondary.outlet_closed_area_6 --> | Outlet closed area 6; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closed_area_7` <!-- entity: secondary.outlet_closed_area_7 --> | Outlet closed area 7; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closed_area_8` <!-- entity: secondary.outlet_closed_area_8 --> | Outlet closed area 8; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closed_area_9` <!-- entity: secondary.outlet_closed_area_9 --> | Outlet closed area 9; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_closed_area_10` <!-- entity: secondary.outlet_closed_area_10 --> | Outlet closed area 10; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_size_1` <!-- entity: secondary.outlet_size_1 --> | Outlet size 1; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_size_2` <!-- entity: secondary.outlet_size_2 --> | Outlet size 2; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_size_3` <!-- entity: secondary.outlet_size_3 --> | Outlet size 3; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_size_4` <!-- entity: secondary.outlet_size_4 --> | Outlet size 4; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_size_5` <!-- entity: secondary.outlet_size_5 --> | Outlet size 5; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_size_6` <!-- entity: secondary.outlet_size_6 --> | Outlet size 6; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_size_7` <!-- entity: secondary.outlet_size_7 --> | Outlet size 7; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_size_8` <!-- entity: secondary.outlet_size_8 --> | Outlet size 8; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_size_9` <!-- entity: secondary.outlet_size_9 --> | Outlet size 9; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outlet_size_10` <!-- entity: secondary.outlet_size_10 --> | Outlet size 10; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.diff_high` <!-- entity: secondary.diff_high --> | Diff high; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.diff_low` <!-- entity: secondary.diff_low --> | Diff low; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.installation_type` <!-- entity: secondary.installation_type --> | Installation type; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.machine_type` <!-- entity: secondary.machine_type --> | Machine type; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.configured_outlet_count` <!-- entity: secondary.configured_outlet_count --> | Configured outlet count; — / — / — | Developer; Diagnostic; yes | Retained P22 configuration; AIR + AquaAIR. |
| `secondary.outside_temperature` <!-- entity: secondary.outside_temperature --> | Outside temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; matches AquaAIR HST `AirExtNonFiltre`; name retained. |
| `secondary.indoor_fan_speed` <!-- entity: secondary.indoor_fan_speed --> | Indoor fan speed; rpm / — / measurement | Developer; Diagnostic; yes | P24; nonzero operation corroborated on AIR and AquaAIR. |
| `secondary.air_coil_th5_temperature` <!-- entity: secondary.air_coil_th5_temperature --> | Air coil TH5 temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24 51–52; S16LE /100; AIR + AquaAIR. |
| `secondary.air_coil_th6_temperature` <!-- entity: secondary.air_coil_th6_temperature --> | Air coil TH6 temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24 53–54; S16LE /100; AIR + AquaAIR. |
| `secondary.gas_line_th3_temperature` <!-- entity: secondary.gas_line_th3_temperature --> | Gas line TH3 temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24 59–60; S16LE /100; AIR + AquaAIR. |
| `secondary.outdoor_exchanger_thor1_temperature` <!-- entity: secondary.outdoor_exchanger_thor1_temperature --> | Outdoor exchanger ThoR1 temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24 67–68; S16LE /100; AIR + AquaAIR. |
| `secondary.compressor_target_frequency` <!-- entity: secondary.compressor_target_frequency --> | Compressor target frequency; Hz / frequency / measurement | Developer; Diagnostic; yes | P24; AIR + AquaAIR; see [mapping evidence](../research/reports/0x24.md#aquaair-active-sample-7-december-2026-candidate-identities). |
| `secondary.compressor_frequency` <!-- entity: secondary.compressor_frequency --> | Compressor frequency; Hz / frequency / measurement | Developer; Diagnostic; yes | P24; AIR + AquaAIR; see [mapping evidence](../research/reports/0x24.md#aquaair-active-sample-7-december-2026-candidate-identities). |
| `secondary.dhw_top_temperature` <!-- entity: secondary.dhw_top_temperature --> | DHW top temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AquaAIR only; see [field validation](../research/validation/validation.md#aquaair-field-feedback--6-december-2026). |
| `secondary.dhw_bottom_temperature` <!-- entity: secondary.dhw_bottom_temperature --> | DHW bottom temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24; AquaAIR only; see [field validation](../research/validation/validation.md#aquaair-field-feedback--6-december-2026). |
| `secondary.dhw_liquid_line_th4_temperature` <!-- entity: secondary.dhw_liquid_line_th4_temperature --> | DHW liquid line Th4 temperature; °C / temperature / measurement | Developer; Diagnostic; yes | P24 57–58; S16LE /100; AquaAIR only. |
| `secondary.hp_temperature` <!-- entity: secondary.hp_temperature --> | HP temperature (Temp_HP); °C / temperature / measurement | Developer; Diagnostic; yes | P24 61–62; S16LE /100; AquaAIR only; physical interpretation remains open. |
| `secondary.dhw_exchanger_pressure` <!-- entity: secondary.dhw_exchanger_pressure --> | DHW exchanger pressure (Press_HP); bar / pressure / measurement | Developer; Diagnostic; yes | P24 63–64; S16LE /100; AquaAIR only; negative values preserved. |
| `secondary.valve_12_target_angle` <!-- entity: secondary.valve_12_target_angle --> | Three-way valve 1/2 target angle; ° / — / measurement | Developer; Diagnostic; yes | P24 29–30; U16LE; AquaAIR only. |
| `secondary.valve_14_target_angle` <!-- entity: secondary.valve_14_target_angle --> | Three-way valve 1/4 target angle; ° / — / measurement | Developer; Diagnostic; yes | P24 31–32; U16LE; AquaAIR only. |
| `secondary.valve_12_actual_angle` <!-- entity: secondary.valve_12_actual_angle --> | Three-way valve 1/2 actual angle; ° / — / measurement | Developer; Diagnostic; yes | P24 33–34; U16LE; AquaAIR only. |
| `secondary.valve_14_actual_angle` <!-- entity: secondary.valve_14_actual_angle --> | Three-way valve 1/4 actual angle; ° / — / measurement | Developer; Diagnostic; yes | P24 35–36; U16LE; AquaAIR only. |
| `secondary.dhw_energy` <!-- entity: secondary.dhw_energy --> | DHW energy; kWh / energy / total_increasing | Standard + developer; Normal; yes | Retained; PAC-provided value. |
| `secondary.cooling_energy` <!-- entity: secondary.cooling_energy --> | Cooling energy; kWh / energy / total_increasing | Standard + developer; Normal; yes | Retained; PAC-provided value. |
| `secondary.heating_energy` <!-- entity: secondary.heating_energy --> | Heating energy; kWh / energy / total_increasing | Standard + developer; Normal; yes | Retained; PAC-provided value. |
| `secondary.total_energy` <!-- entity: secondary.total_energy --> | Total energy; kWh / energy / total_increasing | Standard + developer; Normal; yes | Retained; sum of PAC-provided values. |
| `secondary.dhw_cost` <!-- entity: secondary.dhw_cost --> | DHW cost; EUR / monetary / total | Standard + developer; Normal; no in standard/Web; yes in developer | Retained; PAC-provided value. |
| `secondary.cooling_cost` <!-- entity: secondary.cooling_cost --> | Cooling cost; EUR / monetary / total | Standard + developer; Normal; no in standard/Web; yes in developer | Retained; PAC-provided value. |
| `secondary.heating_cost` <!-- entity: secondary.heating_cost --> | Heating cost; EUR / monetary / total | Standard + developer; Normal; no in standard/Web; yes in developer | Retained; PAC-provided value. |
| `secondary.total_cost` <!-- entity: secondary.total_cost --> | Total cost; EUR / monetary / total | Standard + developer; Normal; no in standard/Web; yes in developer | Retained; sum of PAC-provided values. |

Compressor target/actual frequencies use P24 bytes 41–42 / 43–44 respectively,
unsigned little-endian words divided by ten. See the
[frequency mapping evidence](../research/reports/0x24.md#aquaair-ecs-comparison-10-december-2026)
and [probe mapping evidence](../research/reports/0x24.md#six-zone-aquaair-labeled-ihm-comparisons-and-history-export-leads).
TH5, TH6, Th3 and ThoR1 share the same entity keys and offsets on AIR and AquaAIR.
Th4, HP temperature and DHW exchanger pressure are AquaAIR-only. HP temperature
uses the corroborated `Temp_HP` identity; a calculated saturation temperature is
strongly supported but remains unproven. See the
[USB/HST comparison](../research/reports/0x24.md#aquaair-research-handoff-15-december-2026).
P24 75–76 remains unsigned raw Unknown on both models. No compressor discharge
identity is assigned to it. P24 bytes 29–36 expose four AquaAIR refrigeration
three-way valve angles; AIR exposes raw Unknowns at those offsets. These integer-degree
diagnostics describe refrigeration valves, not room dampers. They use the same
P24 valid-sample and changed-value publication as the other technical
measurements, with no control or additional polling.

P22 parameters are read-only configuration, retained until a new valid report or
restart. Outlet area/size suffixes 1–10 name report slots, with no assigned
physical-channel order or live damper-position meaning. Unqualified codes and
opening/closing times have no inferred unit, scale or enumeration. See the
[P22 reference](../research/reports/0x22.md) for offsets, encodings and public HST
provenance. No additional polling or write command is introduced.

## Raw report candidates

The developer package includes 27 candidate definitions: 27 on AIR and 25 on
AquaAIR. All are read-only Diagnostic sensors, enabled by default when configured,
with integer precision and no unit, device class or state class. The report number
in each key is hexadecimal; offsets are decimal within the complete frame.
U16LE is a neutral unsigned view, not proof of a physical field boundary or
signedness. Values 0, 65535 and probe-marker bit patterns are preserved unchanged;
no temperature scaling or sentinel filtering applies to these sensors.

Raw candidates retain their last valid observations under the same native
entity policy as semantic measurements. They are not persistent configuration.
These sensors never initiate an acquisition or write.
P21 Unknown keys use the same report-qualified naming convention as the other
raw candidates.
Interpretations and evidence belong in the [report analyses](../research/reports/README.md).

| Key | Report / offsets | Raw view | Models | Lifetime |
|---|---|---|---|---|
| `unknown_20_7_8` <!-- entity: unknown_20_7_8 --> | `0x20` / 7–8 | U16LE | AIR + AquaAIR | Retained |
| `unknown_20_11_12` <!-- entity: unknown_20_11_12 --> | `0x20` / 11–12 | U16LE | AIR + AquaAIR | Retained |
| `unknown_20_21` <!-- entity: unknown_20_21 --> | `0x20` / 21 | U8 | AIR + AquaAIR | Retained |
| `unknown_20_25` <!-- entity: unknown_20_25 --> | `0x20` / 25 | U8 | AIR + AquaAIR | Retained |
| `unknown_20_26_27` <!-- entity: unknown_20_26_27 --> | `0x20` / 26–27 | U16LE | AIR + AquaAIR | Retained |
| `unknown_20_28_29` <!-- entity: unknown_20_28_29 --> | `0x20` / 28–29 | U16LE | AIR + AquaAIR | Retained |
| `unknown_20_30` <!-- entity: unknown_20_30 --> | `0x20` / 30 | U8 | AIR + AquaAIR | Retained |
| `unknown_20_31` <!-- entity: unknown_20_31 --> | `0x20` / 31 | U8 | AIR + AquaAIR | Retained |
| `unknown_21_74` <!-- entity: unknown_21_74 --> | `0x21` / 74 | U8 | AIR + AquaAIR | P21 |
| `unknown_21_84_85` <!-- entity: unknown_21_84_85 --> | `0x21` / 84–85 | U16LE | AIR + AquaAIR | P21 |
| `unknown_21_87` <!-- entity: unknown_21_87 --> | `0x21` / 87 | U8 | AIR + AquaAIR | P21 |
| `unknown_24_25_26` <!-- entity: unknown_24_25_26 --> | `0x24` / 25–26 | U16LE | AIR + AquaAIR | P24 |
| `unknown_24_27_28` <!-- entity: unknown_24_27_28 --> | `0x24` / 27–28 | U16LE | AIR + AquaAIR | P24 |
| `unknown_24_29_30` <!-- entity: unknown_24_29_30 --> | `0x24` / 29–30 | U16LE | AIR only | P24 |
| `unknown_24_31_32` <!-- entity: unknown_24_31_32 --> | `0x24` / 31–32 | U16LE | AIR only | P24 |
| `unknown_24_33_34` <!-- entity: unknown_24_33_34 --> | `0x24` / 33–34 | U16LE | AIR only | P24 |
| `unknown_24_35_36` <!-- entity: unknown_24_35_36 --> | `0x24` / 35–36 | U16LE | AIR only | P24 |
| `unknown_24_37_38` <!-- entity: unknown_24_37_38 --> | `0x24` / 37–38 | U16LE | AIR + AquaAIR | P24 |
| `unknown_24_55_56` <!-- entity: unknown_24_55_56 --> | `0x24` / 55–56 | U16LE | AIR + AquaAIR | P24 |
| `unknown_24_63_64` <!-- entity: unknown_24_63_64 --> | `0x24` / 63–64 | U16LE | AIR | P24 |
| `unknown_24_65_66` <!-- entity: unknown_24_65_66 --> | `0x24` / 65–66 | U16LE | AIR + AquaAIR | P24 |
| `unknown_24_69_70` <!-- entity: unknown_24_69_70 --> | `0x24` / 69–70 | U16LE | AIR + AquaAIR | P24 |
| `unknown_24_71_72` <!-- entity: unknown_24_71_72 --> | `0x24` / 71–72 | U16LE | AIR + AquaAIR | P24 |
| `unknown_24_73_74` <!-- entity: unknown_24_73_74 --> | `0x24` / 73–74 | U16LE | AIR + AquaAIR | P24 |
| `unknown_24_77_78` <!-- entity: unknown_24_77_78 --> | `0x24` / 77–78 | U16LE | AIR + AquaAIR | P24 |
| `unknown_24_61_62` <!-- entity: unknown_24_61_62 --> | `0x24` / 61–62 | U16LE | AIR | P24 |
| `unknown_24_75_76` <!-- entity: unknown_24_75_76 --> | `0x24` / 75–76 | U16LE | AIR + AquaAIR | P24 |

## Weekly schedules

| Key | Function | Mode; category; enabled by default | Lifetime |
|---|---|---|---|
| `secondary.program_a_schedule` <!-- entity: secondary.program_a_schedule --> | Program A schedule; formatted Comfort periods | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |
| `secondary.program_b_schedule` <!-- entity: secondary.program_b_schedule --> | Program B schedule; formatted Comfort periods | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |
| `secondary.program_c_schedule` <!-- entity: secondary.program_c_schedule --> | Program C schedule; formatted Comfort periods | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |
| `secondary.program_d_schedule` <!-- entity: secondary.program_d_schedule --> | Program D schedule; formatted Comfort periods | Developer; Diagnostic; yes | Retained; read-only. Weekday interpretation is not universally qualified. |

Formatted schedules group equal consecutive days. Non-Comfort means Eco in A/B
and Off in C/D. When ranges exceed 255 characters, a complete 24-character timeline
per day uses C / .; no hours are truncated. Raw schedules are developer-only even
when YAML declares them. No schedule write is implemented.

## Operational and developer diagnostics

All diagnostic sensors are session counters (unit —, integer, no statistical
state class) except the age sensors (s, one decimal). No persistent history is
implied. Recovery uses an internal durable safety budget. Read the
transport [investigation](../research/topics/usb-enumeration/README.md) for descriptor/CDC requests.

| Key | Exact meaning / source | Mode; category; enabled by default | Update / lifetime |
|---|---|---|---|
| `diagnostics.valid_frames` <!-- entity: diagnostics.valid_frames --> | Complete checksum-valid assembled frames | Standard + developer; Diagnostic; no in standard; yes in developer | Local; session state or counter. |
| `diagnostics.last_report_age` <!-- entity: diagnostics.last_report_age --> | Age of last valid report of any type (s) | Standard + developer; Diagnostic; no in standard; yes in developer | Local; session state or counter. |
| `diagnostics.recognized_interruptions` <!-- entity: diagnostics.recognized_interruptions --> | Incomplete report replaced by complete valid frame in the byte stream | Standard + developer; Diagnostic; no in standard; yes in developer | Local; session state or counter. |
| `diagnostics.frame_errors` <!-- entity: diagnostics.frame_errors --> | Rejected + truncated minus recognized interruptions | Standard + developer; Diagnostic; no in standard; yes in developer | Local; session state or counter. |
| `diagnostics.status` <!-- entity: diagnostics.status --> | Current protocol/controller status token | Standard + developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.active_page` <!-- entity: diagnostics.active_page --> | Last active report as 0xNN, or none | Standard + developer; Diagnostic; no in standard; yes in developer | Local; session state or counter. |
| `diagnostics.recovery` <!-- entity: diagnostics.recovery --> | Latest automatic ACK outcome, first report after local TX drain and current wait reason | Standard + developer; Diagnostic; no in standard; yes in developer | Event-driven summary; RAM-only, no full history. See [troubleshooting](troubleshooting.md#recovery-diagnostic). |
| `diagnostics.last_command` <!-- entity: diagnostics.last_command --> | Current/last session transaction status, not Last message | Standard + developer; Diagnostic; no in standard; yes in developer | Local; session state or counter. |
| `diagnostics.usb_mounted` <!-- entity: diagnostics.usb_mounted --> | Current mounted USB bus state | Standard + developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.data_available` <!-- entity: diagnostics.data_available --> | Any current valid report; 100 s on 20, 60 s elsewhere | Standard + developer; Diagnostic; yes | Local; session state or counter. |
| `diagnostics.writes_available` <!-- entity: diagnostics.writes_available --> | Current setting aptitude including limits/session/transport/persistence/serialization | Standard + developer; Diagnostic; no in standard; yes in developer | Local; session state or counter. |

Protocol status can explain automatic recovery waits with `recovery_stale_report`,
`recovery_page_cooldown`, `recovery_rate_limited`,
`recovery_waiting_report` or `recovery_unsupported_report`. `manual_control`
identifies deliberate developer ownership. The [recovery rules](architecture.md#recovery-and-update-boundaries)
define rearming and transaction exclusions.

## Debug commands

All require developer mode, are Diagnostic and **enabled by default when created**.
This is distinct from user diagnostics that default disabled. They are supervised
research primitives, not guaranteed navigation or automatically undone operations.

| Key | Operation | Mode; category; enabled by default | Preconditions / outcome |
|---|---|---|---|
| `ack_20` <!-- entity: ack_20 --> | One 8-byte ACK control: opcode 0x40, report byte 0x20 | Developer; Diagnostic; yes | Idle USB and fresh admissible communication; no fixed ACK interval. May leave 21. 90 s local drain /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_21` <!-- entity: ack_21 --> | One 8-byte ACK control: opcode 0x41, report byte 0x21 | Developer; Diagnostic; yes | Idle USB and fresh admissible communication; no fixed ACK interval. May leave 21. 90 s local drain /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_22` <!-- entity: ack_22 --> | One 8-byte ACK control: opcode 0x42, report byte 0x22 | Developer; Diagnostic; yes | Idle USB and fresh admissible communication; no fixed ACK interval. May leave 21. 90 s local drain /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_23` <!-- entity: ack_23 --> | One 8-byte ACK control: opcode 0x43, report byte 0x23 | Developer; Diagnostic; yes | Idle USB and fresh admissible communication; no fixed ACK interval. May leave 21. 90 s local drain /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_24` <!-- entity: ack_24 --> | One 8-byte ACK control: opcode 0x44, report byte 0x24 | Developer; Diagnostic; yes | Idle USB and fresh admissible communication; no fixed ACK interval. May leave 21. 90 s local drain /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_25` <!-- entity: ack_25 --> | One 8-byte ACK control: opcode 0x45, report byte 0x25 | Developer; Diagnostic; yes | Idle USB and fresh admissible communication; no fixed ACK interval. May leave 21. 90 s local drain /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_26` <!-- entity: ack_26 --> | One 8-byte ACK control: opcode 0x46, report byte 0x26 | Developer; Diagnostic; yes | Idle USB and fresh admissible communication; no fixed ACK interval. May leave 21. 90 s local drain /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_27` <!-- entity: ack_27 --> | One 8-byte ACK control: opcode 0x47, report byte 0x27 | Developer; Diagnostic; yes | Idle USB and fresh admissible communication; no fixed ACK interval. May leave 21. 90 s local drain /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_28` <!-- entity: ack_28 --> | One 8-byte ACK control: opcode 0x48, report byte 0x28 | Developer; Diagnostic; yes | Idle USB and fresh admissible communication; no fixed ACK interval. May leave 21. 90 s local drain /180 s observation; first valid observed report is not proof of requested destination. |
| `pong_13` <!-- entity: pong_13 --> | One 7-byte Pong opcode 0x13 | Developer; Diagnostic; yes | Exact valid Ping 0x4A first, busy/freshness/spacing guards. Not a reliable return from 24; no speculative automatic Pong. |

Navigation ACKs have no fixed minimum interval, subject to the existing
serialization and observation guards. Pong retains its five-second cooldown
after a manual or controller ACK/Pong submission. Their manual hold has no automatic
timeout; see [developer tools](development.md#developer-tools). Logging never
relaxes safety guards.
Developer mode creates tools; detailed traces
also require `raw_logging` and DEBUG level. See [developer tools](development.md#developer-tools) for the current tool set.

The eight candidate report 21 words are exposed raw only in developer mode; report 24 bytes 55–56 have no entities. Their hypotheses remain in the report byte maps.

## Web firmware update

| Key | Availability and behaviour |
| --- | --- |
| `web.firmware_update` <!-- entity: web.firmware_update --> | Web firmware only; native HA Update entity using the ESPHome HTTP updater. An update can interrupt an Aldes operation; K1 journal recovery applies after reboot. |

Web and model packages expose the same standard 0x21 controls, 0x26 energy/cost data and diagnostics. The developer package adds acquisition buttons, technical reports, unknown fields and advanced tools. Distribution adds the stock firmware update entity until adoption.

<a id="experimental-tflow-readings"></a>

## T.Flow readings

These keys apply only to `profile: TFLOW`, available through remote ESPHome
packages and, for Hygro+ with integrated VMC, the Web Installer. Other T.Flow
variants and energy measurements remain experimental. For compatibility and
usage limits, see the [user guide](tflow.md),
[availability/error invariants](architecture.md#tflow-availability-and-errors) and
[community mapping](../research/topics/tflow/README.md#community-mapping).

**Main** means supplied by `packages/tflow.yaml`. **Developer** identifies the
eight additional diagnostics supplied by `packages/tflow-developer.yaml`, enabled
by default for either model with or without VMC. This package does not use the
T.One `developer_mode` option. **Main + VMC** means included only when
`integrated_vmc: 'true'` (the default); explicit ventilation entities are rejected
when it is false. Exposure does not imply hardware validation. Energy counters
have no state class pending reset/rollover evidence and cannot yet be used in
the HA Energy dashboard.

| Key | Interpretation | Unit; category | Exposure |
|---|---|---|---|
| `target_temperature` <!-- entity: tflow.target_temperature --> | Optimistic Number with telemetry confirmation; 50–65 °C for both models, 0.5 °C steps | °C; normal | Main |
| `operating_mode` <!-- entity: tflow.operating_mode --> | Optimistic Select: Auto/Boost/Comfort/Vacation; provisional readback mapping, unknown codes leave Select unknown | None; normal | Main |
| `comfort_days` <!-- entity: tflow.comfort_days --> | Local command draft, 1–254 days, default 1; no duration telemetry or automatic confirmation | d; config | Main |
| `vacation_days` <!-- entity: tflow.vacation_days --> | Local command draft, 1–254 days, default 2; no duration telemetry or automatic confirmation | d; config | Main |
| `dhw_setpoint` <!-- entity: tflow.dhw_setpoint --> | Observed ECS setpoint | °C; normal | Main |
| `hp_temperature` <!-- entity: tflow.hp_temperature --> | Heat-pump temperature | °C; normal | Main |
| `vmc_temperature` <!-- entity: tflow.vmc_temperature --> | Optional ventilation temperature | °C; diagnostic | Main + VMC |
| `evaporator_temperature` <!-- entity: tflow.evaporator_temperature --> | Evaporator temperature | °C; normal | Main |
| `dhw_top_temperature` <!-- entity: tflow.dhw_top_temperature --> | Tank top temperature | °C; normal | Main |
| `dhw_bottom_temperature` <!-- entity: tflow.dhw_bottom_temperature --> | Tank bottom temperature | °C; normal | Main |
| `hp_power` <!-- entity: tflow.hp_power --> | PAC electrical power | W; normal | Main |
| `state_raw` <!-- entity: tflow.state_raw --> | Composite state byte | None; diagnostic | Developer |
| `heating_mode_code` <!-- entity: tflow.heating_mode_code --> | Mode code; no label | None; diagnostic | Main |
| `dhw_level_raw` <!-- entity: tflow.dhw_level_raw --> | Raw level 0–3; not percent | None; diagnostic | Main |
| `counter_1_raw` <!-- entity: tflow.counter_1_raw --> | Unidentified raw counter | None; diagnostic | Developer |
| `counter_2_raw` <!-- entity: tflow.counter_2_raw --> | Unidentified raw counter | None; diagnostic | Developer |
| `off_peak_input_raw` <!-- entity: tflow.off_peak_input_raw --> | HC input byte; polarity unknown | None; diagnostic | Developer |
| `comp_c` <!-- entity: tflow.comp_c --> | Community C reading; physical meaning and unit unknown | None; diagnostic | Developer |
| `comp_r` <!-- entity: tflow.comp_r --> | Community R reading; physical meaning and unit unknown | None; diagnostic | Developer |
| `dp_raw` <!-- entity: tflow.dp_raw --> | Raw DP; unit unknown | None; diagnostic | Developer |
| `ventilation_flow` <!-- entity: tflow.ventilation_flow --> | Optional community flow; unit unknown | None; diagnostic | Main + VMC |
| `ventilation_speed` <!-- entity: tflow.ventilation_speed --> | Optional presumed ventilation speed | rpm; diagnostic | Main + VMC |
| `vmc_energy` <!-- entity: tflow.vmc_energy --> | Optional VMC energy counter | kWh; diagnostic | Main + VMC |
| `hp_energy` <!-- entity: tflow.hp_energy --> | PAC energy counter | kWh; normal | Main |
| `resistance_energy` <!-- entity: tflow.resistance_energy --> | Resistance energy counter | kWh; normal | Main |
| `total_energy` <!-- entity: tflow.total_energy --> | Sum VMC + PAC + resistance | kWh; normal | Main |
| `dhw_energy` <!-- entity: tflow.dhw_energy --> | Sum PAC + resistance | kWh; normal | Main |
| `filter_wear` <!-- entity: tflow.filter_wear --> | Optional filter wear; no replacement-interval claim | %; diagnostic | Main + VMC |
| `hp_active_raw` <!-- entity: tflow.hp_active_raw --> | Raw PAC-active byte | None; diagnostic | Developer |
| `resistance_request` <!-- entity: tflow.resistance_request --> | Resistance request indicator | Boolean; diagnostic | Main |
| `hp_request` <!-- entity: tflow.hp_request --> | PAC request indicator | Boolean; diagnostic | Main |
| `resistance_active` <!-- entity: tflow.resistance_active --> | Supposed resistance logical feedback | Boolean; diagnostic | Main |
| `hp_active` <!-- entity: tflow.hp_active --> | PAC activity; unrecognized samples ignored | Boolean; diagnostic | Main |
| `software` <!-- entity: tflow.software --> | Raw software version as two hexadecimal characters | Text; diagnostic | Main |

### T.Flow diagnostics

Keys are nested under `diagnostics` in this profile and included by the main
package, independently of model, VMC and developer diagnostics. They are local,
classified as diagnostic entities. **Last command result**, **USB mounted**,
**Data available** and **T.Flow reception status** are enabled by default.
The counters (including **RX bytes**), report age and **USB capture status** are
disabled by default. **Heating mode code**, **Software raw hex** and
**Ventilation flow without confirmed unit** also default disabled; other readings
and commands remain enabled. The developer package enables all of them. Capture loss and
fresh-report availability are separate.

| Key | Function |
|---|---|
| `rx_bytes` <!-- entity: tflow.diagnostics.rx_bytes --> | Consumed byte count since boot; included, disabled by default |
| `valid_frames` <!-- entity: tflow.diagnostics.valid_frames --> | Structurally valid reconstructions; publication may be withheld after a fault |
| `invalid_frames` <!-- entity: tflow.diagnostics.invalid_frames --> | Rejected structural/checksum candidates |
| `truncated_frames` <!-- entity: tflow.diagnostics.truncated_frames --> | Abandoned partial reconstructions |
| `report_age` <!-- entity: tflow.diagnostics.report_age --> | Age of last accepted report in seconds, even after invalidation; unknown until first report |
| `last_command` <!-- entity: tflow.diagnostics.last_command --> | Distinguishes local request, telemetry confirmation and failure; durations never confirmed by mode alone |
| `status` <!-- entity: tflow.diagnostics.status --> | `waiting_for_host`, `waiting_for_report`, `receiving`, `rx_loss`, `stale` or `stopped` |
| `capture_status` <!-- entity: tflow.diagnostics.capture_status --> | `capturing_stream`, `waiting_for_link` or `stopped`; does not certify losslessness |
| `usb_mounted` <!-- entity: tflow.diagnostics.usb_mounted --> | Current USB mounted and not suspended |
| `data_available` <!-- entity: tflow.diagnostics.data_available --> | Fresh valid report; individual fields may be unknown |

## InspirAIR entities

The InspirAIR package enables all its readings and diagnostics by default,
including **RX bytes** (`diagnostics.rx_bytes`, consumed bytes since boot).
See the [InspirAIR reference](inspirair.md) for the read-only register catalogue,
reception diagnostics and experimental hardware limitations.
