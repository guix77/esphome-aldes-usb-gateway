# Rapport 0x24 : analyse USB, IHM et Home Assistant

Analyse du 27 novembre 2026, sur une T.One **AIR**, trois zones, sans ECS.
Offsets **base zéro dans la trame complète**, en-tête compris. Analyse passive : aucune action Home Assistant, lecture Modbus supplémentaire,
navigation USB ou modification de consigne. Les capteurs AIR ont ensuite été
implémentés et la configuration personnelle actualisée, sans compilation.

Les résultats les plus solides sont la vitesse réelle du ventilateur à 39–40,
les fréquences compresseur à 41–44 et la température extérieure à 45–46.
Les températures Th5/Th6/Th3/ThoR1 à 51/53/59/67 sont confirmées sur AIR par le relevé complémentaire ci-dessous ; cette validation ne concerne pas AquaAIR.
**83–84 n'est pas une seconde fréquence complète : 83 = 43 et 84 = 0 dans les
70 trames.** La consigne ventilateur, l'EEV1, le courant et la sortie compresseur
ne sont pas identifiés. L'ancienne passerelle Modbus n'expose pas ces mesures.

## Validation IHM complémentaire — 27 novembre, midi

Les [27 trames 0x24 complètes](captures/report24-ihm-2026-11-27.jsonl) sont conservées séparément du corpus historique de 70 trames. À 12:00:31, les octets `9A 08`, `D8 09`, `90 0B`, `70 03` donnent respectivement 22,02 ; 25,20 ; 29,60 ; 8,80 °C pour Th5 crosse, Th6 capillaire, Th3 ligne gaz et ThoR1 échangeur extérieur. L'IHM vers 12:00 indiquait 22, 25, 29–30 et 9 °C. L'affichage est moins précis et les photos ne sont pas parfaitement synchronisées. Validation limitée à AIR.

Les relevés IHM complets fournis sont ci-dessous. Les colonnes 11:50–11:54 ne sont pas corrélées à une trame 0x24 contemporaine ; les autres heures restent approximatives.

| Paramètre IHM | 11:48 | 11:50–51 | 11:54 | 11:58–59 | 12:00 |
|---|---:|---:|---:|---:|---:|
| Compresseur cible / réel (Hz) | 28,5 / 28,5 | 28,5 / 28,2 | 28,5 / 28,5 | 0 / 0 | 0 / 0 |
| Ventilateur intérieur cible / réel (rpm) | 290 / 294 | 290 / 290 | 290 / 294 | 0 / 277 | 0 / 0 |
| Ventilateur extérieur, niveau | 4 | 4 | 4 | 0 | 0 |
| Th5 / Th6 / Th3 (°C) | 46 / 46 / 46 | 45 / 46 / 48 | 47 / 45 / 47 | 24 / 26 / 32 | 22 / 25 / 29–30 |
| Sortie compresseur / ThoR1 (°C) | 47 / 4 | 50 / 5 | 47 / 5 | 37 / 9 | 36 / 9 |
| EEV1 (impulsions) | 102 | 101 | 96 | 250 | — |
| Temps compresseur ON / OFF | 4:32 / 0 | 6:53 / 0 | 10:50 / 0 | 0 / 3:32 | 0 / 4:52 |
| Courant (A) | 2,4 | 2,4 | 2,4 | 0 | 0 |
| Vitesse d'air cible (m/s) | 4 | 4 | 4 | 0 | 0 |
| Pression statique cible (Pa) | 12 | 12 | 12 | 10 | — |
| Débit cible (m³/h) | 230 | 230 | 230 | 0 | 0 |

Le champ 55–56, S16 LE /100 provisoire, vaut 22,40 avant chauffage, 11,92–12,37 en chauffage, puis 17,03 à 11:58:51, 18,46 à 12:00:31 et 19,68 à 12:02:51. Température ? Pression ? Aucune hypothèse privilégiée ; unité et identité inconnues. Le diagnostic `unknown_sensor_55_56` expose ce nombre sans unité ni classe d'appareil.

À 11:48, l'IHM indiquait compresseur cible/réel 28,5/28,5 Hz, ventilation cible/réelle 290/294 rpm, niveau extérieur 4, Th5/Th6/Th3 46/46/46 °C, sortie 47 °C, ThoR1 4 °C, EEV1 102, courant 2,4 A, vitesse/pression/débit cibles 4 m/s, 12 Pa et 230 m³/h. À 11:50–11:54 les valeurs IHM rapportées ne disposent **pas** de trames 0x24 contemporaines. À 11:58–11:59, l'IHM indiquait compresseur 0 Hz, ventilateur réel 277 rpm, Th5/Th6/Th3 24/26/32 °C, sortie 37 °C et ThoR1 9 °C ; à 12:00, ventilateur 0 et sortie 36 °C. Les durées ON/OFF rapportées évoluent de 4:32/0 à 11:48 à 0/4:52 à 12:00 ; leur format reste à confirmer.

37–38 vaut 281 en chauffage, 277 en post-ventilation puis 0 : ce n'est pas exactement la consigne IHM 290 rpm. 83–84 vaut 26–29 en chauffage puis 0 ; courant possible, mais /10 ne correspond pas exactement aux 2,4 A affichés. De plus, les trames examinées reproduisent l'octet bas de 43 : cette corrélation empêche de conclure à une mesure indépendante. Post-ventilation : fréquence compresseur 0 et ventilateur 276,8 rpm à 11:58:51, 135,8 à 11:59:11, puis 0 à 11:59:31.

## Complément du 27 novembre : 12 rapports supplémentaires

Le fichier fourni contient 12 rapports complets valides de 09:25:21.212 à
09:29:01.204 CET, reproduits dans [le corpus anonymisé](captures/report24-2026-11-27.jsonl).
La dernière trame est identique à A2, horodatée différemment de 5 ms selon
la ligne de log ; elle ne compte qu’une fois. Total : 58 + 12 = **70**.
Les trames de ce matin montrent Th5 candidat 33,37 → 46,64 °C, Th6
32,71 → 45,76 °C, Th3 33,85 → 47,31 °C, ThoR1 −0,10 → 4,50 °C.
Cette évolution soutient les interprétations précédentes sans les valider
individuellement à chaque instant : l’IHM n’est disponible qu’en fin de série.
Les 70 trames confirment 83 = 43, 84 = 0 et la relation entre 61 et 63 ;
30 ont une fréquence brute supérieure à 255. Les sentinelles restent présentes
aux quatre offsets dans les 70 trames. Les plages et corrélations ci-dessous
ont été recalculées sur le corpus complet.

## Sources et périmètre des preuves

| Repère | Source et portée |
|---|---|
| L | 58 rapports 24 originaux du 26 novembre, dans `captures/frames.jsonl` local ignoré par Git, de 17:21:52.887 à 21:31:22.707. Tous complets, 87 octets, signature `FA FD 57 FF 24`, marqueur FE à 85, somme modulo 256 nulle. |
| P | Les mêmes 58 rapports dans [frames.jsonl](captures/frames.jsonl). Leur contenu 24 est identique à L ; ce ne sont pas 58 observations supplémentaires. L'anonymisation des autres pages ne change pas 24. |
| A0 | IHM arrêt du 26 à 18:04–18:05, rapprochée de L à 18:05:12.630 ; [notes de capture](captures/README.md). |
| A1 | IHM chauffage du 26 à 20:52–20:53, rapprochée de L à 20:52:02.726 ; mêmes notes. Les relevés ne sont pas simultanés à la milliseconde. |
| A2 | Relevés IHM fournis par l'utilisateur pour le 27 à 09:28–09:29 et trame complète à 09:29:01.199 reproduite ci-dessous. Une seule trame brute nouvelle, pas une série USB du matin. |
| R | Tableau des relevés utilisateur du 27 à 03:47–04:22 dans [protocol.md](protocol.md), notamment 39/41/43/83. Données partielles rapportées, hors du décompte des 70 trames complètes. |
| H | MCP Home Assistant, lectures du 27 à 09:35–09:38 CET : inventaire par appareil et intégration, états/attributs/timestamps via `render_template`, statistiques via `history.get_history`. Voir les deux exports liés plus bas. |
| U | Code de cette passerelle USB : [secondary.h](../components/aldes_usb/secondary.h), [publication](../components/aldes_usb/aldes_usb.cpp). Établit la provenance des entités USB, pas une observation Modbus indépendante. |
| M | [Ancienne passerelle Modbus utilisateur](https://github.com/guix77/esphome-aldes-tone/tree/26d9831b84075c555bbf35ef14734e37141b211e), README local à cette révision. Configuration de référence, pas preuve de la configuration réellement flashée. |
| T | [Table communautaire TOUG de l'interface télécommande](https://github.com/djtef/toug/blob/main/doc/telecommande.md), lue aussi via GitHub MCP ; blob `da50b34e5aafa276ab7ca12fe743a96571e49d5c`. Ce bus n'est pas interchangeable avec l'interface Modbus utilisateur. |
| C | [Mappings communautaires archivés](https://github.com/kikisarem/aldes-pilot-community/blob/17f6ae941552a4dd8db7d1866445fdb7361c05a8/COMMUNITY_PROTOCOL.md), également résumés dans [references.md](references.md). Certaines attributions AquaAIR contredisent les relevés AIR. |

SHA-256 de L : `08fa6287e291cf72ec174c675da48940cde8bcb6950d889708e4f177a405157c`.
SHA-256 du fichier P entier : `c3bcb82f8f1ac570b1ebc8eb8e1657fef95602116b8cd1432e9fba2c41ecbf02`.
Le journal local `captures/writes-2026-11-27-original.log` a également été
reconstitué par blocs RAW RX contigus : **aucun rapport 24 complet valide**.
Ses préfixes interrompus ne sont pas des échantillons utilisables de 87 octets.

L + les 12 trames du matin = **70 trames**, dont 32 avec ventilateur et compresseur nuls et 38 en
fonctionnement. Entre les 58 trames du 26, 52/57 intervalles sont entre 19 et
21 secondes ; médiane 20,000 s, minimum 19,905 s, maximum 9 830,125 s.
Les trous et les publications de valeurs inchangées interdisent de traiter
ce corpus comme un enregistrement continu ou 70 points indépendants de l'IHM.

### Trame A2

```text
FA FD 57 FF 24 08 07 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 03 00 00 00 00 00 5A
00 00 00 5A 00 1A 01 79 0B DB 00 D7 00 BC 02 60 F0 60 F0 38 12 E0 11 97 04 60 F0 7B 12 87 C6 4B
FD 60 F0 C2 01 13 09 25 09 E4 04 02 0C 91 13 31 35 D1 66 D7 00 FE 69
```

Longueur annoncée et reçue 87 ; checksum valide. L'heure est supposée être
l'heure civile Europe/Paris comme les autres logs fournis, donc UTC+01:00.
Le 27 novembre, 09:29:01.199 CET = 08:29:01.199 UTC. Lors de la session ultérieure, les horloges Aldes, iPhone et Home Assistant concordaient en heure d’hiver.

Relevé A2 fourni par l'utilisateur, entre 09:28 et 09:29 :

| Grandeur IHM | Valeur |
|---|---|
| Ventilateur UI cible / réel | 290 / 293 rpm |
| Compresseur cible / réel | 21,9 / 21,5 Hz |
| Niveau ventilateur extérieur | 4 |
| Th5 / Th6 / Th3 | 47 / 46 / 47 °C |
| EEV1 | 68 impulsions |
| Sortie compresseur / désurchauffe | 48 / 0 °C |
| ThoR1 / extérieur | 5 / 7 °C |
| Compresseur ON / OFF | 6:21 / 0 (format du temps ON à préciser) |
| Courant compresseur | 1,6–1,9 A |
| Vitesse air / pression statique / débit cibles | 4,0 m/s / 12 Pa / 230 m³/h |
| Dégivrage / protection compresseur / défaut UE | OFF / 00 / 00 |

HA affichait simultanément 293,7 rpm et les mêmes fréquences que l'IHM ;
l'identification de leur provenance USB est détaillée plus bas.

## Inventaire exhaustif accessible de l'ancienne passerelle

`device_entities()` pour l'appareil nommé `esphome-aldes-tone` renvoie **14
entités** ; la recherche globale des identifiants et la liste de l'intégration
ESPHome retrouvent exactement les mêmes 14. Cela complète le précédent inventaire
de 12 : version logiciel et identifiant IHM sont aussi accessibles maintenant.
L'exhaustivité porte sur le registre accessible au MCP, pas sur les capteurs
internes du firmware ou des entités supprimées/non enregistrées.

Tous les identifiants ci-dessous sont de la forme
`<domaine>.esphome_aldes_tone_<suffixe>`. Capture à **09:36:36.323201+01:00**.
Les trois timestamps `last_changed`, `last_updated`, `last_reported` sont
identiques pour chacune de ces entités ; une seule colonne les représente.
Les valeurs exactes, attributs et timestamps UTC sont dans le
[snapshot JSON](captures/report24-home-assistant-snapshot.json).
L'identifiant IHM est volontairement masqué, sans omission de l'entité.

| Domaine / suffixe | État observé | Nature / indépendance par rapport à l'USB | Timestamp commun le 27, UTC |
|---|---|---|---|
| sensor / `temperature_principale` | 17,0599994659424 °C, soit 17,06 | Seule sonde de température exposée par l'ancien appareil ; M : registre utilisateur 120 / `0x0078`, S16 /100. Identité physique « principale », pas extérieure ou sonde frigorifique démontrée. Indépendante du décodeur USB. | 08:23:29.725613Z |
| sensor / `aiguillage_vanne` | Air | Traduction textuelle d'un état Modbus ; M : 100 / `0x0064`. Témoin indépendant de routage, pas une position de bouche. | 03:42:33.618103Z |
| sensor / `version_logiciel` | 33076 | Métadonnée ; M : 1 / `0x0001`, U16. | 03:42:33.616940Z |
| sensor / `identifiant_ihm` | masqué | Identifiant, M : 14–15 / `0x000E–0x000F`, U32 ; aucune mesure thermique. | 03:42:33.617367Z |
| select / `mode_air` | heat | État/commande, M : 122 / `0x007A`. La référence utilise `optimistic: true` : ce n'est pas une mesure physique indépendante de fonctionnement. | 08:21:29.863672Z |
| binary_sensor / `changer_filtre` | off | Diagnostic Modbus, M : 130 / `0x0082` ; pas une température. | 03:42:33.614797Z |
| binary_sensor / `bouche_k1a` | on | Entrée GPIO dans M, pas registre Modbus ; signal de commande électrique, pas mesure mécanique de position. | 08:21:42.460438Z |
| binary_sensor / `bouche_k2` | off | Même nature GPIO. | 05:57:15.677508Z |
| binary_sensor / `bouche_k3` | off | Même nature GPIO. | 08:28:45.358593Z |
| number / `thermostat_1` | 16 °C | Consigne, pas sonde ; M associe thermostat 1 à `0x0096`, /100. Correspondance du nom installé à confirmer. | 08:34:30.178663Z |
| number / `thermostat_3` | 0 °C | Consigne, pas sonde ; l'adressage exact installé n'est pas accessible. Ne pas déduire le canal USB du seul suffixe numérique. | 06:20:16.057795Z |
| number / `thermostat_4` | 0 °C | Même réserve ; bornes HA des trois numbers : 0–31 °C, pas 16–31 comme certains exemples publics. | 03:42:33.643677Z |
| number / `tarif_hp` | 0,214 € | Paramètre tarifaire, M : 160 / `0x00A0`, /1000 ; pas une mesure. | 08:16:04.899319Z |
| number / `tarif_hc` | 0,159 € | Paramètre tarifaire, M : 161 / `0x00A1`, /1000. | 08:16:19.837564Z |

Le snapshot n'est pas celui de 09:29 : par exemple la consigne thermostat_1
observée à 09:36 a un dernier changement à 09:34:30 CET. On ne la projette pas
rétroactivement sur la trame A2, qui contient 18 °C à 5–6.

**Aucun** capteur Th5, Th6, Th3, ThoR1, sortie compresseur, courant, EEV,
ventilateur, fréquence, pression ou débit n'est enregistré sur cet appareil.
La date/heure, d'autres thermostats et les capteurs `internal` des exemples M
ne sont pas des entités supplémentaires observées dans l'installation.
La référence M filtre les GPIO par `delayed_on: 100ms` et `delayed_off: 50000ms` ;
ces délais sont plausibles mais non vérifiés dans le firmware installé.

La recherche des climates trouve aussi trois thermostats sans appareil associé
(identifiants privés non publiés), affichant respectivement 17,1 / 17,1 / 15,3 °C
et des consignes 16 / 0 / 0 °C. Ils sont compatibles avec les climates templates
décrits dans M, mais le MCP ne donne pas leur définition. Leur `hvac_action`
et leurs températures ne constituent pas de nouvelles lectures Modbus démontrées.
M utilise des sondes externes pour `current_temperature` et combine mode et GPIO
pour `hvac_action`. La filiation exacte de ces trois climates installés reste
à vérifier dans une configuration fournie ultérieurement, sans rien modifier.

### Historiques réellement récupérés et limites du MCP

Requête explicite : **2026-11-26T11:00:00+01:00 →
2026-11-27T09:35:00+01:00**, `period: 5minute`.
Les [statistiques CSV](captures/report24-home-assistant-statistics.csv) conservent
toutes les lignes retournées, avec entité, unité, début de période, moyenne,
minimum et maximum. Ce sont des agrégats HA, pas des trames ou des états bruts.

- Ancienne passerelle : **271 lignes** pour `temperature_principale` ; dernier
  début de tranche 09:30, étendue 15,87 à 20,25 °C sur la période demandée.
  Les **13 autres entités**, identifiant IHM compris, répondent
  `No statistics are recorded for this entity.` Les trois climates examinés
  répondent également ainsi. Cela n'établit pas l'absence d'historique dans le
  Recorder HA : il n'est pas exposé par cet outil.
- Passerelle USB : 58 lignes ventilateur, 101 par entité pour chacune des deux
  fréquences compresseur et l'extérieur, soit **632 lignes CSV** au total avec
  l'ancienne température. Le ventilateur n'a des statistiques qu'à partir de
  04:45 le 27 ; les trois autres capteurs USB à partir de 22:50 le 26, avec des
  trous. Ils ne couvrent donc pas A0 et A1 aux heures des captures du 26.
- `history.get_history` expose des statistiques numériques sur intervalles
  terminés, au pas minimal de cinq minutes dans ce MCP. Pas d'accès annoncé
  aux changements bruts à la seconde, au logbook, aux états binaires historiques
  ou à une liste des échantillons ayant produit moyenne/min/max. Les statistiques
  cinq minutes sont habituellement conservées dix jours selon le contrat outil ;
  la rétention réelle de cette installation n'a pas été auditée.
- `render_template` permet l'état **actuel**, les attributs et les derniers
  timestamps ; il ne permet pas de lire arbitrairement un état ancien du Recorder.
  `last_changed` n'est ni un historique complet ni la date de mesure physique.
  Même `last_reported` mesure une publication HA, pas une acquisition PAC.
  Une limite de 16 384 caractères a nécessité de cibler les appareils plutôt
  qu'exporter tous les attributs de la maison en une seule réponse.
- Pas de lecture du firmware/configuration Modbus installé, de ses intervalles
  de polling, filtres, `skip_updates`, précision réelle des sondes ou décalage
  des horloges. On ne remplace pas ces inconnues par des valeurs par défaut.

### Capteurs techniques HA : provenance et timestamps

Les quatre entités ci-dessous appartiennent à **l'appareil USB**, pas à
`esphome-aldes-tone`. U lit explicitement les offsets indiqués. Le snapshot
technique date de 09:38:53.789202 CET ; les trois timestamps de chaque ligne
sont à nouveau identiques. Ils ne constituent donc pas une corrélation Modbus/USB.

| Entité HA complète | Valeur arrondie | Offset USB | Dernière publication UTC le 27 |
|---|---:|---|---|
| `sensor.local_technique_esphome_aldes_usb_gateway_indoor_fan_speed_unconfirmed` | 293,7 rpm | 39 /10 | 08:29:01.260022Z |
| `sensor.local_technique_aldes_gateway_compressor_target_frequency` | 21,9 Hz | 41 /10 | 08:26:01.265010Z |
| `sensor.local_technique_aldes_gateway_compressor_frequency` | 21,5 Hz | 43 /10 | 08:29:01.259462Z |
| `sensor.local_technique_aldes_gateway_outside_temperature` | 7 °C | 45 /100 | 08:27:21.262865Z |

La publication ventilateur suit la trame A2 d'environ **61 ms**, la fréquence
réelle de 60 ms, sous réserve des horloges. C'est une preuve du chemin USB→HA.
Les traces flottantes `293.700012207031` et `21.8999996185303` ne sont pas une
précision physique supérieure aux pas de 0,1 rpm/Hz du décodage.

U publie les valeurs modifiées et conserve les dernières observations secondaires
jusqu'à 24 h. Ainsi les statistiques ventilateur indiquent 328,2 rpm sans
variation de 04:50 à 09:20, puis 289,9–328,2 entre 09:25 et 09:30 ; cela ne prouve
pas une vitesse physique constante pendant quatre heures. La tranche 09:30–09:35
est à 293,7 alors qu'aucune nouvelle trame brute de cette période n'est fournie.
Même réserve pour le palier compresseur 27,7/27,2 Hz et extérieur 7 °C.

## Corrélations temporelles et précision

Les cellules de comparaison ci-dessous donnent **USB / IHM** ; les
IHM sont des lectures entières ou au dixième, pas une métrologie au centième.
L'arrondi d'affichage, le délai de polling et les 20 s entre rapports expliquent
des écarts modestes, sans autoriser l'ajustement arbitraire d'une échelle.

| Champ candidat | A0 arrêt | A1 chauffage | A2 chauffage | Bilan |
|---|---|---|---|---|
| 37 /1, consigne ventilateur ? | 0 / 0 rpm | **275 / 290** rpm | **282 / 290** rpm | Attribution directe non soutenue par ces relevés. |
| 39 /10, ventilateur réel | 0 / 0 rpm | 290,1 / 290 rpm | 293,7 / 293 rpm | Forte, sur arrêt et deux points actifs ; HA dérivé = 293,7. |
| 41 /10, compresseur cible | 0 / 0 Hz | 15 / 15 Hz | 21,9 / 21,9 Hz | Forte. |
| 43 /10, compresseur réel | 0 / 0 Hz | 35 / 34,7 Hz | 21,5 / 21,5 Hz | Forte, variation de 0,3 Hz entre publications plausible en A1. |
| 45 /100, extérieur | 11 / 11 °C | 8,3 / 8 °C | 7 / 7 °C | Forte. |
| 51 /100, Th5 | 22,18 / 22 °C | 56 / 56 °C | 46,64 / 47 °C | Confirmé sur AIR par le relevé complémentaire. |
| 53 /100, Th6 | 23,04 / 23 °C | 55,52 / 56 °C | 45,76 / 46 °C | Confirmé sur AIR par le relevé complémentaire. |
| 59 /100, Th3 | 22,49 / 22 °C | 56,84 / 57 °C | 47,31 / 47 °C | Confirmé sur AIR par le relevé complémentaire. |
| 67 /100, ThoR1 | 10,6 / 11 °C | 6,3 / 6 °C | 4,5 / 5 °C | Confirmé sur AIR par le relevé complémentaire. |
| 75 /100, sortie compresseur ? | **31,62 / 30** °C | **30,18 / 59** °C | **30,74 / 48** °C | Attribution contredite sur AIR. |

Le couple 51/53 se sépare en A0 et A2 : il ne faut pas compter les deux « 56 °C »
d'A1 comme deux preuves discriminantes. Th3/sortie compresseur sont voisins en
A2, mais leur différence nette en A0/A1 favorise Th3 pour 59. Le relevé complémentaire de 12 h en tête de document confirme désormais ces noms sur AIR.

Pour 37, les écarts aux consignes IHM ne soutiennent pas l'identité directe ;
la désynchronisation ne permet cependant pas d'exclure une cible instantanée
différente au moment précis de chaque trame. Il faut une série synchronisée
pour rejeter définitivement cette hypothèse, pas seulement ces deux égalités
manquantes.

### Comparaison avec la température Modbus principale

| Tranche HA (CET) | Moyenne ; min–max °C | USB disponible dans cette tranche | Résultat |
|---|---|---|---|
| 26, 17:20–17:25 | 16,56 ; 16,56–16,56 | Plusieurs rapports L | Pas d'équivalence /100 à une sonde 24. |
| 26, 18:05–18:10 | 16,43 ; 16,43–16,43 | A0 18:05:12.630 | 45=11 ; 51=22,18 ; 53=23,04 ; 59=22,49 ; 67=10,6 : aucune ne correspond. |
| 26, 20:50–20:55 | 17,87 ; 17,87–17,87 | A1 20:52:02.726 | Les sondes 24 sont ailleurs ; les mots de consigne à 18 peuvent coïncider approximativement sans être des sondes. |
| 26, 21:15–21:20 | 18,31 ; 18,31–18,31 | Plusieurs rapports L | Aucune nouvelle correspondance thermique /100. |
| 27, 09:25–09:30 | 17,06 ; 17,06–17,06 | A2 | 45=7 ; 51=46,64 ; 53=45,76 ; 59=47,31 ; 67=4,5 ; 69=23,23 ; 71=23,41 : aucune correspondance. |

Recherche sur les 70 trames, chaque fenêtre de deux octets de la charge utile,
S16 LE /100, appariée à sa tranche HA : **aucune** fenêtre autre que les consignes
5/7 n'entre dans min–max ±0,15 °C même une fois. Les consignes n'y entrent que
19/70 fois chacune et sont déjà identifiées comme paramètres. Le seuil est
un filtre exploratoire, pas une précision de sonde ou un délai certifié.
Cela écarte un mapping direct évident de la température principale dans 24 ;
cela ne prouve pas son absence sous tout encodage ou avec un retard inconnu.

## Cartographie exhaustive des 87 octets

Chaque octet 0–86 figure exactement une fois dans le tableau. Les regroupements
LE16 sont confirmés pour certains champs, **hypothétiques** pour les inconnus.
`S16` = signé complément à deux, `U16` = non signé. Pour les seules températures
positives, le signe physique reste à valider ; S16 est cohérent avec `F060`.

Confiance : **forte** = plusieurs régimes et témoin indépendant cohérent ;
**probable** = plusieurs rapprochements mais identité/précision encore ambiguë ;
**structure** = propriété des octets établie sans signification physique ;
**faible/inconnue** = aucune attribution suffisante. Les plages sont des valeurs
brutes observées dans les 70 trames L et du matin, pas des bornes constructeur.

| Octets | Hex A2 | Format / plage brute | Interprétation et confiance ; preuves |
|---|---|---|---|
| 0 | FA | U8 constant | Signature RX, **structure**, 70/70. |
| 1 | FD | U8 constant | Signature RX, **structure**, 70/70. |
| 2 | 57 | U8 = 87 | Longueur complète, **structure**, 70/70. |
| 3 | FF | U8 constant | En-tête ; rôle précis **inconnu**, pas déclaré réservé. |
| 4 | 24 | U8 constant | Identifiant de rapport, **structure**, 70/70. |
| 5–6 | 08 07 | U16 LE /100 ; 1600–1800 | Consigne zone K1 = 18 °C, **forte** sur cette AIR, L/R et validations antérieures des consignes. Pas température mesurée. |
| 7–8 | 00 00 | U16 LE /100 ; {0,1600,1800,1900} | Consigne K2 = 0, **forte** localement ; ne pas importer la numérotation K1b du Modbus télécommande. |
| 9–10 | 00 00 | U16 LE /100 ; {0,1800} | Consigne K3 = 0, **forte** localement ; L/R. |
| 11–12 | 00 00 | Mot possible = 0, 70/70 | **Inconnu** ; zone/paramètre supplémentaire possible, non validé. |
| 13–14 | 00 00 | Mot possible = 0, 70/70 | **Inconnu** ; ne pas transposer les consignes 21 à ces offsets. |
| 15–16 | 00 00 | Mot possible = 0, 70/70 | **Inconnu** ; K4–K6 non validés, R n'a pas établi de variation. |
| 17–18 | 00 00 | Mot possible = 0, 70/70 | **Inconnu**, ni inutilisé ni réservé démontré. |
| 19–20 | 00 00 | Mot possible = 0, 70/70 | **Inconnu**, idem. |
| 21–22 | 00 00 | Mot possible = 0, 70/70 | **Inconnu**, idem. |
| 23–24 | 00 00 | Mot possible = 0, 70/70 | **Inconnu**, idem. |
| 25–26 | 03 00 | U16 LE ? {0,3} | État corrélé arrêt/fonctionnement, identité **inconnue** ; 32 zéros/38 trois. R contredit compte ou masque direct de bouches. |
| 27–28 | 00 00 | Mot possible = 0 | **Inconnu**. Égalité avec défaut/protection OFF insuffisante. |
| 29–30 | 00 00 | U16 LE ? = 0 | **Faible** : angle vanne communautaire C ; non validé AIR. |
| 31–32 | 5A 00 | U16 LE ? = 90 | **Faible** : autre angle vanne possible par voisinage ; aucune comparaison IHM locale. |
| 33–34 | 00 00 | U16 LE ? = 0 | **Inconnu**. |
| 35–36 | 5A 00 | U16 LE ? = 90 | **Inconnu** ; égalité avec 31–32 constante, pas preuve de duplication dynamique. |
| 37–38 | 1A 01 | U16 LE ? {0,274,275,276,282} | Grandeur liée à la ventilation, **inconnue** ; 282 n'est ni consigne 290 rpm ni débit cible 230 m³/h. A0/A1/A2 et R. |
| 39–40 | 79 0B | U16 LE /10 ; 0–2963 | Ventilateur intérieur **réel**, 293,7 rpm, **forte**, A0/A1/A2 ; H dérivé et R compatibles. |
| 41–42 | DB 00 | U16 LE /10 ; {0,150,210,219,225,600} | Fréquence cible compresseur, 21,9 Hz, **forte**, A0/A1/A2/R. 42 vaut aussi 2 pour la cible brute 600 dans la série du matin. |
| 43–44 | D7 00 | U16 LE /10 ; 0–400 | Fréquence réelle compresseur, 21,5 Hz, **forte**, A0/A1/A2/R. Le poids fort varie, nécessaire au-delà de 25,5 Hz. |
| 45–46 | BC 02 | S16 LE /100 ; 700–1100 | Extérieur ThoA, 7 °C, **forte**, A0/A1/A2/C ; signe négatif physique non observé. |
| 47–48 | 60 F0 | S16 LE /100 = −40 | Sentinelle probable de sonde ECS haute absente, **probable** (C + AIR sans ECS), 70/70 ; pas une température physique. |
| 49–50 | 60 F0 | S16 LE /100 = −40 | Sentinelle probable ECS basse absente, même réserve, 70/70. |
| 51–52 | 38 12 | S16 LE /100 ; 2191–5608 | Th5 air crosse = 46,64 °C, **confirmé sur AIR**, voir complément. |
| 53–54 | E0 11 | S16 LE /100 ; 2302–5556 | Th6 air capillaire = 45,76 °C, **confirmé sur AIR**, voir complément. |
| 55–56 | 97 04 | S16 LE ? ; 901–2164 | **Inconnu** ; /100 provisoire donne 11,75 sans unité. Température ou pression possibles, identité non démontrée. |
| 57–58 | 60 F0 | S16 LE /100 = −40 | Sentinelle probable, **probable** sur AIR ; C y place Th3 sur une autre installation. L'IHM AIR affiche 47 °C : attribution Th3 ici contredite. |
| 59–60 | 7B 12 | S16 LE /100 ; 2240–5688 | Ligne gaz Th3 = 47,31 °C, **confirmé sur AIR** ; voir complément. |
| 61–62 | 87 C6 | S16 LE ? ; −14736 à −14690 | **Inconnu**, −147,13 avec /100 n'est pas ThoR1 à 5 °C ; C non transférable. Dépendance exacte avec 63–64, voir ci-dessous. |
| 63–64 | 4B FD | S16 LE ? ; {−694,−693,−692} | **Inconnu**, ni pression ECS ni température validée sur AIR ; couplé à 61–62. |
| 65–66 | 60 F0 | S16 LE /100 = −40 | Sentinelle probable de canal absent, **probable** pour le marqueur ; identité de sonde **inconnue**, C et 70/70. |
| 67–68 | C2 01 | S16 LE /100 ; −10–1060 | ThoR1 = 4,5 °C, **confirmé sur AIR** ; ne pas le déplacer à 61 par analogie AquaAIR. |
| 69–70 | 13 09 | U/S16 LE ? ; 2267–2388 | **Inconnu** ; /100 = 23,23. Aucun match débit/vitesse air/pression cible ou température principale. |
| 71–72 | 25 09 | U/S16 LE ? ; 2286–2402 | **Inconnu** ; /100 = 23,41. Fortement lié à 69, pas preuve d'une seconde sonde indépendante. |
| 73–74 | E4 04 | U/S16 LE ? ; 1218–1287 | **Inconnu** ; /100 = 12,52 mais pression cible IHM 12 Pa ne suffit pas ; A0/A1 contredisent ce mapping direct. |
| 75–76 | 02 0C | U/S16 LE ? ; 2999–3170 | **Inconnu** ; 30,74 si /100. Sortie compresseur **contredite sur AIR** par A1/A2. |
| 77–78 | 91 13 | U/S16 LE ? ; 5004–5012 | **Inconnu** ; 50,09 si /100 ou 5,009 si /1000. Une tension d'alimentation n'est qu'une hypothèse numérique sans preuve externe. |
| 79–80 | 31 35 | U/S16 LE ? ; 12729–14239 | **Inconnu** ; 13617 brut. Ni EEV1 ni durée validée. Examiner aussi regroupement 79–82. |
| 81–82 | D1 66 | U/S16 LE ? ; 26258–26592 | **Inconnu** ; 26321 brut. Non monotone ; aucun compteur ou date démontré. |
| 83–84 | D7 00 | U8 recopié + zéro, ou U16 tronqué | **Structure très forte** : 83=43 et 84=0 dans 70/70, donc `LE16(83) = LE16(43) mod 256`. R confirme à des fréquences plus hautes. Cause/intention **inconnue**. |
| 85 | FE | U8 constant | Marqueur de fin avant checksum, **structure**, 70/70. |
| 86 | 69 | U8, variable | Checksum additif complément à deux : somme des 87 octets modulo 256 = 0, **structure**, 70/70. |

## Recherche systématique des formats et des dépendances

### Méthode et borne des résultats négatifs

Recherche sur **toutes les positions de charge utile** 5–84, sans imposer
l'alignement impair : entiers signés/non signés de 8/16/24/32 bits, LE et BE,
float32 IEEE754 LE/BE, BCD compact de 1–4 octets dans les deux ordres. Facteurs
testés pour les entiers : 1, 1/10, 1/100, 1/1000, 1/2, 1/4, 1/8, 1/16,
1/32, 1/64, 1/128, 1/256, 1/65536, 1/60 et 1/3600 ; BCD : 1 à 1/1000.
Les fenêtres ne franchissent pas le marqueur FE. On impose **la même position,
le même format et la même échelle** en A0/A1/A2, sans ajustement affine libre.

Tolérances exploratoires : ventilateur ±1 rpm ; compresseur cible ±0,05 Hz,
réel ±0,4 Hz ; extérieur ±0,6 °C, autres sondes ±0,8 °C ; sortie compresseur
±1 °C ; EEV ±2 impulsions ; courant ±0,4 A autour de 0/4,1/1,75 A ; niveau
UE exact ; débit ±1 m³/h ; pression ±0,5 Pa ; air ±0,1 m/s. La vitesse air A0
est supposée nulle pour ce seul filtre (non relevée explicitement), donc son
résultat négatif est moins concluant. Ces seuils ne certifient pas la précision
ou la synchronisation des appareils.

Les uniques fenêtres LE16 cohérentes des mesures thermiques sont 45,51,53,59,67 ;
39 correspond au ventilateur et 41/43 aux fréquences. S16/U16 sont indiscernables
sur ces seules valeurs positives. Le BE16 décalé à 60 /100 donne aussi
21,60/57,44/47,43 °C, dans la tolérance Th3 : c'est un **faux candidat non exclu
par les trois nombres seuls**, qui englobe une partie du champ 61. La cohérence
de la grille LE et les séries thermiques favorisent 59, sans transformer cette
préférence en preuve de frontière absolue. U8 à 41 /10 passe ces trois points,
mais R à 391/545 l'écarte comme format complet de fréquence cible.

Aucun de ces encodages fixes ne donne une correspondance sur les trois points
pour : **consigne ventilateur, sortie compresseur, EEV1, courant, niveau UE,
débit cible, pression statique cible**. Pas de nouveau mapping BCD ou float32.
Cela ne prouve pas que ces informations sont absentes de 24 : un codage non
linéaire, un bitfield, un champ multiplexé ou un décalage d'acquisition restent
possibles. Les états nuls ne permettent pas de distinguer dégivrage/protection/
défaut/désurchauffe/temps OFF parmi les nombreux zéros. Le relevé « 6:21 » du
temps ON ne précise pas ici son format h:min ou min:s ; on ne le convertit pas
arbitrairement pour attribuer un mot ou un uint32.

### 83 : duplication observée de l'octet faible

Les 30 trames avec fréquence brute >255 donnent **toutes** un mot différent à
83, exactement égal au reste modulo 256. Dans les 40 autres, les deux mots
sont égaux, mais cette égalité seule masquait le phénomène.

| Source | Réel brut 43–44 | Mot 83–84 | Relation |
|---|---:|---:|---|
| A0 | 0 | 0 | Bas huit bits. |
| A1 | 350 = `015E` | 94 = `005E` | 350−256. |
| R, 04:00:51 | 390 = `0186` | 134 = `0086` | 390−256. |
| R, 04:15:11 / 04:15:31 / 04:16:11 | 542 = `021E` | 30 = `001E` | 542−512. |
| R, 04:22:51 | 195 | 195 | En dessous de 256. |
| A2 | 215 | 215 | En dessous de 256. |

Une fréquence calculée à partir de 83 /10 ferait donc 9,4 Hz au lieu de 35 Hz
en A1 et 3 Hz au lieu de 54,2 Hz dans R. **Ne pas créer de capteur de fréquence
indépendant à partir de 83.** On ignore s'il s'agit volontairement d'un U8 avec
padding, d'une troncature dans la PAC ou d'une copie pour un usage interne.

### Sentinelles et autres champs liés

- `60 F0` = `0xF060` = **−4000 signé**, /100 = −40 °C ; non signé /100
  donnerait 615,36 °C et BE signé /100 248,16 °C. Les offsets 47/49/57/65 sont
  ainsi constants 70/70 sur cette AIR sans ECS. C corrobore un canal absent à
  65. C'est un marqueur probable de sonde absente/non utilisable, sans preuve
  permettant de séparer absence et défaut. Ne pas convertir toutes les valeurs
  −40 de tous les champs en « absent » sans connaître leur type.
- 61–64 n'est pas équivalent à ces sentinelles. Trois couples seulement sont
  observés, mais **dans 70/70 trames** :
  `S16LE(61) = 23 × S16LE(63) + 1226`.
  Ils valent (−14736,−694), (−14713,−693), (−14690,−692).
  Cela suggère une représentation liée, une conversion ou un champ groupé,
  plutôt que deux mesures indépendantes démontrées. Ni température extérieure
  négative ni pression négative n'est validée. Un regroupement 32 bits LE/BE
  ou float32 ne fournit pas de correspondance physique étayée.
- 69/71 ont un écart brut de **13–21**, Pearson r=0,999619 sur les 70 trames ;
  69/73 r=0,997001, 69/75 r=0,991982. Ils peuvent partager une source, une
  conversion ou un environnement ; cela ne démontre ni indépendance ni grandeur
  aéraulique. Leur plage étroite est incompatible avec un simple débit cible
  passant de 0 à 230 m³/h. Le mot 73 /100 semble proche de 12 mais reste à
  12,81 en A0 lorsque l'IHM indique 10 Pa, et 12,26 en A1 pour 12 Pa.
- 37 et 39 sont corrélés r=0,999794 si l'on inclut l'arrêt, mais seulement
  **r=−0,035026 sur les 38 points actifs**. L'arrêt commun crée une corrélation
  trompeuse. R (289–296 pour 325,1–359,8 rpm) contredit aussi une identité
  directe ou un facteur de conversion fixe en consigne ventilateur.
- 77 reste dans 5004–5012, compatible numériquement avec plusieurs unités.
  Aucun voltmètre ou registre indépendant ne justifie « 5 V ».
  79 et 81 sont non monotones et faiblement corrélés (r=0,166139) ; leur
  regroupement ne suffit pas à identifier EEV, temps ON, horloge ou courant.
- Les constantes 0, 90 et 3 ne prouvent aucune réservation ni masque de bits.
  Aucun bit de dégivrage, protection ou défaut n'est identifié par une série
  indépendante d'états. Ne pas provoquer un défaut pour chercher une égalité.

## Registres documentés non exposés : pistes, sans modification Modbus

Les adresses suivantes viennent de **T, bus télécommande**, et ne sont pas
des registres lus pendant cette analyse. Elles constituent des références
supplémentaires si un enregistrement indépendant de ce bus existe un jour.
Par exemple `0x0098` désigne une consigne de zone dans M mais la vitesse air
dans T : **ne jamais recopier ces adresses dans la passerelle utilisateur**.

| Registre T décimal (hex) | Grandeur et échelle documentée | Validation USB visée |
|---|---|---|
| 7 (`0007`) ; 61 (`003D`) | Ventilateur cible /10 ; réel /10 rpm | Distinguer consigne réelle de 37 et confirmer 39 à plusieurs vitesses. |
| 8 (`0008`) ; 66 (`0042`) | Compresseur cible/réel /10 Hz | Confirmer 41/43 et le modulo à 83, pas une seconde source à 83. |
| 39 (`0027`) ; 42 (`002A`) | Extérieur /100 ; ThoR1 /100 °C | 45 et 67 sur AIR, 61 sur autre variante seulement si démontré. |
| 44 (`002C`) | Sortie compresseur /100 °C | Chercher le véritable champ ; 75 est contredit AIR. |
| 115–117 (`0073–0075`) | Th3, Th5, Th6 /100 °C | Distinguer 59/51/53 pendant une évolution naturelle. |
| 49 (`0031`) ; 91 (`005B`) ; 93 (`005D`) | Courant /100 A ; EEV1 impulsions ; niveau UE | Champs actuellement non identifiés. |
| 64 (`0040`) ; 152 (`0098`) ; 157 (`009D`) | Débit m³/h ; air /10 m/s ; pression Pa | Tester 37 et 69–74 avec une référence vraiment variable. |
| 51 (`0033`) ; 90 (`005A`) ; 131 (`0083`) | Protection ; défaut UE ; dégivrage (0 ON, 1 OFF selon T) | Ne pas confondre le 0 IHM, une chaîne « 00 » et le codage Modbus de dégivrage. |
| 72–73 (`0048–0049`) ; 150–151 (`0096–0097`) | Durées compresseur ON/OFF, 32 bits, secondes selon T | Établir unité, cumul/durée du cycle et frontières USB avant nomination. |
| 94–95 (`005E–005F`) | Deux angles de vanne | Éventuellement 29–36 ; aucun angle IHM local fourni. |
| 106 (`006A`), 111–113 (`006F–0071`) | Pression ECS /100 bar, ECS haut/bas/Th4 /100 °C | Réservé à validation AquaAIR équipée ; AIR ne peut établir les identités. |
| 190–194 (`00BE–00C2`) | Ambiances des zones /100 °C | Autres témoins possibles ; ne pas confondre avec température principale 120 de M. |
| 5029 (`13A5`) | Canaux actifs, bitfield communautaire | Bouches, sujet distinct ; 25 ne correspond pas au masque direct testé. |

La désurchauffe n'a pas d'adresse identifiée dans la table T consultée. Il n'y
a donc pas de registre indépendant inventé pour la valider. Les compteurs
cumulés supplémentaires et diagnostics filtre de T ne doivent pas être
confondus avec une mesure instantanée ou la durée du cycle affichée par l'IHM.

## Capteurs diagnostiques

| Proposition AIR en lecture seule | État de la proposition |
|---|---|
| `indoor_fan_speed`, 39 U16 LE /10 rpm | Renommé « Indoor Fan Speed » dans la configuration AIR personnelle ; l’entité garde le qualificatif sur AquaAIR. Pas de justification pour retirer ce qualificatif sur toutes les variantes. |
| `air_coil_th5_temperature`, 51 S16 LE /100 °C | Confirmé sur AIR ; diagnostic désactivé par défaut. |
| `air_coil_th6_temperature`, 53 S16 LE /100 °C | Confirmé sur AIR ; diagnostic désactivé par défaut. |
| `gas_line_th3_temperature`, 59 S16 LE /100 °C | Confirmé sur **AIR**, sans reprendre Th3 à 57 du mapping communautaire. |
| `outdoor_exchanger_thor1_temperature`, 67 S16 LE /100 °C | Confirmé sur AIR, sans déplacer le mapping AquaAIR existant. |

Pour ces propositions, conserver la date réelle d'observation USB et rendre
visible sa fraîcheur ; une nouvelle statistique HA n'est pas une nouvelle
mesure. Prévoir une indisponibilité adaptée aux sentinelles documentées par
champ, pas une règle universelle sur tous les mots. Aucune identité physique n’est attribuée à 37/55/61/63/69–82, 25 ou 83 ; au besoin, les conserver comme
valeurs brutes de recherche, sans unités ni usage dans une régulation.
Les capteurs existants extérieur/fréquences ne sont pas des nouveautés.

## Expériences complémentaires réellement utiles

1. **Une série passive IHM + USB horodatée**, sur arrêt puis au moins deux
   régimes naturels, en relevant chaque écran et son heure à la seconde.
   Priorité Th5/Th6/Th3/ThoR1, sortie compresseur, courant et EEV. Plusieurs
   rapports consécutifs par état, avec un intervalle assez long pour dépasser
   un cycle de publication de chaque source ; ne pas supposer que 20 s suffisent
   pour tous les registres. Pas de manipulation de consigne nécessaire.
2. **Ventilation : relever cible et réel séparément** lors de changements
   naturels, avec débit/vitesse air/pression cibles. L'identification de 37
   requiert une variation indépendante de la vitesse réelle ; un autre point
   à 290 rpm avec tous les paramètres identiques apportera peu. Même objectif
   pour 69–74, qui n'ont aujourd'hui aucune unité démontrée.
3. **Dépendances 61/63 et 69/71/73/75 :** comparer les incréments dans une série
   plus variée et, si déjà disponible, une référence indépendante ou une capture
   native de la télécommande. Ne pas multiplier artificiellement le nombre de
   sondes sur la seule base de mots différents.
4. **Durées et états :** relever l'unité affichée du temps ON/OFF et suivre un
   arrêt/démarrage naturel. Observer un dégivrage naturel si possible, avec le
   codage exact IHM. Les protections/défauts ne justifient pas d'essai provoqué.
5. **Pour une véritable corrélation Modbus technique**, obtenir ultérieurement
   un export Recorder brut ou un enregistrement déjà existant du bus approprié,
   avec intervalles de polling, unités et timestamps. Le MCP actuel ne peut
   restituer ces échantillons ; ajouter des capteurs à l'ancienne passerelle
   est hors périmètre de cette analyse et n'a pas été fait.
6. **AquaAIR équipée** pour identifier les canaux ECS et les sentinelles ;
   conserver le modèle et les versions avec les captures. Une série AIR
   supplémentaire ne peut pas valider une sonde ECS absente.

Pas besoin d'un nouvel essai spécifique à 83 : la relation modulo est déjà
établie, y compris par R au-delà de 51,1 Hz. Son intention interne reste inconnue
et demanderait du code PAC ou une documentation, pas une égalité supplémentaire.
La navigation/retour depuis 24 reste un sujet séparé ; cette analyse n'a émis
aucune commande pour obtenir des captures supplémentaires.

### Reproduction minimale des constats structurels

À exécuter hors équipement, avec Python standard, sur le fichier public P :

```python
import json
from pathlib import Path

frames = [bytes.fromhex(r['hex'])
          for r in map(json.loads, Path('docs/captures/frames.jsonl').read_text().splitlines())
          if r['page'] == '0x24']
morning = [bytes.fromhex(r['hex']) for r in map(json.loads, Path('docs/captures/report24-2026-11-27.jsonl').read_text().splitlines())]
assert len(frames) == 58 and len(morning) == 12
frames += morning
assert len(frames) == 70
assert all(len(b) == b[2] == 87 and b[:5] == bytes.fromhex('FA FD 57 FF 24')
           and b[85] == 0xFE and sum(b) % 256 == 0 for b in frames)
u16 = lambda b, o: int.from_bytes(b[o:o+2], 'little')
s16 = lambda b, o: int.from_bytes(b[o:o+2], 'little', signed=True)
assert all(b[83] == b[43] and b[84] == 0 for b in frames)
assert all(s16(b, 61) == 23 * s16(b, 63) + 1226 for b in frames)
assert all(s16(b, o) == -4000 for b in frames for o in (47, 49, 57, 65))
print('frequences >255:', sum(u16(b, 43) > 255 for b in frames))  # 30
```

La dernière trame du fichier du matin est A2 et ne doit pas être ajoutée une seconde fois. Les dépendances sont des faits du
corpus, pas une spécification de toutes les PAC Aldes.
