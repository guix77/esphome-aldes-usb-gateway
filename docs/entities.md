# Entity catalogue

Keys below are relative to `aldes_usb`; offsets are zero-based in a complete
frame. This catalogue includes optional, experimental and developer entities.
The configuration [reference](configuration.md) covers scalar settings.

## How to read this catalogue

**Created** and **enabled in HA** are different. Except `last_message` and the
developer reconnect/reset defaults, every entity must be declared in YAML.
The packages choose a subset; see their files for exact names. All configured
user entities are enabled by default unless a row says otherwise. Diagnostic
category does not itself mean disabled. Explicit `disabled_by_default` overrides
are supported; an existing HA registry choice takes precedence on update.

**P21** means refreshed on a valid active report 21 (nominal observed cadence
about 20 s, not a polling promise), unavailable on page change, trust/USB loss or
age >60 s. **P24** means live report 24 only, immediately NaN on leaving the page,
explicit monitoring exit, communication/freshness loss (>60 s). **Retained** means
last received valid value remains in RAM between reports and PAC disconnection,
without TTL or flash copy, and starts unknown after ESP32 reboot. **Local** means
controller/USB state; recalculated about once per second and on events, changed
publications only; age fields at most once per 10 s. These are publication rules,
not HA Recorder retention; see [data policy](data-policy.md).

All values use actual observations. Only accepted settings get a bounded climate/
select display overlay; true report values still exclusively authorize writes and
confirm readback. Command buttons are stateless, never a persistent queue.
**AIR evidence** is limited to the [compatibility matrix](compatibility.md).
AquaAIR and K4–K6 remain experimental even if an entity is enabled by default.

## Normal controls and report 21 fields

| Key | Function / source / unit | Category; enabled; developer | Availability / action / evidence |
|---|---|---|---|
| `zones.climate` <!-- entity: zones.climate --> | K1–K6 target: 21[13+2i] LE16 /100 °C; global mode 21[81]; current temperature 21[53+2i] S16 /100 or external sensor | Normal; yes; no | P21; guarded setting/individual OFF and restore. One confirmed nonzero target in preferences. AIR K1–K3 writes, K1 OFF/software restart checked; incompatible global mode refused. |
| `zones.temperature` <!-- entity: zones.temperature --> | K1–K6 PAC temperature, 21[53+2i] S16 /100 °C | Normal; yes; no | P21; zero/FFFF invalidated; AIR compared with local sensors, unused zones unqualified. |
| `air_mode` <!-- entity: air_mode --> | 21[81], Off / Heating comfort, eco, program A/B / Cooling comfort, boost, program C/D | Normal; yes; no | P21; guarded masked 0x10 write, affects all zones. Selected AIR heating/global modes checked; cooling not qualified. |
| `ecs_mode` <!-- entity: ecs_mode --> | AquaAIR 21[82], Off/On/Boost | Normal; yes; no | P21; guarded masked 0x10 write; AquaAIR hardware unqualified. Omitted from AIR packages. |
| `ecs_level` <!-- entity: ecs_level --> | AquaAIR 21[73], 0–100 % raw gauge | Normal; yes; no | P21; not a temperature, raw 24 valid; community/IHM interpretation. |
| `active_temperature_setback` <!-- entity: active_temperature_setback --> | 21[75–76], LE16 /100 °C; temperature/measurement | Diagnostic; disabled; no | P21; AIR 0→2→0 with one-cycle delay, effective setback not writable configuration. |
| `valve_routing` <!-- entity: valve_routing --> | 21[83], text candidate: Air/Domestic hot water/Safety standby or unknown numeric label | Diagnostic; disabled; no | P21; unconfirmed USB mapping, constant Air on tested AIR; not a vent position. |
| `pac_clock` <!-- entity: pac_clock --> | 21[77–80], FAT LE32 local clock → UTC ISO8601 timestamp | Diagnostic; disabled; no | P21; requires time_id/PAC timezone, no network sync required to decode; invalid/nonexistent local dates unavailable; ambiguous fall-back uses ESPHome choice. No clock write. |
| `vacation_departure` <!-- entity: vacation_departure --> | 21[5–8], FAT LE32 → UTC timestamp | Normal; yes; no | Retained; new zero/invalid field clears it. Requires time_id; AIR owner checked winter dates. |
| `vacation_return` <!-- entity: vacation_return --> | 21[9–12], FAT LE32 → UTC timestamp | Normal; yes; no | Retained; independent of departure. Same timezone rules; no vacation creation. |
| `clear_vacation` <!-- entity: clear_vacation --> | One masked settings 0x10 command clearing both vacation fields | Normal; yes; no | allow_writes, fresh write-ready P21, idle/healthy persistence; one send, matching post-delivery readback, no replay; owner-reported AIR confirmation. |
| `last_message` <!-- entity: last_message --> | Local connection/request/refusal/result feedback; default name Last message | Diagnostic; yes; no | Retained until next relevant event; not live telemetry or a success proof. No NVS. |

Ordinary settings require mounted current USB generation, healthy persistence,
`allow_writes`, fresh active 21, admissible mode/target and no competing operation.
A clean startup may enable writes on the first report; genuine faults require
three fresh reports; normal navigation on a stabilized connection needs one.
USB pending ≤90 s, then readback ≤60 s; no automatic retry. Targets use exact 0.5 °C
steps and effective mode limits. Special zero is only individual OFF.

## Acquisition actions

Diagnostic category, enabled when configured, no developer gate. Read-request
navigation can still need write permission and temporary-return authorization
because the destination is not deterministic. All share the same serialization,
six-control/six-minute access budget and fresh-evidence checks described in
[acquisition](automatic-acquisition.md). Results do not replace missing evidence.

| Key | Target / effect | Category; enabled; developer | Behaviour / validation |
|---|---|---|---|
| `refresh_system_information` <!-- entity: refresh_system_information --> | Request new 0x20 | Diagnostic; yes; no | One bounded request; Last message progress/partial result. 24 monitoring has 1–60 min timer, then guarded return attempt. AIR owner-reported checks; not deterministic page selection. |
| `refresh_tariffs_and_limits` <!-- entity: refresh_tariffs_and_limits --> | Request new 0x22 | Diagnostic; yes; no | One bounded request; Last message progress/partial result. 24 monitoring has 1–60 min timer, then guarded return attempt. AIR owner-reported checks; not deterministic page selection. |
| `refresh_weekly_schedules` <!-- entity: refresh_weekly_schedules --> | Request new 0x23 | Diagnostic; yes; no | One bounded request; Last message progress/partial result. 24 monitoring has 1–60 min timer, then guarded return attempt. AIR owner-reported checks; not deterministic page selection. |
| `start_technical_monitoring` <!-- entity: start_technical_monitoring --> | Request new 0x24 | Diagnostic; yes; no | One bounded request; Last message progress/partial result. 24 monitoring has 1–60 min timer, then guarded return attempt. AIR owner-reported checks; not deterministic page selection. |
| `resume_normal_operation` <!-- entity: resume_normal_operation --> | Request new 0x21 / return to normal operation | Diagnostic; yes; no | One bounded request; Last message progress/partial result. 24 monitoring has 1–60 min timer, then guarded return attempt. AIR owner-reported checks; not deterministic page selection. |

## Effective local limits

| Key | Source / unit | Category; enabled; developer | Availability / evidence |
|---|---|---|---|
| `effective_heating_min` <!-- entity: effective_heating_min --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Diagnostic; disabled; no | Local; effective heating min; available without 22, no PAC limit write. Change-sensitive publication, functional cache only for PAC limits. |
| `effective_heating_max` <!-- entity: effective_heating_max --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Diagnostic; disabled; no | Local; effective heating max; available without 22, no PAC limit write. Change-sensitive publication, functional cache only for PAC limits. |
| `effective_cooling_min` <!-- entity: effective_cooling_min --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Diagnostic; disabled; no | Local; effective cooling min; available without 22, no PAC limit write. Change-sensitive publication, functional cache only for PAC limits. |
| `effective_cooling_max` <!-- entity: effective_cooling_max --> | PAC22 → identity-bound cache → YAML → built-in; °C, temperature | Diagnostic; disabled; no | Local; effective cooling max; available without 22, no PAC limit write. Change-sensitive publication, functional cache only for PAC limits. |
| `temperature_limits_source` <!-- entity: temperature_limits_source --> | Text report_22 / persistent / yaml / builtin | Diagnostic; disabled; no | Local; follows effective limit resolution; software checks, observed AIR limits 16–24 /22–31. |

## Secondary numeric entities

All are read-only. The unit, device class and statistical class below are schema
metadata; no state class is implied when `—` is shown. Numeric accuracy is two
decimals except tariffs (three) and fan speed (one). Values refresh only on the
corresponding valid report; periodic energy is 15 min in packages, technical
acquisition remains on demand by default.

| Key | Field / encoding; unit / device class / state class | Category; enabled; developer | Lifetime / evidence |
|---|---|---|---|
| `secondary.top_version` <!-- entity: secondary.top_version --> | 20[5–6] LE16 raw version; — / — / — | Diagnostic; yes; no | Retained; versions/limits/tariffs observed AIR. TOP corroborated by Modbus; unknown subversion bits not decoded. |
| `secondary.bottom_version` <!-- entity: secondary.bottom_version --> | 20[9–10] LE16 raw version; — / — / — | Diagnostic; yes; no | Retained; versions/limits/tariffs observed AIR. TOP corroborated by Modbus; unknown subversion bits not decoded. |
| `secondary.heating_minimum` <!-- entity: secondary.heating_minimum --> | 22[9–10] LE16 /100; °C / temperature / measurement | Diagnostic; yes; no | Retained; versions/limits/tariffs observed AIR. TOP corroborated by Modbus; unknown subversion bits not decoded. |
| `secondary.heating_maximum` <!-- entity: secondary.heating_maximum --> | 22[11–12] LE16 /100; °C / temperature / measurement | Diagnostic; yes; no | Retained; versions/limits/tariffs observed AIR. TOP corroborated by Modbus; unknown subversion bits not decoded. |
| `secondary.cooling_minimum` <!-- entity: secondary.cooling_minimum --> | 22[13–14] LE16 /100; °C / temperature / measurement | Diagnostic; yes; no | Retained; versions/limits/tariffs observed AIR. TOP corroborated by Modbus; unknown subversion bits not decoded. |
| `secondary.cooling_maximum` <!-- entity: secondary.cooling_maximum --> | 22[15–16] LE16 /100; °C / temperature / measurement | Diagnostic; yes; no | Retained; versions/limits/tariffs observed AIR. TOP corroborated by Modbus; unknown subversion bits not decoded. |
| `secondary.peak_energy_tariff` <!-- entity: secondary.peak_energy_tariff --> | 22[87–88] LE16 /1000; €/kWh / — / — | Diagnostic; yes; no | Retained; versions/limits/tariffs observed AIR. TOP corroborated by Modbus; unknown subversion bits not decoded. |
| `secondary.off_peak_energy_tariff` <!-- entity: secondary.off_peak_energy_tariff --> | 22[89–90] LE16 /1000; €/kWh / — / — | Diagnostic; yes; no | Retained; versions/limits/tariffs observed AIR. TOP corroborated by Modbus; unknown subversion bits not decoded. |
| `secondary.outside_temperature` <!-- entity: secondary.outside_temperature --> | 24[45–46] S16 /100; °C / temperature / measurement | Normal; yes; no | P24; AIR IHM comparison; fan and four named probes confirmed; no vent state inferred. |
| `secondary.indoor_fan_speed` <!-- entity: secondary.indoor_fan_speed --> | 24[39–40] U16 /10; rpm / — / measurement | Diagnostic; enabled on AIR, disabled on AquaAIR; no | P24; AIR IHM comparison; fan and four named probes confirmed; no vent state inferred. |
| `secondary.air_coil_th5_temperature` <!-- entity: secondary.air_coil_th5_temperature --> | AIR 24[51–52] S16 /100; °C / temperature / measurement | Diagnostic; yes; no | P24; AIR IHM comparison; fan and four named probes confirmed; no vent state inferred. |
| `secondary.air_coil_th6_temperature` <!-- entity: secondary.air_coil_th6_temperature --> | AIR 24[53–54] S16 /100; °C / temperature / measurement | Diagnostic; yes; no | P24; AIR IHM comparison; fan and four named probes confirmed; no vent state inferred. |
| `secondary.gas_line_th3_temperature` <!-- entity: secondary.gas_line_th3_temperature --> | AIR 24[59–60] S16 /100; °C / temperature / measurement | Diagnostic; yes; no | P24; AIR IHM comparison; fan and four named probes confirmed; no vent state inferred. |
| `secondary.outdoor_exchanger_thor1_temperature` <!-- entity: secondary.outdoor_exchanger_thor1_temperature --> | AIR 24[67–68] S16 /100; °C / temperature / measurement | Diagnostic; yes; no | P24; AIR IHM comparison; fan and four named probes confirmed; no vent state inferred. |
| `secondary.compressor_target_frequency` <!-- entity: secondary.compressor_target_frequency --> | AIR 24[41–42] U16 /10; Hz / frequency / measurement | Diagnostic; disabled; no | P24; AIR IHM comparison; fan and four named probes confirmed; no vent state inferred. |
| `secondary.compressor_frequency` <!-- entity: secondary.compressor_frequency --> | AIR 24[43–44] U16 /10; Hz / frequency / measurement | Diagnostic; disabled; no | P24; AIR IHM comparison; fan and four named probes confirmed; no vent state inferred. |
| `secondary.dhw_top_temperature` <!-- entity: secondary.dhw_top_temperature --> | AquaAIR 24[47–48] S16 /100; °C / temperature / measurement | Diagnostic; disabled; no | P24; AquaAIR community mapping, unqualified on hardware. |
| `secondary.dhw_bottom_temperature` <!-- entity: secondary.dhw_bottom_temperature --> | AquaAIR 24[49–50] S16 /100; °C / temperature / measurement | Diagnostic; disabled; no | P24; AquaAIR community mapping, unqualified on hardware. |
| `secondary.gas_temperature` <!-- entity: secondary.gas_temperature --> | AquaAIR 24[57–58] S16 /100; °C / temperature / measurement | Diagnostic; disabled; no | P24; AquaAIR community mapping, unqualified on hardware. |
| `secondary.outside_exchanger_temperature` <!-- entity: secondary.outside_exchanger_temperature --> | AquaAIR 24[61–62] S16 /100; °C / temperature / measurement | Diagnostic; disabled; no | P24; AquaAIR community mapping, unqualified on hardware. |
| `secondary.compressor_outlet_temperature` <!-- entity: secondary.compressor_outlet_temperature --> | AquaAIR 24[75–76] S16 /100; °C / temperature / measurement | Diagnostic; disabled; no | P24; AquaAIR community mapping, unqualified on hardware. |
| `secondary.dhw_energy` <!-- entity: secondary.dhw_energy --> | 26[149–152] U32; kWh / energy / total_increasing | Normal; yes; no | Retained; AIR totals/IHM checks; DHW not qualified. Costs are PAC estimates recalculated at changed tariffs, not historic bills. |
| `secondary.cooling_energy` <!-- entity: secondary.cooling_energy --> | 26[153–156] U32; kWh / energy / total_increasing | Normal; yes; no | Retained; AIR totals/IHM checks; DHW not qualified. Costs are PAC estimates recalculated at changed tariffs, not historic bills. |
| `secondary.heating_energy` <!-- entity: secondary.heating_energy --> | 26[157–160] U32; kWh / energy / total_increasing | Normal; yes; no | Retained; AIR totals/IHM checks; DHW not qualified. Costs are PAC estimates recalculated at changed tariffs, not historic bills. |
| `secondary.total_energy` <!-- entity: secondary.total_energy --> | 26 sum of DHW+cooling+heating; kWh / energy / total_increasing | Normal; yes; no | Retained; AIR totals/IHM checks; DHW not qualified. Costs are PAC estimates recalculated at changed tariffs, not historic bills. |
| `secondary.dhw_cost` <!-- entity: secondary.dhw_cost --> | 26[161–164] U32 /1000; EUR / monetary / total | Diagnostic; disabled; no | Retained; AIR totals/IHM checks; DHW not qualified. Costs are PAC estimates recalculated at changed tariffs, not historic bills. |
| `secondary.cooling_cost` <!-- entity: secondary.cooling_cost --> | 26[165–168] U32 /1000; EUR / monetary / total | Diagnostic; enabled on AIR, disabled on AquaAIR; no | Retained; AIR totals/IHM checks; DHW not qualified. Costs are PAC estimates recalculated at changed tariffs, not historic bills. |
| `secondary.heating_cost` <!-- entity: secondary.heating_cost --> | 26[169–172] U32 /1000; EUR / monetary / total | Diagnostic; enabled on AIR, disabled on AquaAIR; no | Retained; AIR totals/IHM checks; DHW not qualified. Costs are PAC estimates recalculated at changed tariffs, not historic bills. |
| `secondary.total_cost` <!-- entity: secondary.total_cost --> | 26 sum of DHW+cooling+heating; EUR / monetary / total | Diagnostic; enabled on AIR, disabled on AquaAIR; no | Retained; AIR totals/IHM checks; DHW not qualified. Costs are PAC estimates recalculated at changed tariffs, not historic bills. |

## Weekly schedules

| Key | Source / encoding | Category; enabled; developer | Lifetime / evidence |
|---|---|---|---|
| `secondary.program_a` <!-- entity: secondary.program_a --> | 23[5–32], seven LE32 days, low 24 bits hour flags (LSB=00:00); seven raw hex masks | Diagnostic; yes; required | Retained; read-only. Monday-first community interpretation, one Monday interval changed by owner; all weekday alignments not qualified. Upper byte unknown. |
| `secondary.program_a_schedule` <!-- entity: secondary.program_a_schedule --> | 23[5–32], seven LE32 days, low 24 bits hour flags (LSB=00:00); formatted Comfort periods | Normal; yes; no | Retained; read-only. Monday-first community interpretation, one Monday interval changed by owner; all weekday alignments not qualified. Upper byte unknown. |
| `secondary.program_b` <!-- entity: secondary.program_b --> | 23[33–60], seven LE32 days, low 24 bits hour flags (LSB=00:00); seven raw hex masks | Diagnostic; yes; required | Retained; read-only. Monday-first community interpretation, one Monday interval changed by owner; all weekday alignments not qualified. Upper byte unknown. |
| `secondary.program_b_schedule` <!-- entity: secondary.program_b_schedule --> | 23[33–60], seven LE32 days, low 24 bits hour flags (LSB=00:00); formatted Comfort periods | Normal; yes; no | Retained; read-only. Monday-first community interpretation, one Monday interval changed by owner; all weekday alignments not qualified. Upper byte unknown. |
| `secondary.program_c` <!-- entity: secondary.program_c --> | 23[61–88], seven LE32 days, low 24 bits hour flags (LSB=00:00); seven raw hex masks | Diagnostic; yes; required | Retained; read-only. Monday-first community interpretation, one Monday interval changed by owner; all weekday alignments not qualified. Upper byte unknown. |
| `secondary.program_c_schedule` <!-- entity: secondary.program_c_schedule --> | 23[61–88], seven LE32 days, low 24 bits hour flags (LSB=00:00); formatted Comfort periods | Normal; yes; no | Retained; read-only. Monday-first community interpretation, one Monday interval changed by owner; all weekday alignments not qualified. Upper byte unknown. |
| `secondary.program_d` <!-- entity: secondary.program_d --> | 23[89–116], seven LE32 days, low 24 bits hour flags (LSB=00:00); seven raw hex masks | Diagnostic; yes; required | Retained; read-only. Monday-first community interpretation, one Monday interval changed by owner; all weekday alignments not qualified. Upper byte unknown. |
| `secondary.program_d_schedule` <!-- entity: secondary.program_d_schedule --> | 23[89–116], seven LE32 days, low 24 bits hour flags (LSB=00:00); formatted Comfort periods | Normal; yes; no | Retained; read-only. Monday-first community interpretation, one Monday interval changed by owner; all weekday alignments not qualified. Upper byte unknown. |

Formatted schedules group equal consecutive days. Non-Comfort means Eco in A/B
and Off in C/D. When ranges exceed 255 characters, a complete 24-character timeline
per day uses C / .; no hours are truncated. Raw schedules are developer-only even
when YAML declares them. No schedule write is implemented.

## Operational and developer diagnostics

All diagnostic sensors are session counters (unit —, integer, no statistical
state class) except the age sensors (s, one decimal). No persistent history is
implied. Exposed `recovery_attempts` reflects the durable safety budget. Read the
transport [investigation](usb-diagnostics.md) for descriptor/CDC requests.

| Key | Exact meaning / source | Category; enabled; developer | Update / lifetime |
|---|---|---|---|
| `diagnostics.report_age` <!-- entity: diagnostics.report_age --> | Age of last valid report 21 (s), NaN before report 21 | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.rx_packets` <!-- entity: diagnostics.rx_packets --> | RX packets copied by USB driver | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.valid_frames` <!-- entity: diagnostics.valid_frames --> | Complete checksum-valid assembled frames | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.invalid_frames` <!-- entity: diagnostics.invalid_frames --> | Legacy aggregate rejected + truncated, includes recognized interruptions | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.usb_errors` <!-- entity: diagnostics.usb_errors --> | USB RX errors plus rearm errors | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.queue_overflows` <!-- entity: diagnostics.queue_overflows --> | USB receive-queue losses | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.get_line_coding` <!-- entity: diagnostics.get_line_coding --> | Host CDC GET_LINE_CODING requests, not a command | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.set_line_coding` <!-- entity: diagnostics.set_line_coding --> | Host CDC SET_LINE_CODING requests | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.set_control_line_state` <!-- entity: diagnostics.set_control_line_state --> | Host CDC SET_CONTROL_LINE_STATE requests | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.send_break` <!-- entity: diagnostics.send_break --> | Host CDC SEND_BREAK requests | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.recovery_attempts` <!-- entity: diagnostics.recovery_attempts --> | Session recovery reservations / safety budget | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.device_descriptors` <!-- entity: diagnostics.device_descriptors --> | USB device-descriptor requests | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.configuration_descriptors` <!-- entity: diagnostics.configuration_descriptors --> | USB configuration-descriptor requests | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.string_descriptors` <!-- entity: diagnostics.string_descriptors --> | USB string-descriptor requests | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.trace_drops` <!-- entity: diagnostics.trace_drops --> | Bounded USB trace queue drops | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.bus_resets` <!-- entity: diagnostics.bus_resets --> | Observed USB bus resets | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.last_report_age` <!-- entity: diagnostics.last_report_age --> | Age of last valid report of any type (s) | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.recognized_interruptions` <!-- entity: diagnostics.recognized_interruptions --> | Incomplete report replaced by complete valid frame at packet boundary | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.frame_errors` <!-- entity: diagnostics.frame_errors --> | Rejected + truncated minus recognized interruptions | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.report24_age` <!-- entity: diagnostics.report24_age --> | Age since last valid report 24 (s) | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.report26_age` <!-- entity: diagnostics.report26_age --> | Age since last valid report 26 (s) | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.status` <!-- entity: diagnostics.status --> | Current protocol/controller status token | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.active_page` <!-- entity: diagnostics.active_page --> | Last active report as 0xNN, or none | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.last_command` <!-- entity: diagnostics.last_command --> | Current/last session transaction status, not Last message | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.usb_mounted` <!-- entity: diagnostics.usb_mounted --> | Current mounted USB bus state | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.data_available` <!-- entity: diagnostics.data_available --> | Any current valid report; 100 s on 20, 60 s elsewhere | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.command_pending` <!-- entity: diagnostics.command_pending --> | Session ordinary setting transaction pending | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.report21_fresh` <!-- entity: diagnostics.report21_fresh --> | Session report 21 availability/freshness, not write permission | Diagnostic; yes; required | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |
| `diagnostics.writes_available` <!-- entity: diagnostics.writes_available --> | Current setting aptitude incl permission, limits/session/transport/persistence/serialization | Diagnostic; disabled; no | Local; ages ≤one publication/10 s, other values on changes/events and loop diagnostics. No NVS state replay; safety budget separately persisted. |

## Debug commands

All require developer mode, are Diagnostic and **enabled by default when created**.
This is distinct from user diagnostics that default disabled. They are supervised
research primitives, not guaranteed navigation or automatically undone operations.

| Key | Operation | Category; enabled; developer | Preconditions / outcome |
|---|---|---|---|
| `ack_20` <!-- entity: ack_20 --> | One 8-byte ACK control: opcode 0x40, report byte 0x20 | Diagnostic; yes; required | Idle USB, fresh admissible communication and spacing; no allow_writes required. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_21` <!-- entity: ack_21 --> | One 8-byte ACK control: opcode 0x41, report byte 0x21 | Diagnostic; yes; required | Idle USB, fresh admissible communication and spacing; no allow_writes required. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_22` <!-- entity: ack_22 --> | One 8-byte ACK control: opcode 0x42, report byte 0x22 | Diagnostic; yes; required | Idle USB, fresh admissible communication and spacing; no allow_writes required. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_23` <!-- entity: ack_23 --> | One 8-byte ACK control: opcode 0x43, report byte 0x23 | Diagnostic; yes; required | Idle USB, fresh admissible communication and spacing; no allow_writes required. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_24` <!-- entity: ack_24 --> | One 8-byte ACK control: opcode 0x44, report byte 0x24 | Diagnostic; yes; required | Idle USB, fresh admissible communication and spacing; no allow_writes required. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_25` <!-- entity: ack_25 --> | One 8-byte ACK control: opcode 0x45, report byte 0x25 | Diagnostic; yes; required | Idle USB, fresh admissible communication and spacing; no allow_writes required. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_26` <!-- entity: ack_26 --> | One 8-byte ACK control: opcode 0x46, report byte 0x26 | Diagnostic; yes; required | Idle USB, fresh admissible communication and spacing; no allow_writes required. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_27` <!-- entity: ack_27 --> | One 8-byte ACK control: opcode 0x47, report byte 0x27 | Diagnostic; yes; required | Idle USB, fresh admissible communication and spacing; no allow_writes required. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `ack_28` <!-- entity: ack_28 --> | One 8-byte ACK control: opcode 0x48, report byte 0x28 | Diagnostic; yes; required | Idle USB, fresh admissible communication and spacing; no allow_writes required. May leave 21. 90 s delivery /180 s observation; first valid observed report is not proof of requested destination. |
| `pong_13` <!-- entity: pong_13 --> | One 7-byte Pong opcode 0x13 | Diagnostic; yes; required | Exact valid Ping 0x4A first, busy/freshness/spacing guards; no allow_writes. Not a reliable return from 24; no speculative automatic Pong. |
| `experimental_k1_plus` <!-- entity: experimental_k1_plus --> | One masked K1 +0.5 °C write | Diagnostic; yes; required | Also allow_writes; configured K1, ≤60 s same-generation 21/24 K1, known active 21 heating/cooling mode, half-degree current and target in effective limits, persistence healthy and idle. No return journal or automatic undo. New matching 21 confirms readback, not causation. |
| `experimental_k1_minus` <!-- entity: experimental_k1_minus --> | One masked K1 −0.5 °C write | Diagnostic; yes; required | Also allow_writes; configured K1, ≤60 s same-generation 21/24 K1, known active 21 heating/cooling mode, half-degree current and target in effective limits, persistence healthy and idle. No return journal or automatic undo. New matching 21 confirms readback, not causation. |
| `reconnect_usb` <!-- entity: reconnect_usb --> | Soft USB detach/attach, at least 1 s apart | Diagnostic; yes; required | Idle, healthy persistence, no concurrent restart/acquisition/transaction. No application frame or replay. No guaranteed PAC return to 21. |
| `reset_usb` <!-- entity: reset_usb --> | Full esp_tinyusb uninstall/install, ≥1 s off, ≥5 s manual cooldown | Diagnostic; yes; required | Idle/healthy persistence; independent of automatic 3/hour restart budget. No settings replay, failed teardown fatal; reset does not guarantee navigation. |

Manual ACK/Pong spacing is five seconds. Logging never relaxes safety guards.
Developer mode creates tools but is independent of `allow_writes`; detailed traces
also require `raw_logging` and DEBUG level. Removed Advance, unchanged-K1 and K6
write tools are historical observations only; see [migration](development.md).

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

Raw payloads and boot replay are logs, not HA entities; see the [Discovery guide](discovery.md). Unknown K7–K10 words and report24 55–56 have no entities. Their hypotheses remain in the report byte maps.

## Web firmware update

| Key | Availability and behaviour |
| --- | --- |
| `web.firmware_update` <!-- entity: web.firmware_update --> | Web firmware only; native HA Update entity wrapping the internal HTTP updater. Refuses installation while T.One is busy or a durable return is unresolved. Commands and polling pause during installation; failure releases the lock. No permission switch. |

Web firmware exposes only the 0x21 user controls and 0x26 energy/cost data, plus basic availability. It does not expose the advanced package's acquisition buttons, tariff fields or technical measurements.
