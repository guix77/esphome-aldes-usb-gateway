# T.Flow telemetry and commands

Protocol evidence and community hardware feedback for the `TFLOW` profile.
Current support, installation and behavior are documented in the
[T.Flow guide](../../../docs/tflow.md). Hardware evidence covers one Hygro+
B200-FAN with integrated VMC and ESP32-S3 N16R8; other variants remain unqualified.

## Sources and pinned revisions

Reviewed 1 December 2026:

| Source | Revision | Material examined |
|---|---|---|
| [Neuvidor/Open-connect-box](https://github.com/Neuvidor/Open-connect-box/tree/6205012a3b093ccdb9417776ef3fbc7bea4e4a3e) | `6205012a3b093ccdb9417776ef3fbc7bea4e4a3e` | Pico `ualdes.py`, `main.py`, `config.py`, MIT license and STM32 ELF |
| [YannDoublet/Open-connect-box](https://github.com/YannDoublet/Open-connect-box/tree/be34eefb36d84473388cc78c8bd5c6ef037bf709) | `be34eefb36d84473388cc78c8bd5c6ef037bf709` | Pico decoder, main loop, configuration and MIT license |
| [HACF topic 15188, page 13](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188?page=13) | Posts 252–261, October–December 2024 | Spontaneous USB reports, reading before successful commands, collective model without integrated VMC |

The Pico reads UART and decodes each field from the same byte array. Its only
application `uart.write()` occurs in the MQTT command callback, not startup or
acquisition. `client.ping()` maintains MQTT. The configured 60-second publication
interval is not a heater request cadence. The Python decoder's checksum-only
validation and assumption that `uart.read()` returns a report are not reproduced.

HACF #252 reports spontaneous USB output every ten seconds. #253–255 describe
temperature acquisition on a directly connected Pico while commands did not
work. #257 later reports successful commands with an STM32; #261 identifies
Yann's collective variant without VMC. These are community reports, not ESP32
measurements. Earlier handshake hypotheses in #244–251 do not establish a
required handshake. Nearby EasyHOME discussions do not establish T.Flow format
or hardware compatibility.

## Community decoding provenance

Yann Doublet / yanoooou's October 2024 USB emulation, capture and framing work
preceded his functional STM32 + Pico W MQTT gateway; the December control
milestone is distinguished from the earlier passive reports above.
Neuvidor initiated the community T.Flow thread in September 2022 and contributed
[PR #1 in May 2025](https://github.com/YannDoublet/Open-connect-box/pull/1).
His later fork supplies decoding used directly by this profile:

- [cbd2193739d8](https://github.com/Neuvidor/Open-connect-box/commit/cbd2193739d8): energy counters.
- [9a8fe8b6dd86](https://github.com/Neuvidor/Open-connect-box/commit/9a8fe8b6dd86): DHW level.
- [582bfd1f1d89](https://github.com/Neuvidor/Open-connect-box/commit/582bfd1f1d89): heating mode decoding.
- [c0efc79c7a0e](https://github.com/Neuvidor/Open-connect-box/commit/c0efc79c7a0e): DHW setpoint.
- [50174bb69cbf](https://github.com/Neuvidor/Open-connect-box/commit/50174bb69cbf): PAC electrical input power.
- [6205012a3b09](https://github.com/Neuvidor/Open-connect-box/commit/6205012a3b09): command/active distinction and resistance feedback.

The pinned decoder also contains temporal counters, off-peak input and filter
wear. Their precise interpretation limits remain in the mapping below; upstream
mode names, counter units and input polarity are not automatically validated by
this port. These are community decoding adaptations under the retained MIT
notice, not independent ESP32-S3 hardware findings. See
[broader source attribution](../../sources.md) for links and related contributors.

## STM32 static inspection

File `Software/STM32F411CEU6/blackpill_F411CEU6.elf` at the pinned Neuvidor
revision: 37764 bytes, ELF32 little-endian ARM, with symbols.
Git blob `2b7143eabb8bd168be1bf965bf496279b85d7cf9`;
SHA-256 `14b95f349dd65d5017f26005dbee4723cacf0fc2b31443d4d36f871f4a038b42`.

These observations came from local `objdump -t`, `objdump -s -j .data`,
`objdump -d` and direct ELF section byte extraction, without runtime tracing:

- `main`, `0x08000578`, loops over ten-byte UART receive attempts (500 ms
  timeout), tests the first buffered byte and calls `CDC_Transmit_FS` at
  `0x0800067C` when nonzero, then clears the buffer. This is consistent with
  forwarding Pico commands to the USB host, not autonomous polling.
- `USB_CDC_RxHandler`, `0x080006B0`, ends with a **tail branch** at `0x080006CC`
  to `HAL_UART_Transmit`, passing the received buffer/length and 100 ms timeout.
  Looking only for Thumb `BL` instructions would miss it.
- `CDC_Receive_FS`, `0x0800351C`, rearms USB reception and invokes that handler.
  `CDC_Init_FS`, `0x08003550`, sets TX/RX buffers. `CDC_Control_FS`,
  `0x08003514`, returns zero without an application command.
- The 18-byte `USBD_FS_DeviceDesc` at `0x200000C8` and 67-byte
  `USBD_CDC_CfgDesc` at `0x2000000C` match our descriptor arrays byte for byte.
  Manufacturer/product strings also match `STMicroelectronics` and
  `STM32 Virtual ComPort`. The serial descriptor routine at `0x080035E8`
  derives characters from STM32 hardware UID words; our serial is fixed.
  Not every descriptor/control-request behavior was proven equivalent.

No autonomous application initialization was identified in these paths. Indirect
calls, interrupts and the entire binary have not been exhaustively audited.
This supports a passive trial with the current personality; it does not prove
ESP32-S3 compatibility. Descriptors, CDC control behavior and IRQ/no-DMA operation
were not changed by that static investigation. The T.Flow-only CDC adjustment
is described below. No STM32 executable is included or linked.

## Format and fixtures

Only the known 77-byte report is accepted: prefix `33 FF 4C 33`, byte 75 `32`,
and sum of all bytes modulo 256 equal to zero. The presumed length field `4C`
is total length minus checksum. Start/stop naming and generalization to other
formats remain hypotheses. Checksum alone is insufficient identification.

[fixtures.json](fixtures.json) stores two reports with provenance:

- `python-example`: `example_serial_input` in the pinned community `main.py`
  files; not a new capture, exact device unknown.
- `hacf-252`: complete report posted by yanoooou on 20 October 2024. The author
  later describes a collective model without VMC; the exact originating model
  and firmware of this report are not independently established.

These are different byte sequences and sources, not proof of different physical
devices. [tflow_reports.h](../../../tests/fixtures/tflow_reports.h) is a native
test projection checked byte-for-byte against this corpus, not another capture
store. Original bytes are retained without checksum repair.

Independent arithmetic expectations:

| Fixture | Setpoint | Tank top/bottom | PAC raw W·min | Resistance raw W·min | Total kWh |
|---|---|---|---:|---:|---:|
| Python example | 56 °C | 53.5 / 49.5 °C | 19711873 | 3726000 | 390.6312166667 |
| HACF #252 | 55 °C | 55 / 53.5 °C | 25055722 | 3088500 | 469.0703666667 |

Both VMC energy words are zero. Tests use integer expectations before conversion
and do not round component values before summing.

## Community mapping

Zero-based offsets; `u16le`/`u32le` are unsigned little-endian integers. Physical
labels derive from community interpretation, not manufacturer documentation.

| Source | Offset | Conversion / qualification |
|---|---:|---|
| `Soft` | 4 | Two hexadecimal characters |
| `Etat` | 6 | Raw composite byte |
| `Mode_chauffe` | 6 | `b & 7`; no mode labels |
| `Resistance_commande` | 6 | Mask `0x40` |
| `PAC_commande` | 6 | Nonzero mask `0x30`; individual bits unknown |
| `T_consigne` | 8 | `b / 2 - 20` °C; observed setting only |
| `ECS_niveau` | 9 | `b & 3`; not percent |
| `Resistance_active` | 9 | Mask `0x08`; supposed logical feedback |
| `Compteur_1_min` | 18–19 | `u16le`; role unknown, no minute unit assigned |
| `Compteur_2_min` | 23–24 | Same reservation |
| `Entree_HC` | 25 | Raw; polarity unknown |
| `PAC_active` | 27 | `00` active, `FF` stopped, otherwise unknown; raw also available |
| `Comp_C`, `Comp_R` | 28, 29 | `b / 2`; unit/physical meaning unqualified |
| `Pac_Puissance_Elec` | 30 | `b * 2` W; PAC only according to source |
| `T_hp`, `T_vmc`, `T_evap` | 32, 33, 34 | `b / 2 - 20` °C |
| `T_haut`, `T_bas` | 36, 37 | `b / 2 - 20` °C |
| `DP` | 38 | Raw; no Pa unit assigned |
| `Ventil_flow` | 39 | `b * 2 - 1`; unit unqualified |
| `Ventil_rpm` | 40 | `b * 10`; presumed rpm |
| `Conso_vmc` | 41–44 | `u32le / 60000` kWh |
| `Conso_pac` | 49–52 | Same conversion |
| `Conso_resistance` | 57–60 | Same conversion |
| `Conso_totale`, `Conso_eau` | Derived | VMC + PAC + resistance; PAC + resistance |
| `Filtre_usure` | 65 | 0–100 percent, community physical-reset observation |

Raw `FF` temperatures, flow `00`/`FF`, speed `FF`, and filter wear above 100 are
conservatively withheld. These are provisional field-specific rules, not proven
sentinel semantics. Zero RPM is accepted. No blanket `FF` exclusion applies to
raw diagnostics or energy integers. Byte 31, byte 35 and other unmapped bytes
remain uninterpreted. The filter progression estimate is not an Aldes maintenance
interval. Energy conversion assumes W·min divided by 60000. Raw 32-bit counters
are summed in 64 bits before conversion; displayed precision is three decimals
and final ESPHome states have standard float precision. Counter resets/rollovers
remain unqualified; no `total_increasing` class or persistent correction is synthesized. Native commands use the separate
encoder described below; they do not change observed telemetry semantics.

## First community hardware feedback — 10 December 2026

Source: [benjaminsavoie33, discussion comment](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2#discussioncomment-20299712).
The following is supplied community evidence, not an independent hardware test.
No raw capture was provided; the reported diagnostics and comparisons cannot be
replayed or checked at byte level.

- **Installation:** individual B200-FAN T.Flow Hygro+ 200 L, display SOFT 0020;
  ESP32-S3-DevKitC-1 N16R8, v0.4.2 with ESPHome 2026.11.2.
- **Before the local fix:** USB mounted, RX=0, valid reports=0, `rx_loss`,
  repeated `SET_LINE_CODING` / `GET_LINE_CODING` exchanges.
- **After the local fix and OTA:** `receiving`, `data_available=true`,
  `usb_errors=0`, approximately one valid report every 10 seconds.
- **Heater configuration:** CONFIG remained on USB. PC and USB had both been
  tried without resolving the initial problem.
- **Power and cable:** separate supply through COM; OTG cable VBUS disconnected,
  ground and data retained. Power from the heater alone was unsuccessful on this
  installation. This is a reported arrangement, not a universal wiring procedure.

Reported gateway/display comparisons, with the compressor stopped:

| Reading | Gateway | Heater display |
|---|---:|---:|
| Tank top | 51.5 °C | 51.5 °C |
| Tank bottom | 49.0 °C | 49.3 °C |
| Heat pump (PAC) | 21.5 °C | 21.5 °C |
| Evaporator | 20 °C | 20 °C |
| Total energy | 43.504 kWh | 43 kWh |

This is the first positive community hardware result for this gateway's passive
T.Flow reader **with a local fix**. It is neither universal validation nor
hardware validation of the integrated patch. The bottom-tank difference and
energy display precision are retained without assuming a cause. Compressor-on
behavior, other operating states, optional fields and counter reset semantics
are not established. Only passive reading was reported; no application TX was
validated or enabled in that trial.

Current [CDC handling and TX authorization](../../../docs/architecture.md#tflow-transport)
are documented in the architecture. This reading-only trial did not validate the
integrated fix or writes; the later v0.5.0 feedback below covers basic controls.

## v0.5.0 community control feedback

Source: Benjamin (benjaminsavoie33), [T.Flow discussion #2](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2),
follow-up relayed by the maintainer on 12 December 2026. On the same **T.Flow
Hygro+ B200-FAN with integrated VMC**, running **v0.5.0**, he reports stable USB
communication, working **Auto, Boost, Comfort and Vacation**, and successful
setpoint changes between **50 and 65 °C**.

This supports the integrated transport and basic controls on this unit. The
following report extends that evidence; neither report includes raw RX/TX
excerpts or independently reproduced hardware tests.

## Native CDC and migration feedback — 15 December 2026

Sources: benjaminsavoie33, [initial feedback](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2#discussioncomment-20432453)
and [display confirmation](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2#discussioncomment-20434369),
both dated 15 December 2026 and relayed by the maintainer. On his **B200-FAN
Hygro+ with integrated VMC and ESP32-S3 N16R8**, with heater **firmware version 20**,
the contributor reports:

- Successful OTA migration **v0.5.0 → v0.6.1 → v0.7.0**.
- Working native CDC, with reports approximately every **10 seconds**, **zero
  rejected candidates** and **zero abandoned fragments**; measurements unchanged
  after migration.
- Home Assistant separation into **two devices (11 and 34 entities)**, preserving
  `entity_id` values and histories without duplicates or manual intervention.
- Working **Web server v3 authentication**.
- A **50 °C minimum setpoint**, attributed by the contributor to his heater's
  firmware. This attribution does not establish a universal Hygro+ firmware limit.
- **Comfort and Vacation durations sent from Home Assistant match the durations
  shown directly on the heater display**. This confirms application of the tested
  duration commands independently of mode readback.

This is community hardware evidence for this installation only, without supplied
raw captures or independent reproduction. It supports native CDC operation on
this B200-FAN. Initial browser flashing, provisioning and adoption remain
unqualified. Web server authentication is separate from Web Installer
qualification. Duration commands are hardware-validated on this installation,
but reports do not return the duration: the gateway cannot confirm it from
telemetry. Natural Boost return and other T.Flow model/VMC combinations remain
unqualified.
The gateway's supported command range remains 50–65 °C for both configured
models; the notice-derived 45 °C Hygro+ lower bound below is source provenance.

## Native command provenance

The supplied external analysis identifies identical `frame_encode` implementations
in `Software/Raspberry Pico W/uAldes/ualdes.py` at YannDoublet revision
`be34eefb36d84473388cc78c8bd5c6ef037bf709` and Neuvidor revision
`6205012a3b093ccdb9417776ef3fbc7bea4e4a3e` (links in the pinned source table).
The C++ encoder adapts this MIT-licensed encoding; attribution and the license
remain in [NOTICE](../../../NOTICE) and
[Open-connect-box-MIT.txt](../../../licenses/Open-connect-box-MIT.txt).

Supplied community evidence: HACF topic 15188 messages
[#257](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/257),
[#270](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/270),
[#271](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/271),
[#278](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/278),
[#280](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/280)
and [#288](https://forum.hacf.fr/t/passerelle-mqtt-chauffe-eau-aldes-b200-fan-t-flow-hygro/15188/288)
cover successful Boost in December 2024, the encoder published in May 2025 and
Neuvidor's daily Auto/Vacation use. These are upstream community reports, not
ESP32-S3 write validation. Benjamin’s later gateway feedback is recorded above.

The supplied analysis of the [official Hygro+/Nano installation notice](https://assets.aldes.fr/assets/docsFR/5LhSCdSi/t.flow-hygro-t.flow-nano-notice-d-installation.pdf),
pages 22, 24 and 25, provides the model setpoint ranges (Hygro+ 45–65 °C;
Nano 50–65 °C), Boost's automatic return to Auto, Comfort/Vacation durations in
days and an unlimited (-1) option on the display. Unlimited USB encoding is
unconfirmed and is not implemented. No automatic model-identification field is
established. Model and VMC selection are explicit compile-time configuration.

Ten-byte commands, zero-based indices: `FD A0 09 A0 TT MM PP DD 9F CC`.
Temperature-only commands use `TT = temperature * 2`, with the other fields FF.
Mode-only commands leave TT FF; MM is 01/02/03/04 for Auto/Boost/Comfort/Vacation.
Auto/Boost leave PP/DD FF; Comfort/Vacation use PP=00 and DD=1–254 days.
00/FF durations are reserved. The finite byte range is an encoding constraint;
reports do not return the duration. CC is the two's complement
of the first nine bytes' sum modulo 256.

Supplied verified vectors (command bytes, not hardware captures):

| Request | Command |
|---|---|
| Auto | `FD A0 09 A0 FF 01 FF FF 9F 1D` |
| Boost | `FD A0 09 A0 FF 02 FF FF 9F 1C` |
| Comfort 2 days | `FD A0 09 A0 FF 03 00 02 9F 17` |
| Vacation 10 days | `FD A0 09 A0 FF 04 00 0A 9F 0E` |
| 45 °C | `FD A0 09 A0 5A FF FF FF 9F C4` |
| 50 °C | `FD A0 09 A0 64 FF FF FF 9F BA` |
| 52.5 °C | `FD A0 09 A0 69 FF FF FF 9F B5` |
| 65 °C | `FD A0 09 A0 82 FF FF FF 9F 9C` |

Readback temperature instead uses `report[8] / 2 - 20`. Mapping `report[6] & 7`
back to the four mode labels is provisional, inferred from the encoder rather
than an independent characterization of every reported code. Raw codes remain
available and unknown codes are not mapped. Observing a matching mode never
confirms its duration. See [current transaction behavior](../../../docs/architecture.md#tflow-transactions).

## Validation boundaries

For the current native, schema/code-generation and representative user/developer
firmware checks, see [development checks](../../../docs/development.md#checks-without-device-access).
These automated checks do not establish hardware compatibility. The fixture
provenance and independent arithmetic expectations above remain the reproducible
protocol evidence.

Outstanding hardware comparisons are listed in the
[community validation guide](../../validation/community-validation.md#tflow-hygro-and-nano);
remaining hardware validation is tracked in [TODO](../../../TODO.md#tflow-hygro-and-nano).
