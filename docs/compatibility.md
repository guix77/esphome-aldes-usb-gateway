# Compatibility and validation

Reference platform: ESP32-S3 DevKitC-1, WROOM-1 N16R8 (16 MB flash, 8 MB octal
PSRAM), native OTG on GPIO19 D− / GPIO20 D+, ESP-IDF and ESPHome **2026.11.0**.
The PAC is the USB host; the ESP32 emulates the expected Connect Box device.
Other boards need their own power, connector and memory configuration validation.

| Equipment or feature | Implemented / automated checks | Hardware evidence |
|---|---|---|
| T.One AIR, K1–K3 | Framing, decoding, native entities, guarded writes | One three-thermostat installation, TOP raw 0x8134; not a fleet-wide qualification |
| AIR temperatures and selected heating/global modes | Report 0x21 / field masks | Compared with IHM and independent sensors; selected mode changes and successive K1–K3 writes confirmed |
| Individual OFF and restore | Zero setpoint and remembered nonzero target | K1 in heating, USB and independent Modbus, including software restart; no abrupt power-loss claim |
| Energy and AIR costs | Report 0x26, periodic 15-minute acquisition | Repeated energy cycles and IHM comparisons; costs change with tariffs |
| Information, tariffs, limits, weekly schedules | Reports 0x20/22/23 and read-only schedule formatting | Observations and owner comparisons; day order and all program modes not exhaustively qualified |
| Technical monitoring and temporary K1 restoration | Shared controller, timed/manual exit and durable journal | AIR owner reported five actions and monitoring 17:10:02–17:20:02, K1 16→16.5→16 °C; no complete raw capture for that follow-up |
| AIR technical probes | Model-specific report 0x24 | Th5, Th6, Th3, ThoR1 and indoor fan compared with IHM; other candidate fields remain uncertain |
| Vacation read / clear | Separate timestamps, guarded clear | Owner-reported AIR checks; creating vacation dates is not implemented |
| Cooling | Mode table, limits and command tests | No equivalent cooling hardware campaign |
| K4–K6 | Schema, packet builders and six-zone compilation | Not installed on the reference AIR; no hardware qualification |
| AquaAIR, ECS and Aqua-specific probes | Experimental model, schema and firmware builds | Community mappings, no equivalent local hardware validation |
| Discovery USB observation | Independent adapter, raw payloads, transport application TX forbidden; software tested | No physical Discovery/T.Flow qualification in release preparation; existing USB device personality only |
| Other Aldes application protocols / I-Bus | No implementation | Unsupported |

See the [validation record](../research/validation/validation.md), [capture provenance](../research/captures/README.md)
and [byte-level analysis](../research/protocol/protocol-analysis.md). A successful compile establishes
software integration, not a device's support for a particular command.

No vent position, physical damper state, compressor run-time meter or climate
`hvac_action` is inferred. Global mode, requested zone target and physical heating
or cooling demand are different observations. No automatic model detection exists.
