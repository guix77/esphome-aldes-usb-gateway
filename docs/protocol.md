# Implemented protocol

Offsets are zero-based within a **complete** frame. Layouts and masks follow
the pinned Aldes Pilot sources, not Modbus. Binary captures and command vectors
are facts from the cited sources; no proprietary PAC firmware is included.

## Framing

PAC to device: `FA FD LEN FF OPCODE ... FE CHECKSUM`, or the local reply
signature `FF FD`. `LEN` is the total byte count,7–255, including the checksum.
The sum of every byte including the checksum is zero modulo256. The checksum
is the two's complement of the preceding sum, not CRC8-DARC.

Device to PAC uses `FD FA`. Every write is built from the captured 88-byte
template. An IN completion means the PAC USB host received the transfer; it
does not establish that its settings changed.

USB packets have at most64 bytes. A short packet or ZLP ends a transfer. A
partial frame at that boundary is discarded. Bus reset, loss, RX error and
fragment expiry also discard assembly. A complete valid outer frame consumes
its payload without scanning nested signatures. An invalid complete frame is
discarded as a unit so nested payloads cannot masquerade as live reports.

The Pico firmware's internal FA-only parser is not copied blindly: upstream
Python `raw_audit.py` recognizes FF-FD as well, and `report21.py` requires that
signature for the local 90-byte layout. This implementation follows that
distinction. A FA-FD21 of unknown shape is not decoded as a known local report.

## Main report 0x21

The decoder requires exactly 90 bytes, `FF FD 5A FF 21`, FE at88 and a valid
checksum. The report's calendar may be unset or wrong without invalidating
otherwise valid settings. There is no automatic calendar correction.

| Offset | Type | Meaning |
|---|---|---|
| 5–8 /9–12 | LE32 FAT date/time | Vacation departure / return; zero means absent |
| 13–24 | Six LE16 /100 | K1–K6 setpoints |
| 53–64 | Six signed LE16 /100 | Zone temperature values |
| 73 | U8 | ECS gauge0–100;24/25 is reported as the lowest IHM bar |
| 77–80 | LE32 FAT date/time | PAC local clock, retained by decoder |
| 81 | U8 | Global air mode |
| 82 | U8 | ECS mode |

FAT dates use year 1980+(bits 25–31), month 21–24, day 16–20, hour 11–15,
minute 5–10, second=(bits0–4)×2. Impossible dates, including leap-day errors,
are reported as invalid. These are PAC-local timestamps, not Unix time.

Zero setpoint means no setpoint in one confirmed K2 reading; it does not prove
physical zone shutdown. The climate target shows missing data
for zero. Candidate temperatures0 andFFFF are suppressed as startup/missing
values; their meaning across all firmware versions is not established. The user reports that K1 and K2 agree approximately with nearby Aqara sensors;
K3 also became available after replacing its Aldes radio thermostat batteries. Other zones remain unconfirmed.

| Air value | Select option |
|---|---|
| 0 | Off |
| 1 /2 | Heating Comfort / Heating Eco |
| 3 /4 | Heating Program A / Heating Program B |
| 5 /6 | Cooling Comfort / Cooling Boost |
| 7 /8 | Cooling Program C / Cooling Program D |

ECS values0/1/2 map to Off/On/Boost. Unknown modes do not become invented select
options. The ECS entities are opt-in, especially on a T.One AIR.

## Settings 0x10

`FD FA 58 FF 10 ... FE checksum`,88 bytes. Unchanged controllable fields are
FF; offsets 53–72 retain the captured twenty zeros. This is not a copy of a
report21 and not a fully FF-filled frame with an arbitrary changed byte.

- Setpoint: one LE16 at13+2×(zone−1). Every other K1–K6 field remainsFFFF.
- Air: only 81 changes, ECS remainsFF.
- ECS: only 82 changes, air remainsFF.
- Clear vacation:5–12 become eight zeros, all setpoints and modes remain masked.

The encoder rejects nonfinite/out-of-range/off-grid temperatures, unknown
zones/modes and zone OFF. Range16–30°C, step0.5°C follows upstream's supported
guard, not a claim that the IHM accepts every value in every air mode. Reported
IHM bounds16–24 heating and22–31 cooling from RD13 are installation-specific;
they are not silently substituted for the upstream validated write range.
There is no multi-field group write, command queue or automatic reconciliation.

## Recovery controls

Only the following allowlist can be emitted automatically, and only after a
fresh complete report of the corresponding page:

| Current page | Exact bytes |
|---|---|
| 20 | `FD FA 08 FF 40 20 FE A4` |
| 25 | `FD FA 08 FF 45 25 FE 9A` |
| 26 | `FD FA 08 FF 46 26 FE 98` |
| 27 | `FD FA 08 FF 47 27 FE 96` |
| 28 | `FD FA 08 FF 48 28 FE 94` |

This is an evidence-driven response to the page actually received, never a
timer-based five-command list. The next page need not be the numerically next
one. Each control is reserved durably once per episode. A fresh 21 stops all
recovery transmission; three 21 frames establish readiness. An unsupported
page, stale evidence, an exceeded budget or transport failure blocks recovery.
There is no speculative ping/pong, Modbus initialization, `41 21`,43/23 or44/24.

## Experimental 0x23–0x28

These are **prepared passive decoder functions**, tested with synthetic layouts.
They are not Home Assistant energy entities or a refresh service. Nothing
navigates from21 to fetch them. If encountered at boot, recovery may advance
25–28 using the allowlist above;23/24 stop that recovery instead of using a
settings write to escape. Raw logging can preserve received frames for analysis.

The layout source is [RD13, HACF #619](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619),
also reviewed in upstream COMMUNITY_PROTOCOL.md. Reproduction on this target
and robust refresh are pending.

| Page | Length | Passive interpretation |
|---|---|---|
| 23 | 119 | Four programs×seven days, LE32 words from 5; low 24 bits are hourly Comfort flags, bit 0=00h. Upper 8 bits retained without interpretation. Day alignment needs verification. |
| 24 | 87 | Signed LE16 raw centidegrees at 45(outside),47/49(ECS top/bottom),57(gas),61(outside exchanger),75(compressor outlet). Pressure at 63 remains a raw candidate; valve angle at 29 remains raw. |
| 25 /26 | 175 | Seven 24-byte blocks of six LE32 values from 5. Page26 block6 starts149. |
| 27 | 151 | Six raw 24-byte blocks; archival interpretation has no verified dates. |
| 28 | 127 | Five raw 24-byte blocks; no invented month labels. |

RD13 identifies the first three energy values as ECS/cooling/heating kWh and
the next three as tariff-weighted milli-euros. Only the raw integers are
returned here. No universal money scale, archive chronology or total-increasing
HA state class is inferred. Page24 offset 65 reported−40°C with an absent probe;
that is not generalized to all temperature fields. Unknown offsets stay unknown.

Each decoder rejects wrong lengths, opcodes and checksums. Future publication
must add receive timestamps per page and truthful age/availability. RD13's
three-hour expiry is not permission to present startup data as current.

## Report21 Home Assistant exposure

| Field | Native ESPHome entity / configuration |
|---|---|
| Setpoints 13–24 | Zone climate target (°C), the only setpoint entity |
| Temperatures 53–64 | Zone climate current; optional `temperature` sensor (°C, temperature class, measurement state class, normal category) |
| Departure 5–8 | Optional `vacation_departure` timestamp text sensor |
| Return 9–12 | Optional `vacation_return` timestamp text sensor |
| Clock 77–80 | Optional `pac_clock` text sensor (timestamp class, Diagnostic), with required `time_id` |
| Air 81 | Optional `air_mode` native select, all nine reference values 0–8 |
| ECS 82 | Optional `ecs_mode` native select, Off/On/Boost = 0/1/2 |
| ECS gauge 73 | Optional `ecs_level` sensor, %, 0–100 including raw 24 |

Verified against Alexandre's `report21.py` and `report_clock.py`: byte offsets,
little-endian order, signed centidegree zone temperatures, mode ordering and FAT
calendar fields agree. Existing zero/FFFF temperature and zero setpoint
suppression is preserved for this validated installation. Unsupported mode and
gauge values are unavailable, not clamped or inferred. Invalid FAT clock dates
do not discard otherwise valid report21 data. Clock conversion uses ESPTime's
standard configured timezone and emits UTC; spring DST gaps are rejected by
round-trip verification, ambiguous fall times use ESPHome's standard-time rule.

This audit concerns semantic report fields. Reference metadata such as frame
hashes and validation commentary are not PAC fields and are not added as entities.

Vacation timestamps share the clock conversion and timezone. Zero, invalid or
stale dates are unavailable independently; neither is a writable date entity.

## Observations de navigation sur la T.One AIR

Relevés rapportés par l'utilisateur : ACK 21 depuis 21 a été suivi de 20,
22 ou 23 ; ACK 22 depuis 22 de 23 ou parfois 24 ; ACK 23 depuis 23 de 24.
ACK 24 depuis 24 a été suivi du Ping 4A ; Pong 13 depuis 4A de 24, ou de 21
lorsqu'une consigne avait changé. Depuis 24, ACK 25 a conduit deux fois à 26 ;
ACK 27 a conduit à 28. ACK 26 depuis 26 a ramené 21 ou 24 selon la page
précédente ; ACK 28 depuis 28 a ramené 24. Depuis 24, ACK 20, 21, 22, 23,
26 et 28 n'ont pas changé la page active pendant les observations.

La boucle 21 → ACK 25 → 26 → ACK 26 → 21 a été observée une fois sans
changement de consigne. Il reste à confirmer sa reproductibilité ; le délai de
retour spontané de six minutes n'est pas établi. Ces résultats ne démontrent
pas que les contrôles sont des acquittements ou des sélecteurs de page.

Sur l'installation AIR, le bloc 26 à l'offset 149 a été comparé à l'IHM :
chauffage 3145 kWh, climatisation 119 kWh, total 3264 kWh ; coûts respectifs
849,15 € et 32,13 €. Les octets de la capture correspondante sont nécessaires
pour établir indépendamment le mapping AIR et l'échelle des coûts.

## Secondary entities implemented from the AIR capture set

`model: AIR` (default) and `model: AQUAAIR` select different 24 mappings.
`secondary` entities retain their last observation across page changes and USB
reconnections. Numeric observations expire after 24 hours without reacquisition;
configuration/program text remains the last observed configuration. Nothing is
published before a complete checksum-valid report. Unchanged values are suppressed.

| Report | Exposed fields | Evidence / limits |
|---|---|---|
|20|TOP/BOT version words, LE16 offsets5/9|Raw version numbers; no invented model or serial number|
|22|Heat min/max and cool min/max, LE16 offsets9/11/13/15 /100|Community complete22 fixture and local captures; other parameters unnamed|
|23|Program A/B/C/D, seven LE32 day words from5|Text: seven six-digit hexadecimal masks, Monday first, bit0=00h; only low24bits interpreted; upper bits unknown|
|24 AIR|Outside temperature45 /100; compressor target41 and actual43 /10|IHM photo at20:52 confirms15Hz and34.7Hz versus15/35 in nearby capture; not millisecond-synchronous|
|24 AquaAIR|Outside45, DHW47/49, gas57, outside exchanger61, compressor outlet75 /100|Community mapping; not transferred to AIR|
|26|DHW/cooling/heating energies and summed total; same costs|Final block149: six LE32; kWh then milli-EUR. Captured119/3145kWh and32.13/849.15EUR match rounded IHM|

Numeric technical fields are diagnostic. Energies use kWh/energy/total_increasing;
costs use EUR/monetary/total_increasing. AIR omits all DHW entities. Zero energy
is valid. -40C in technical fields is treated as unavailable. No damper/action
state is derived. No runtime reset of an energy counter is invented.

AIR offsets39 (/10 fan rpm),51/53 (Th5/Th6),59 (Th3),67 (ThoR1)
remain probable correlations. Offset75 is not compressor-outlet temperature on
AIR: the heating capture remains near30C while IHM shows about59C. Offsets25/37,
pressure, current, EEV and other undocumented values stay unexposed. The22 word
at87 is270 in the local capture, consistent with0.270EUR/kWh; tariff assignment
and scale are still candidates, so no tariff business entity is created.
No historical month/date/period is assigned to25/27/28.

`energy_poll_interval: 0s` disables periodic acquisition. An explicitly enabled
interval must be at least15min. The diagnostic read-only acquisition starts only
from three fresh21 reports, submits ACK25 once, waits for26 and USB delivery,
submits ACK26 once after the shared5s minimum, then waits for three fresh21.
One cycle lasts at most180s; unexpected pages/refusals stop it without retries.
No24 navigation is automated. Manual ACK requests are refused while a periodic
cycle is active. The loop has one complete real-world validation; keep it off
until further supervised validation. Native tests simulate the full cycle.

## État individuel des bouches — résultats et pistes restantes

Les essais sur la T.One AIR de l'utilisateur n'ont identifié aucun champ
représentant directement l'état individuel des bouches dans les rapports
`0x21` et `0x24`. Les configurations comparées étaient : toutes les bouches
fermées, K1 seule ouverte, K3 seule ouverte, puis K1 et K3 ouvertes.

Dans le rapport `0x24`, le mot aux offsets 25–26 (offsets comptés depuis zéro
sur la trame complète) vaut 0 à l'arrêt et 3 dans toutes les configurations
de chauffage testées. Dans ces observations, il ne représente donc directement
ni l'identité ni le nombre de bouches ouvertes. Sa signification reste inconnue.

Dans le rapport `0x21`, aucun changement identifiable associé à la fermeture
d'une bouche n'a été observé indépendamment des changements de consigne.
Ces résultats ne permettent pas de déduire un état individuel fiable à partir
des consignes, du mode air, de la ventilation ou de la demande de chauffage.

Les pistes restantes sont :

- Le registre 5029 (`0x13A5`), identifié dans le projet
  [TOUG](https://github.com/djtef/toug/blob/main/doc/telecommande.md).
  Son existence sur le protocole de la télécommande ne démontre pas son
  exposition par USB, ni une mesure de la position mécanique des bouches.
- Le décodage des états des bouches dans les fichiers `.hst` décrit par
  AndroidDRE dans le [message 580 du forum HACF](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/580).
  Il reste à rapprocher ces états des rapports et échanges USB.
- L'exploration des commandes USB encore inconnues, à partir de captures
  permettant d'établir leur rôle et leur contexte d'utilisation.
- Le reverse engineering du firmware lorsqu'une version déchiffrée sera
  disponible, notamment pour rechercher la construction des rapports USB et
  les références aux états des canaux.

La conclusion reste limitée aux rapports, configurations et fenêtres de capture
examinés : aucune correspondance directe n'a été identifiée à ce stade. Cela
ne prouve pas que l'information est absente du protocole USB ; elle pourrait
être exposée dans un autre rapport, par une commande encore inconnue ou sous
un encodage qui n'a pas encore été reconnu.

## Write validation and availability update

The owner validated the read-only entities on AIR after OTA, and the energy
loop twice, including increasing energy/cost values. Personal polling is now
15min; defaults and reference polling remain disabled. Native tests are not
hardware validation of the forthcoming write trials.

Settings writes keep the observed masked88-byte template: only the targeted
setpoint/mode or vacation dates change. No RX frame is copied into a write.
AIR rejects ECS writes; AquaAIR accepts configured ECS entities. Fresh22 bounds
are applied for the current heat/cool mode; absent/expired limits use the prior
16–30C fallback, with half-degree steps. USB completion only starts readback
waiting; only a newer matching21 can confirm the setting. Consultations and
writes are serialized; no automatic retry occurs on uncertain delivery.

The diagnostic Rewrite current setpoint button deliberately refuses: the
three AIR24 setpoints do not validate preservation of every other parameter
in this phase. No setting is changed temporarily or automatically to escape24.

USB mounted, recent valid PAC communication, fresh21, and write readiness
are separate diagnostics. Report age is now labelled Report21 age; last valid
report age includes secondary pages. Valid communication never bypasses the
21 readiness requirement for writing.

The spontaneous six-minute24→21 return is unproven. Later observations were
confounded by spontaneous setpoint changes also reported before the USB gateway
was installed. No corrective heuristic is implemented for that phenomenon.

## Report21 offset86 investigation after first hardware write

All245 historical21 frames in the original local capture set contain09 at86,
across14 distinct setpoint/air/ECS configurations, including Air OFF. In the
20:59–21:00 window documented as K1/K2 open, K3 closed, it remains09. The owner
now reports K1/K3 open, K2 closed; the corrected post-write frame contains0A.
09 XOR0A =03, so two bits changed. There is no demonstrated bit-to-zone mapping.
The historical capture set does not timestamp all physical damper states, and
setpoints cannot substitute for them. A universal counter incrementing on every
parameter modification is not supported by the historical constant09 despite
multiple setting changes. A counter specific to some USB writes, or another
operating/session state, remains possible. One09→0A observation does not prove
any interpretation. No entity or control behaviour is derived from this byte.

## Write readiness and diagnostic refinements after the 27 November trials

A separate, session-local write aptitude now permits the next explicit write
immediately after a matching readback. A write must begin with either three
fresh21 reports or an aptitude earned by a previous confirmed write. Admission
is snapshotted, so successive writes can each regain this aptitude even when
each causes one checksum rejection. The rejected frame is never accepted or
repaired: TX_DONE and a newer, valid, matching21 are still required.

Only one checksum rejection after TX_DONE qualifies for fast restoration. A
second rejection, another framing fault, stale origin report, timeout, transport
fault, reset or disconnect revokes eligibility. Every valid secondary report
(including Ping4A) revokes both the aptitude and pending restoration eligibility;
returning to21 does not restore them. Boot and secondary acquisitions retain
the normal three-report stabilization rule. No retry or command replay is added.
The energy loop still requires three fresh21 reports before completion; this
write-specific aptitude neither resets recovery budgets nor clears their block.

Writes available, actual settings admission, and Protocol status use a shared
readiness predicate covering write enable, persistence, live USB/generation,
queued events, shutdown/reset/reconnect, freshness and all concurrent operations.
`ready` means writes are available, including through the readback aptitude;
while pending, status is `usb_pending` or `awaiting_readback`. Active manual or
energy transactions report `protocol_transaction`. `Last command result` still
reports application confirmation separately. Ordinary diagnostics retain their
one-second cadence; age publication does not delay them.

Diagnostic counters are cumulative since boot and do not change frame acceptance:

| YAML key / entity name | Meaning |
|---|---|
| `invalid_frames` / Invalid frames | Existing aggregate, invalid + truncated, including recognized interruptions. Key, name and entity generation remain unchanged to preserve HA identity/history. |
| `recognized_interruptions` / Recognized report interruptions | Partial reports replaced by a complete, length/terminator/checksum-valid frame at a USB packet boundary. |
| `frame_errors` / Frame errors | Existing aggregate minus recognized interruptions: checksum, framing and incomplete-frame errors. |

The captured energy/write sequence therefore yields5 /2 /3 respectively. An
unverified prefix or mere header resemblance never counts as a recognized
interruption. Existing rejected-frame logs, validation and resynchronization
rules remain in effect.

Report21 age (`report_age`) and Last valid report age (`last_report_age`) are
sampled for publication initially and at most once per10 seconds thereafter,
including diagnostic publications triggered by buttons/settings requests.
Unchanged values are suppressed as before. Internal clocks, the60-second
freshness threshold, transaction deadlines and binary availability checks are
unchanged; age display can lag the internal state by up to one sampling period.
All elapsed-time calculations retain unsigned rollover handling.

The owner subsequently validated successive K2 and K3 writes, rapid readiness,
the two error counters and 10-second age publication on the T.One AIR. See the
[hardware results](validation.md#hardware-validation-of-successive-writes-and-diagnostics).
Hardware validation of the recognized-interruption counter remains pending a
future energy cycle.
