# Nine-byte frame investigation — closed, 2 December 2026

Three negative hardware trials on our three-zone T.One AIR, without DHW.
The exact bytes `02 03 04 20 00 01 02 42 A2` were sent once per trial by
our ESP32-S3 gateway to the PAC (USB bulk IN; the PAC is host). Each USB
completion was confirmed in the software log. This confirms USB delivery,
not PAC acceptance or processing. No electrical USB capture was taken.

## Hardware results

Developer firmware, raw logging enabled, energy interval 0s and automatic recovery
false. Manual ACKs prepared the states; no acquisition controller or K1 return
was requested. After each experimental delivery no additional command was sent
during the 180-second observation. No automatic replay appears in the logs.
Times below are verbatim software-log timestamps, not converted local wall time;
relative times are preserved in the sanitized evidence.

| Trial | Preconditions and submission | USB completion | Observed result |
|---|---|---|---|
| From 0x24 | Manual ACK21→22, ACK22→23, ACK23→24. First 24 at 09:27:32.571; repeated 24 for over five minutes. Experimental submission 09:32:50.222. | 09:32:52.569; firmware-reported 2,305 ms | Only valid 24 during 180 s; still 24 at 09:36:12.573 (200.004 s after completion). |
| From Ping 0x4A, without Pong | ACK24 delivered 09:39:12.555; exact Ping4A received, then repeated at about 10 s. Submission 09:39:38.271. | 09:39:42.646; firmware-reported 4,321 ms | Only valid Ping4A during 180 s; still 4A at 09:43:12.601 (209.955 s after completion). |
| After Pong13 | Pong submitted 09:45:10.072, delivered 09:45:12.547 (2,438 ms). Ping then valid24 at 09:45:12.556. Experimental submission 09:45:29.982, about 17.4 s after return to24. | 09:45:32.582; firmware-reported 2,524 ms | Only valid24 during 180 s; still24 at 09:49:12.532 (219.950 s after completion). |

Firmware durations and subtraction of printed submission timestamps can differ:
submission is timestamped internally before its log line is emitted. Retain the
reported delivery duration rather than silently replacing it with log subtraction.
No 0x21 followed any experimental transmission in these captures.

These results invalidate its effectiveness as a neutral return to21 **under the
three tested conditions on this AIR**. They do not exclude another protocol role,
other firmware/models, or different timing/preconditions. No further experiment
is planned. In particular, the third trial does not cover every Pong-to-frame delay.

## Provenance and interpretation

- Owner's [HACF #146, September 2024](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/146)
  records ConnectBox-to-PC data 20 00 01 02 and CRC42A2. The
  [October 2024 discussion #226–237](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974?page=12)
  includes raw bytes and the response-FC03 interpretation. These are observations
  of the official ConnectBox, not experiments by our ESP32 gateway.
- [djtef #584](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974?page=29)
  proposed Ping/Pong followed by this initialization, described as leaving a
  175-byte Debug report (25) for a 112-byte report. [#586](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974?page=30)
  attributes gateway-to-PAC direction to tiagfernandes' private captures. Those
  originals were unavailable for independent verification in our audit.
- [Alexandre #594](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974?page=30)
  reports one delivered nine-byte trial on his Pico/AquaAIR: only26 for three
  minutes, then delivered ACK21 yielded20 and no21/22 for90 s. Initial page before
  the nine-byte transmission is not explicitly established in that passage.
- [ma-ku/aldes-ha-connect protocol.md, 216aaaf](https://github.com/ma-ku/aldes-ha-connect/blob/216aaaf83c0fa73eb80335a9057288a1283ad3a5/docs/protocol.md)
  repeats the initialization hypothesis. Its code provides generic explicit raw
  transmission, not an automatic fixed initialization of this form.
- [PACSIM KeepAlive, 362b290](https://github.com/ma-ku/aldes-pacsim/blob/362b29035f46022e1a0854ed99a1a3184ef4ac7b/src/main/java/de/aldes/pacsim/KeepAlive.java)
  explicitly changes to REPORT on literal recognition, without requiring Pong.
  This models the hypothesis; simulator behavior is not hardware evidence.

CRC16 Modbus is valid (init FFFF, reflected polynomial A001, transmitted42A2).
Its standard FC03 response shape is address02, byte count04, registers2000/0102.
The other documented frame `02 03 04 20 00 01 84 C3` has valid CRC84C3 and the
shape of a request for one register at0420. They are not a matching standard
request/response pair (one versus two registers). No original official USB
capture of that eight-byte request, nor our ESP32 emission of it, was found.
The audit also recovered our 26 November analysis which had already checked
both CRCs and excluded these messages from the initial hardware test plan.
Neither an initialization role nor an internal/encapsulated Modbus layer is
established by shape or checksum alone. Do not apply Aldes additive sealing.

## Evidence and reproduction

Originals remain unchanged in ignored local `captures/`:

- `trame-9-octets-20261202-102421.log`
- `trame-9-octets-ping-20261202-103845.log`
- `trame-9-octets-apres-pong-20261202-104436.log`

[extract.py](extract.py) validates every included raw RX length, FE and checksum.
It retains the complete RX chronology, TX controls and delivery/observation events,
uses relative log times and omits network identifiers and all other log lines.
All non-Ping RX payload bytes (5 through length−3) are zeroed, and checksums
recomputed. Ping and TX bytes remain exact. [captures.json](captures.json) is
transformed evidence of report identities and timing, not field values; it cannot
independently establish preservation of settings or the absence of omitted events.

Regenerate from the repository root with `python3 research/topics/frame-9/extract.py`.
The [archived patch](experiment.patch) is based on commit
`fafdd1e34466ea769ee23f8814c0368247f8436b`. In a temporary checkout at
that commit, use the absolute path to this archived patch with
`git apply --check /absolute/path/to/experiment.patch`, then
`git apply /absolute/path/to/experiment.patch`. This recreates the button, schema,
manual transaction reservation, documentation and tests. The patch excludes the
private configuration overrides. It does not flash or transmit. It is an archive,
not an instruction to resume trials. The normal component contains none of it.

## Closure validation

On 2 December 2026: native ASan/UBSan suite, Docker ESPHome configuration/package
checks and actual entity registration checks passed. Reverse application of the
archived patch restored the pre-experiment component, packages and tests exactly;
`git apply --check` verifies archive applicability. The local developer firmware
compiled with ESPHome2026.11.0 and was restored by successful encrypted OTA.
Generated configuration restores energy polling to3600000ms and automatic
recovery totrue. A live API entity listing confirmed the experimental button is
absent. No experimental command was issued during closure.
