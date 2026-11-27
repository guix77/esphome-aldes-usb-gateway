# Implemented protocol

For an implementation-independent summary of observed navigation, evidence and
open questions, see [USB navigation findings](usb-navigation-findings.md).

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

For a byte-by-byte inventory, corpus counts, unknown fields and differential
investigations, see [the report 21 reverse-engineering audit](report21-reverse-engineering.md).

The decoder requires exactly 90 bytes, `FF FD 5A FF 21`, FE at88 and a valid
checksum. The report's calendar may be unset or wrong without invalidating
otherwise valid settings. There is no automatic calendar correction.

| Offset | Type | Meaning |
|---|---|---|
| 5–8 /9–12 | LE32 FAT date/time | Vacation departure / return; zero means absent |
| 13–24 | Six LE16 /100 | K1–K6 setpoints |
| 53–64 | Six signed LE16 /100 | Zone temperature values |
| 73 | U8 | ECS gauge0–100;24/25 is reported as the lowest IHM bar |
| 75–76 | LE16 /100 | Active temperature setback candidate in °C, published from the report |
| 77–80 | LE32 FAT date/time | PAC local clock, retained by decoder |
| 81 | U8 | Global air mode |
| 82 | U8 | ECS mode |
| 83 | U8 | Experimental valve routing candidate, unconfirmed |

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

The normal temperature encoder rejects nonfinite/out-of-range/off-grid values
and unknown zones. Individual OFF uses a separate zero-setpoint command.
T.One AIR/AquaAIR use mode-specific limits: report22, bound persistent cache,
local YAML fallback, then Aldes defaults 16–24 heating / 22–31 cooling, step0.5°C.
See [acquisition](automatic-acquisition.md) for manufacturer references and limits.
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
recovery transmission; three 21 frames clear the recovery episode and restore
recovery readiness. Write readiness after clean startup follows the rule below.
An unsupported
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
calendar fields agree. Zero/FFFF measured temperatures remain unavailable;
a zero setpoint now represents individual Climate OFF on the reference AIR.
Unsupported mode and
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

Nouvelle observation rapportée par l'utilisateur : 24 → ACK24 → Ping 4A →
ACK21 est resté sur 4A pendant plus de trois minutes ; le Pong a ramené
immédiatement 24. Cette occurrence écarte cette séquence comme retour fiable,
sans établir le comportement dans tous les contextes. Les horodatages et le
journal brut complet ne sont pas disponibles dans le dépôt pour vérification
indépendante.

La boucle 21 → ACK 25 → 26 → ACK 26 → 21 a depuis été validée manuellement
et automatiquement sans changement de consigne. Lors de l'essai documenté le
27 novembre, ACK 23 puis ACK 22 envoyés séparément depuis 21 ont été livrés,
mais chacun a été suivi d'un nouveau 21 ; une interruption reconnue précédait
chaque réponse. Un ACK 21 a conduit à 20 ; ACK 20, livré après 67,8 s, a été
suivi de 20 puis de 21. Un nouvel ACK 21 a conduit directement à 23, puis ACK 23
depuis 23 à 24. La durée entre soumission et livraison ne préjuge pas d'un
délai de réaction applicative. Ces résultats ne démontrent pas que les
contrôles sont des acquittements ou des sélecteurs de page.

### Observations récentes : changement de consigne et tarif HP

Résultats rapportés par l'utilisateur ; les journaux bruts correspondants ne
sont pas joints ici pour vérification indépendante :

- Depuis 24, la réécriture USB de K1 à sa valeur actuelle n'a pas provoqué
  de retour observé à 21. Une modification effective de K1 par Modbus a été
  suivie d'un retour à 21 après 13,5 s. Les deux essais diffèrent par la
  valeur et par l'interface : ni l'une ni l'autre cause n'est isolée.
- Le tarif HP de 22 aux offsets 87–88, entier LE16 en milli-euros/kWh, a été
  confirmé par les variations `0E 01` (270) et `0F 01` (271), rapportées lors
  de la modification du tarif. Cela ne définit aucune commande USB d'écriture.
- Une modification du tarif HP depuis 20, sans ACK20, a été suivie de 22,
  et non de 21 ; la transition 22 → ACK22 → 20 a également été observée.

Ces résultats sont compatibles avec une sélection du rapport selon la catégorie
du paramètre modifié, mais n'établissent ni causalité unique ni règle générale :
page initiale, interface et contexte interne peuvent aussi intervenir. Un
retour spontané à 21 a été observé sans changement de consigne détectable.

Deux changements effectifs de K1 **exclusivement par USB depuis 24**, rapportés
par l'utilisateur, ont aussi été suivis de 21 :

| Demande | Livraison USB | Premier 21 valide | Consigne |
|---|---|---|---|
| 03:42:36 | 03:42:51.141 | 03:42:51.293 | 18 → 18,5 °C |
| 03:47:15 | 03:47:31.124 | 03:47:31.273 | 18 → 17,5 °C |

Dans les deux cas, une trame hybride avec les 64 premiers octets de 24 et une
partie du suffixe de 21 est rejetée avant le 21 valide. Les restaurations à
18 °C sont rapportées confirmées par USB, avec autres consignes et mode Air
préservés. Ce contournement est reproductible sur cette installation dans les
conditions testées ; il modifie effectivement une consigne et n'est pas un
mécanisme officiel de navigation. La livraison USB ne remplace pas un readback.
Les journaux bruts complets de ces essais ne sont pas joints au dépôt.

Les essais rapportés de reconnexion logique, reset complet TinyUSB et redémarrage
ESP32 ne garantissent pas un retour à 21. La réécriture USB de K1 à sa valeur
courante et l'écriture K6 à 16 °C depuis 24 n'ont pas provoqué de retour immédiat ;
pour K6 aucun effet persistant ni readback d'écriture effective ne sont établis.
ACK21 depuis 4A n'a pas ramené 21 dans l'essai prolongé. Un retour spontané sans
changement observable de consigne a néanmoins eu lieu après environ 13 min 40 s.
La modification du tarif HP par Modbus depuis 20 a précédé un 22 sans ACK20.

### Consigne d'une zone non installée : faisabilité non établie

K4–K6 sont rapportées non installées et leurs consignes nulles sur cette PAC.
Dans 21, K4 occupe les offsets 19–20 ; dans la commande 10, c'est le même
emplacement LE16 /100, avec les autres consignes masquées. Cela ne démontre
pas qu'une PAC accepte une écriture vers une zone sans thermostat, ni qu'elle
ignore une éventuelle demande de cette zone. Les offsets correspondants de 24
ne sont pas validés localement pour K4–K6.

Sur cette installation, l'utilisateur confirme employer quotidiennement zéro
en Modbus pour arrêter les zones : les thermostats radio passent sur OFF.
Cette observation n'établit pas l'effet d'une écriture USB zéro sur K6 absente.
Les retours communautaires divergent selon les installations.

Deux boutons développeur distincts ciblent désormais K6 : `experimental_k6_16`
émet 1600 centièmes et `experimental_k6_zero` émet zéro, y compris depuis un
24 valide et frais ou un 21 valide et frais. Ils exigent `developer_mode`,
`allow_writes`, une zone K6 non configurée dans le composant et les gardes
habituelles de transport et de sérialisation. La configuration ne prouve pas
l'absence physique de thermostat ou de bouche K6. Les boutons ne vérifient pas
la valeur initiale K6 depuis 24, dont le champ n'est pas validé : vérifier
indépendamment K6 avant l'essai. Le zéro n'est pas une température ordinaire ;
le Climate utilise maintenant une commande OFF distincte pour une zone configurée.
Les deux actions développeur restent indépendantes, sans restauration automatique
ni rejeu ; USB livré, retour 21 et readback K6 concordant sont distincts.
Le readback ne garantit pas l'état physique des bouches. Vérifier la
restauration par 21 et indépendamment ; un timeout ou une livraison inconnue
n'établit ni l'échec ni le succès. Les boutons nécessitent une configuration
explicite ; l'essai matériel disponible n'a pas confirmé l'écriture effective.
Aucun choix automatique de zone ou variation automatique n'est implémenté.

Essai K6 rapporté par l'utilisateur : demande de 16 °C depuis 24 à
03:26:18.750, livraison USB confirmée à 03:26:31.446, deux 24 valides à
03:26:31.452 puis encore 24 à 03:26:51.443. Les champs potentiellement associés
à K4–K6 restent nuls ; leur mapping dans 24 n'est pas validé. Aucun retour 21
ni readback K6 n'est confirmé. La livraison ne démontre pas l'application de
la consigne et l'essai ne démontre pas que la PAC ignore les zones absentes.

### Variation manuelle expérimentale K1

`experimental_k1_plus` et `experimental_k1_minus` demandent +0,5 ou −0,5 °C
depuis la dernière consigne K1 d'un 21 ou 24 valide reçu depuis le démarrage,
quel que soit le rapport actif et sans limite d'âge. Sans observation ils sont
refusés ; provenance et âge sont journalisés. L'opérateur vérifie la valeur
réelle indépendamment avant chaque essai. Ils exigent transport disponible et
aucune transaction concurrente. Ces outils exposés en mode développeur ne
vérifient pas `allow_writes` : ils peuvent donc écrire même si cette option est
false, contrairement aux commandes ordinaires. La commande 10 ne modifie que K1 selon le masque
existant ; la préservation des paramètres absents de 24 n'est pas démontrée
par la livraison. Seul un nouveau 21 valide après livraison confirme la valeur.
Les boutons sont indépendants ; il n'y a ni restauration automatique ni rejeu.

Les deux actions expérimentales appliquent les bornes fixes de chauffage
16–24 °C, sans exiger de rapport actif ou frais. L'opérateur doit vérifier le mode Air
réel indépendamment avant chaque essai. Les bornes fixes et la source sont
journalisées. Les climates, écritures ordinaires et la collecte automatique ne
sont pas modifiés.

Pendant l'observation suivante, 41 rapports 24 ont été reçus, puis un 21 sans
intervention ni transmission de la passerelle. Le premier 24 et le premier 21
sont espacés de 13 min 39,977 s ; le dernier 24 précède le 21 de 20,010 s.
Les consignes observées restent 18,5 / 18 / 16 °C et le mode Air avant/après
Heating Comfort. L'absence de changement effectif observable n'exclut pas une
notification interne à valeur identique ou un autre événement interne. Un délai
fixe de six minutes après le premier 24 est contredit par cette occurrence ;
aucune durée maximale ou cause du retour n'est démontrée. La chronologie et les
limites figurent dans [validation.md](validation.md#passive-return-from-report-24--27-november-2026).

La dépendance du retour énergie à la page de départ reste compatible avec un
contexte mémorisé. La réponse variable à ACK 21 et la livraison parfois lente
soutiennent l'existence d'un état ou d'une phase non identifiés, sans en établir
le mécanisme. ACK 22/23 depuis 21 ne sont pas des accès directs fiables à 24
sur ces essais ; ils ne prouvent pas une impossibilité dans tout contexte.

Sur l'installation AIR, le bloc 26 à l'offset 149 a été comparé à l'IHM :
chauffage 3145 kWh, climatisation 119 kWh, total 3264 kWh ; coûts respectifs
849,15 € et 32,13 €. Les octets de la capture correspondante sont nécessaires
pour établir indépendamment le mapping AIR et l'échelle des coûts.

## Secondary entities implemented from the AIR capture set

`model: AIR` (default) and `model: AQUAAIR` select different 24 mappings.
`secondary` entities retain their last observation across page changes and USB
reconnections. Stable information, configuration and cumulative counters retain their last
observation in RAM. Instantaneous 24 data is invalidated immediately on leaving
24, communication loss or freshness expiry; see [data policy](data-policy.md). Nothing is
published before a complete checksum-valid report. Unchanged values are suppressed.

| Report | Exposed fields | Evidence / limits |
|---|---|---|
|20|TOP/BOT version words, LE16 offsets5/9|Raw version numbers; no invented model or serial number|
|22|Heat min/max and cool min/max, LE16 offsets9/11/13/15 /100; peak/off-peak tariff offsets87/89 /1000|HP confirmed by 0.270 → 0.271 controlled change; HC 0.207 is consistent but not independently varied|
|23|Program A/B/C/D, seven LE32 day words from5|Text: seven six-digit hexadecimal masks, Monday first, bit0=00h; only low24bits interpreted; upper bits unknown|
|24 AIR|Outside temperature45 /100; compressor target41 and actual43 /10|IHM photo at20:52 confirms15Hz and34.7Hz versus15/35 in nearby capture; not millisecond-synchronous|
|24 AquaAIR|Outside45, DHW47/49, gas57, outside exchanger61, compressor outlet75 /100|Community mapping; not transferred to AIR|
|26|DHW/cooling/heating energies and summed total; same costs|Final block149: six LE32; kWh then milli-EUR. Captured119/3145kWh and32.13/849.15EUR match rounded IHM|

Numeric technical fields are diagnostic. Energies use kWh/energy/total_increasing;
costs use EUR/monetary/total_increasing. AIR omits all DHW entities. Zero energy
is valid. -40C in technical fields is treated as unavailable. No damper/action
state is derived. No runtime reset of an energy counter is invented.

On AIR, offsets39 (/10 fan rpm),51/53 (Th5/Th6),59 (Th3),67 (ThoR1)
are confirmed against the IHM; this validation does not extend to AquaAIR. Offset75 is not compressor-outlet temperature on
AIR: the heating capture remains near30C while IHM shows about59C. Offsets25/37,
pressure, current, EEV and other undocumented values stay unexposed, except
AIR offsets55–56: `unknown_sensor_55_56` exposes signed LE16 /100 with
provisional scaling, no unit or device class, as a diagnostic entity. The 22
word at 87 was 270 in the local capture; the owner subsequently confirmed its
HP tariff association through a 270 → 271 variation (see above). The read-only
tariff entities are diagnostic and enabled by default; no USB tariff write is
implemented. They retain the last observations across page changes without a fixed expiry.

`active_temperature_setback` exposes 21 offsets 75–76 LE16 /100 °C as a
read-only diagnostic sensor. It publishes the actual received value, not a
value derived from Air mode or an adjustment to Climate targets. On T.One AIR,
0 °C in Comfort and 2 °C in Eco with a one-report delay strongly support the
interpretation; the scale has not been checked with a third value. Like other
21-derived observations it becomes unavailable when 21 is not active/fresh.

`valve_routing` is an optional read-only, diagnostic text sensor, disabled by
default and independent of developer mode. It maps 21 offset 83: 0 Initialization,
1 Domestic Hot Water, 2 Air, 3 Standby, 4 Safety Standby, 5 Switching; other
values are shown as `Unknown (N)`. The mapping is **unconfirmed**: on the
reference T.One AIR, 83 has consistently been 2 while the independent Modbus
sensor indicates Air. The older gateway's Modbus register 0x0064 and TOUG's
register 6021 provide semantic clues, not proof that the USB field has the same
meaning or encoding. No transition has been observed on the AIR without DHW.
Community validation on an AquaAIR, with simultaneous USB and independent
observations across routing transitions, is requested. The value does not gate
writes, Climate availability or any internal decision. As with other 21 data,
it becomes unavailable when 21 is not active/fresh.
No historical month/date/period is assigned to25/27/28.

`energy_poll_interval: 0s` disables periodic acquisition. An explicitly enabled
interval must be at least15min. The diagnostic read-only acquisition starts only
from three fresh21 reports, submits ACK25 once, waits for26 and USB delivery,
submits ACK26 once after the shared5s minimum, then ends on a valid fresh21.
The owner observed fast write availability after a manual `21 → 26 → 21`
cycle; automatic-cycle hardware validation is documented in the afternoon session. See the
[hardware record](validation.md#retour-de-0x24-et-disponibilité-des-écritures--27-novembre-2026).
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

Nouvelle comparaison contrôlée rapportée : K1 passe de 18 à 20 °C, K1 et K2
s'ouvrent (K2 naturellement) ; les champs inconnus de 21 ne changent pas avec
cette ouverture et l'offset 86 reste `0A` pour zéro puis deux bouches ouvertes.
Ce n'est pas un masque direct des bouches pour ces cas. Les relevés 24 suivants
viennent de l'utilisateur ; les offsets sont en LE16, base zéro :

| Heure | Bouches | 25–26 | 37–38 | 39–40 | 41–42 | 43–44 | 83–84 |
|---|---|---:|---:|---:|---:|---:|---:|
| 03:47:11 | aucune | 0 | 0 | 0 | 0 | 0 | 0 |
| 04:00:51 | K1 K2 | 3 | 290 | 3320 | 391 | 390 | 134 |
| 04:01:11 | K1 K2 | 3 | 289 | 3251 | 391 | 387 | 131 |
| 04:15:11 | K1 K2 K3 | 3 | 296 | 3592 | 545 | 542 | 30 |
| 04:15:31 | K1 K2 K3 | 3 | 296 | 3592 | 545 | 542 | 30 |
| 04:16:11 | K1 K2 K3 | 3 | 296 | 3598 | 545 | 542 | 30 |
| 04:22:51 | K2 K3 | 3 | 284 | 3064 | 195 | 195 | 195 |

25–26 est corrélé ici au fonctionnement du compresseur, sans identité établie ;
il ne représente ni le nombre ni un masque direct des bouches dans ces cas.
37–38 pourrait être un débit ou une autre grandeur de ventilation ; 39–40 /10
pourrait être la vitesse réelle du ventilateur intérieur. La documentation TOUG
décrit une vitesse réelle au registre 61 (`0x003D`) /10, une consigne de
ventilateur au registre 7 /10 et un débit cible au registre 64, mais aucune
égalité USB/Modbus simultanée n'a été mesurée ici. 83–84 reste inconnu ; 41–44
sont les fréquences cible et réelle du compresseur /10 déjà identifiées.

Le capteur `indoor_fan_speed`, lecture seule, expose 39–40 en uint16 LE /10
rpm sous le nom « Indoor fan speed (unconfirmed) ». Il est diagnostic,
activé par défaut sur AIR, désactivé par défaut sur AquaAIR et indépendant du mode développeur. Son attribution et
la correspondance avec le registre 61 de TOUG restent hypothétiques ; une
comparaison synchronisée des deux interfaces est nécessaire. Le capteur ne
sert à aucune décision interne, et sa publication n'entraîne pas de navigation.
Comme les autres mesures instantanées 24, il est invalidé dès la sortie de 24,
ou en cas de perte de communication ou de fraîcheur >60 s.

L'investigation MCP Home Assistant du device Modbus `esphome-aldes-tone` a
inventorié 12 entités et ne disposait de statistiques cinq minutes que pour la
température principale ; les états des autres entités et leurs derniers
changements ne reconstituent pas leur historique complet. Les bouches de cette
ancienne passerelle sont mesurées par GPIO, pas directement par registre Modbus ;
la configuration de référence utilise notamment des filtres de temporisation,
dont l'application à l'installation personnelle doit être vérifiée. Aucun
capteur de bouche ne doit être déduit approximativement de ces observations.
Les registres TOUG correspondent à l'interface télécommande et ne sont pas à
transposer sans vérification à l'interface Modbus utilisateur.

Lors de cette consultation, le dernier changement connu de `bouche_k2` était
vers `on` à 03:55:17 et celui de `bouche_k3` vers `on` à 04:11:44 ; le dernier
changement connu de `bouche_k1a` était vers `off` à 04:18:42. La température
principale était agrégée à 18,18 °C pour 04:00–04:05 ; la tranche 04:10–04:15
allait de 18,18 à 18,31 °C. Ces états et agrégats ne donnent ni l'historique
exhaustif ni les valeurs à la seconde, et ne valident aucune égalité numérique
avec les champs 24. Les valeurs antérieures aux derniers changements, les
notifications à valeur identique et les changements non enregistrés ne sont
pas déductibles de ces seuls outils.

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
15min; periodic technical polling is disabled in the daily reference configuration. Native tests are not
hardware validation of the forthcoming write trials.

Settings writes keep the observed masked88-byte template: only the targeted
setpoint/mode or vacation dates change. No RX frame is copied into a write.
AIR rejects ECS writes; AquaAIR accepts configured ECS entities. Valid22 bounds, bound persistent cache, optional YAML limits and finally
mode-specific Aldes fallback are applied, with half-degree steps. USB completion only starts readback
waiting; only a newer matching21 can confirm the setting. Consultations and
writes are serialized; no automatic retry occurs on uncertain delivery.

The former unchanged-K1 rewrite and experimental K6 write tools have been
retired, along with the three Advance buttons. Manual Debug K1 ±0.5 °C remain
available with explicit write permission, fresh K1 evidence and mode-specific
effective limits. See [current developer tools](development.md) for their guards
and the distinction between elementary commands and acquisition orchestration.
Historical experiments below retain their original observations.

USB mounted, recent valid PAC communication, fresh21, and write readiness
are separate diagnostics. Report age is now labelled Report21 age; last valid
report age includes secondary pages. Valid communication never bypasses the
21 readiness requirement for writing.

A spontaneous 24→21 return with unchanged observed setpoints has now been
reported after about 13 min 40 s (see the hardware validation). Its trigger and
repeatability remain unknown, including the possibility of a same-value internal
notification. Earlier spontaneous setpoint changes also predate the USB gateway.
No automatic navigation or corrective heuristic is justified by this occurrence.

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

A clean initial connection earns session-local transport stabilization on its
first valid fresh21 report. A genuine transport fault, disconnect or subsequent
USB reset revokes it and requires three fresh21 reports.
After normal navigation, it survives valid secondary reports and recognized
interruptions: the first new valid, fresh21 restores write availability. A
secondary page never itself authorizes a write. The separate recovery readiness and its budgets retain
their three-report rule. Admission is also snapshotted across a settings write,
so a matching readback can restore aptitude after an isolated checksum rejection.
The rejected frame is never accepted or repaired: TX_DONE and a newer, valid,
matching21 are still required.

The initial enumeration reset is distinguished from later USB resets. Native
tests exercise this distinction. Fast startup and a confirmed write before the
third report were validated on the reference hardware; recovery after an actual
disconnect remains to be validated. See the [hardware record](validation.md#démarrage-rapide-et-feedback-utilisateur--validation-matérielle).
No configuration option changes these rules.

Only one checksum rejection after TX_DONE qualifies for fast restoration. A
second rejection, another framing fault, stale origin report, timeout, transport
fault, reset or disconnect revokes eligibility. A secondary report during a
pending write revokes pending restoration eligibility; it cannot confirm a
write. A recognized interruption is not treated as a transport fault. The
energy loop finishes on the first fresh21 after its return command, while the
normal transaction and USB-idle guards continue to apply. No retry or command
replay is added, and write aptitude does not reset recovery budgets or blocks.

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


La session de midi du 27 novembre confirme quatre sondes AIR et documente un retour spontané 0x24 → 0x21, sans cause établie, ainsi que des intervalles 0x20 d'environ 80 s : voir [validation](validation.md#session-ihm-de-midi--27-novembre-2026). Les horodatages de logs groupés ne garantissent pas l'instant de réception réel.


## Automatic acquisition implementation

See [automatic-acquisition.md](automatic-acquisition.md) for the opt-in shared controller, page-specific 0x20 freshness, durable AIR K1 return, concurrency limits and pending hardware qualification. The acquisition controller follows observed pages, including spontaneous returns, rather than assuming ACK destinations.
