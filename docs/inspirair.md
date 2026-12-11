# Experimental InspirAIR Top (read-only)

This explicit `INSPIRAIR` / `TOP` profile is a candidate reader, with **no hardware validation**. USB role, enumeration, electrical compatibility and Modbus RTU over USB CDC are unverified. The gateway reuses the existing ESP32-S3 USB **device** transport and diagnostics; it does not implement a USB host. If the ventilation unit is also a USB device, this transport cannot communicate with it. There is no automatic profile detection or Web installer distribution.

The public [serial Modbus configuration](https://github.com/avilleret/esphome-aldes/blob/main/inspirair.yaml) supplies semantic reference only: it is not evidence that these registers or this framing work over USB. Automated protocol and transport tests do not establish hardware compatibility.

Share exploration and hardware trial results in the [InspirAIR discussion](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/8).

## Local installation and configuration

Use the checkout's `inspirair.yaml`, with the same board, network secrets and native USB setup as [T.Flow](tflow.md). It includes the reusable `packages/inspirair.yaml`; no released firmware or remote package availability is implied. When reusing the package from a checkout, set `component_source` to that checkout's `components` directory. Only ESP32-S3 with ESP-IDF is accepted. Keep UART0 network logging (`baud_rate: 0`) and DEBUG logging; GPIO19/20 belong to native USB.

The package explicitly selects `profile: INSPIRAIR` and `model: TOP`. Change the `slave_address` substitution if necessary (1–247, default 2); broadcast address zero is prohibited. Do not select this profile for other models.

Only exact FC03 reads of these address/count pairs can pass either the immediate or deferred USB TX guard:

| Address (hex) | Words | Entity / decoding |
| --- | --- | --- |
| 0420 | 1 | Operating level code: 0 vacation, 1 daily, 2 push button, 3 boost, 4 max speed |
| 0001 | 2 | Product SAP: two raw hex words in received order |
| 0008 | 2 | Board SAP: two raw hex words in received order |
| 000C | 1 | Software version: raw U16 |
| 015E | 1 | Inlet temperature: signed 16-bit × 0.01 °C |
| 015F | 1 | Extract air temperature: signed 16-bit × 0.01 °C |
| 015C | 1 | Bypass code: 0 undefined, 1 open, 2 intermediate, 3 closed |
| 0180 | 1 | Error code: raw U16 |

Identity word significance is unresolved: `ABCD 1234` preserves wire order and does not claim a combined SAP integer. Unknown enum values stay numeric. There is no generic `FFFF` sentinel rule (including for signed temperatures); assess unexpected values against hardware observations.

## Polling and failure behavior

Polling starts with `0420`, five seconds after setup, then waits at least five seconds between completed transactions. Only one request is outstanding. Response framing accepts fragmented and concatenated RTU frames and checks slave, FC03/exception function, byte count and CRC16. The response word count must match the outstanding read. Unsolicited/pre-delivery data cannot update entities. Each field expires individually after 120 seconds; `data_available` means at least one field is fresh, not a complete successful sweep. `report_age` measures the most recent accepted non-exception response.

Any CRC-valid Modbus exception skips that register until restart. This includes transient exceptions: the minimal profile makes no automatic retry (retry bound: zero). Delivery and response each have a three-second deadline. A timeout, failed delivery, USB generation change after polling starts, RX loss or continuity gap stops USB and polling, invalidates all observations and reports `halted_restart_required`. Restart the gateway explicitly to resume. Initial enumeration resets before the first request are allowed.

FC03 responses carry no register address or transaction identifier. A quiet delay alone cannot prove that a late response is gone. Consequently, the gateway never advances to another register after an ambiguous timeout, even if a matching late response arrives. USB stop cancels armed transfers; it does not navigate any device application pages. There are no writes, controls, persistence, T.One acknowledgements or recovery navigation.

## First hardware test

1. Confirm the exact Top model, connector pinout, power arrangement and USB roles from appropriate hardware documentation before connection. Do not assume a mechanically compatible cable establishes electrical compatibility. If both endpoints are devices, stop: USB host support is outside this profile.
2. Flash the local configuration through the board's normal programming connection. Collect DEBUG network logs from boot, including USB traces, with the ventilation unit initially disconnected. Record board type, firmware revision, model and slave address.
3. Connect only after the roles and connection are established. Watch enumeration and `usb_mounted`; a mount alone does not validate Modbus. The first application request at slave 2 must be `02 03 04 20 00 01 84 C3`. Check raw TX/RX logs and the locally displayed operating level before interpreting later fields.
4. If there is no response within the deadline, preserve the minimal timestamped TX/RX and USB diagnostic excerpt and stop the trial. Do not cycle slave addresses, invent framing or add registers. Restart explicitly only for a deliberate new trial after investigating the connection.
5. If `0420` succeeds, observe one slow sweep. Compare the level, temperatures and bypass with the unit's own display. Preserve exceptions and raw identity words without guessing their order. The board SAP read at slave 2 is `02 03 00 08 00 02 45 FA`.
6. Check a deliberate disconnect during polling: observations must become unavailable and polling must halt until restart. Record actual hardware results separately from automated tests. Remove any sensitive identifiers from shared excerpts while retaining timing and protocol bytes needed to reproduce the observation.

The synthetic unit-test response `02 03 02 00 01 3D 84` and exception `02 83 02 30 F1` are test vectors, not hardware captures.
