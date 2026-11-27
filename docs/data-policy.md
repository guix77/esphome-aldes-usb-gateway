# Conservation, disponibilité et persistance des entités

## Trois mécanismes distincts

1. **État courant Home Assistant** : une valeur conservée en RAM dans ESPHome
   peut rester publiée entre deux acquisitions. Elle n'est pas nécessairement
   une mesure instantanée. Une déconnexion de l'API rend les entités indisponibles
   dans Home Assistant, indépendamment de la présence de valeurs dans la passerelle.
2. **Recorder** : Home Assistant conserve l'historique selon sa propre
   configuration. Le composant ne supprime aucun historique et ne modifie aucune
   exclusion Recorder. `unknown` ou `unavailable` signale une interruption de
   mesure sans effacer les observations précédentes.
3. **NVS ESP32** : restauration locale après redémarrage, réservée à un besoin
   fonctionnel documenté. Conserver une valeur dans HA ne nécessite pas de la
   copier dans la flash ESP32.

Les données sans NVS sont conservées entre rapports et pendant une perte de
communication PAC tant que l'ESP32 fonctionne. Après redémarrage ESP32, elles
attendent une nouvelle acquisition ; Recorder reste le lieu de l'historique.
Elles ne sont pas restaurées artificiellement depuis HA.

## Inventaire exhaustif du composant

Les clés indiquées sont les clés YAML ; K1–K6 et A–D développent les entités
répétées. Une entité facultative n'existe que si elle est configurée.

| Entités | Source | Nature | Conservation HA / invalidation | NVS et justification |
|---|---|---|---|---|
| `zones[K1–K6].climate` : consigne, mode et température courants | 0x21 ; température externe facultative | État dynamique, avec consigne configurée | Valeurs actuelles uniquement avec 0x21 actif et frais ≤60 s ; invalidation explicite sur perte de confiance/communication. Projection optimiste limitée à une transaction ; relecture réelle ensuite. | Seule la dernière consigne non nulle observée et confirmée est mémorisée, sur changement, pour réactiver une zone OFF. Aucune restauration automatique du mode ou de la température mesurée. |
| `zones[K1–K6].temperature` | 0x21 | Mesure instantanée | NaN lorsque 0x21 n'est plus actif/frais ou sonde invalide ; nouvelle réception rétablit la mesure. | Aucune. |
| `zones[K1–K6].temperature_sensor` | Capteur ESPHome externe référencé | Entrée externe, non créée par le composant | La source conserve ses propres règles ; elle ne rend pas les commandes PAC disponibles. | Aucune copie par aldes_usb. |
| `air_mode` | 0x21 | État dynamique / sélection courante | État manquant lorsque 0x21 indisponible ; aucune ancienne sélection présentée comme actuelle. | Aucune. |
| `ecs_mode` AquaAIR | 0x21 | État dynamique / sélection courante | Même règle que `air_mode`. | Aucune. |
| `ecs_level` AquaAIR | 0x21 | Mesure/état dynamique ECS | NaN si 0x21 indisponible ou jauge invalide. | Aucune. |
| `active_temperature_setback` | 0x21 | État dynamique effectif | NaN si 0x21 indisponible. Ce n'est pas une configuration indépendante du mode. | Aucune. |
| `valve_routing` | 0x21, interprétation expérimentale | État dynamique textuel | État manquant si 0x21 indisponible ; valeur inconnue numérique explicitement nommée. | Aucune. |
| `pac_clock` | 0x21 | État dynamique temporel | État manquant si 0x21 indisponible ou date invalide. | Aucune. |
| `vacation_departure`, `vacation_return` | 0x21 | Paramètres durables | Dernières dates valides conservées lorsque la page change ; une date nulle/invalide reçue dans un nouveau 0x21 les invalide. | Aucune : la PAC conserve ces réglages ; aucune commande ne nécessite une restauration locale. |
| `secondary.top_version`, `bottom_version` | 0x20 | Informations système stables | Dernière observation conservée, sans expiration liée à l'activité du rapport. | Aucune : pas de fonction nécessitant leur restauration au démarrage. |
| `secondary.heating_minimum`, `heating_maximum`, `cooling_minimum`, `cooling_maximum` | 0x22 | Paramètres durables observés | Dernier ensemble valide conservé ; un ensemble incohérent est ignoré. | Cache de limites partagé décrit ci-dessous ; ces entités brutes ne sont pas remplies avec des secours. |
| `effective_heating_min`, `effective_heating_max`, `effective_cooling_min`, `effective_cooling_max`, `temperature_limits_source` | Résolution locale : 0x22 → cache lié → YAML → valeurs Aldes | Paramètres utilisés et provenance | Toujours disponibles localement ; changements selon priorité, pas selon expiration arbitraire de 24 h. Sources : `report_22`, `persistent`, `yaml`, `builtin`. | Seules les limites PAC valides ont un cache ; les valeurs YAML/intégrées ne sont pas copiées en flash. |
| `secondary.peak_energy_tariff`, `off_peak_energy_tariff` | 0x22 | Paramètres durables | Dernière valeur conservée entre acquisitions, sans expiration. | Aucune : PAC et Recorder suffisent ; aucune écriture tarif USB n'est implémentée. |
| `secondary.program_a`…`program_d` et `program_a_schedule`…`program_d_schedule` | 0x23 | Paramètres durables, bruts et formatés | Dernière programmation conservée entre acquisitions. | Aucune : la PAC conserve les programmes ; lecture seule. |
| `secondary.outside_temperature` | 0x24 AIR/AquaAIR | Mesure instantanée | NaN **dès réception d'une autre page**, à la sortie explicite de surveillance, perte de communication/confiance, arrêt USB ou absence de 0x24 valide >60 s. Nouvelle réception valide rétablit la valeur. | Jamais. |
| `secondary.compressor_target_frequency`, `compressor_frequency` AIR | 0x24 | Mesures instantanées | Même règle immédiate 0x24. | Jamais. |
| `secondary.indoor_fan_speed` | 0x24 | Mesure instantanée | Même règle immédiate 0x24 ; zéro est une mesure valide. | Jamais. |
| `secondary.air_coil_th5_temperature`, `air_coil_th6_temperature`, `gas_line_th3_temperature`, `outdoor_exchanger_thor1_temperature` AIR | 0x24 | Mesures instantanées | Même règle immédiate 0x24 ; sentinelle −40 °C invalidée. | Jamais. |
| `secondary.unknown_sensor_55_56` AIR | 0x24 | Mesure instantanée inconnue, /100 provisoire sans unité | Même règle immédiate 0x24 ; aucune sentinelle physique inventée. | Jamais. |
| `secondary.dhw_top_temperature`, `dhw_bottom_temperature`, `gas_temperature`, `outside_exchanger_temperature`, `compressor_outlet_temperature` AquaAIR | 0x24, mappings communautaires | Mesures instantanées | Même règle immédiate 0x24 et sentinelles ; cette politique ne valide pas les mappings sur matériel AquaAIR. | Jamais. |
| `secondary.dhw_energy`, `cooling_energy`, `heating_energy`, `total_energy` | 0x26 | Compteurs cumulatifs | Dernier relevé conservé entre acquisitions et pendant une perte PAC ; pas d'expiration de 24 h. Âge du relevé disponible. | Aucune : la PAC conserve les compteurs, HA l'historique ; éviter une copie flash périodique. |
| `secondary.dhw_cost`, `cooling_cost`, `heating_cost`, `total_cost` | 0x26 | Coûts cumulés estimés par la PAC | Même conservation que l'énergie. Ils peuvent être recalculés après changement des tarifs : pas une facture historique. | Aucune, mêmes raisons. |
| `last_message` | Contrôleur local | Dernier événement textuel | Conserver jusqu'au prochain événement pertinent ; le retour normal remplace un ancien message de suspension. Ce n'est pas une mesure de disponibilité. | Aucune. |
| `diagnostics.status`, `active_page`, `last_command` | Contrôleur / session | États dynamiques | Recalculés selon connexion, page, transaction et aptitudes actuelles. | Aucune restauration de ces états publiés. Le journal transactionnel est distinct. |
| `diagnostics.usb_mounted`, `data_available`, `command_pending`, `report21_fresh`, `writes_available` | USB / session | États dynamiques binaires | Calculs courants ; disponibilité PAC ≤100 s sur 0x20, ≤60 s ailleurs ; écritures toujours conditionnées par 0x21 et sérialisation. | Aucune. |
| `diagnostics.report_age`, `last_report_age`, `report24_age`, `report26_age` | Horloge monotone et dernières réceptions | Diagnostics dynamiques d'âge | Progressent avec le temps ; NaN avant toute observation. Les âges 24/26 distinguent mesure périmée et relevé cumulatif conservé. | Aucune. |
| `diagnostics.rx_packets`, `valid_frames`, `invalid_frames`, `frame_errors`, `recognized_interruptions`, `usb_errors`, `queue_overflows` | Transport / framer | Compteurs de diagnostic de session | Compteurs courants ; remise à zéro selon démarrage/transport, sans historique local. | Aucune. |
| `diagnostics.get_line_coding`, `set_line_coding`, `set_control_line_state`, `send_break`, `device_descriptors`, `configuration_descriptors`, `string_descriptors`, `trace_drops`, `bus_resets` | Instrumentation USB | Compteurs de diagnostic de session | Même politique ; aucune ancienne valeur restaurée au démarrage. | Aucune. |
| `diagnostics.recovery_attempts` | Contrôleur de récupération | Compteur de sécurité | État actuel du budget ; ne représente pas un cumul de consommation. | Budget de sécurité persistant préexistant pour empêcher le redémarrage de renouveler les tentatives. |
| `refresh_system_information`, `refresh_tariffs_and_limits`, `refresh_weekly_schedules`, `start_technical_monitoring`, `resume_normal_operation` | Actions utilisateur | Boutons sans état métier | Pas de valeur PAC à conserver ; demande consommée une fois, progression dans `last_message`. Classés Diagnostic et activés par défaut au registre HA. | Aucune demande persistée ; seul un retour K1 engagé possède son journal de sécurité. |
| `clear_vacation` | Action utilisateur | Boutons sans état métier | Exécution explicite, résultat observé. | Pas de rejeu ; budgets de sécurité USB préexistants conservés. |
| `ack_20`…`ack_28`, `pong_13`, `experimental_k1_plus`, `experimental_k1_minus`, `reconnect_usb`, `reset_usb` | Outils développeur | Boutons sans état métier | Sérialisation et gardes USB ; écritures K1 autorisées, fraîches et bornées selon le mode. Aucune requête restaurée automatiquement. | Aucune persistance des demandes expérimentales. |

Les entités standard définies dans le YAML, par exemple le bouton `restart`
ESPHome et la source horaire Home Assistant, ne sont pas créées par aldes_usb et
conservent les règles de leurs composants. Aucun capteur de position de bouche,
`hvac_action` ou durée compresseur n'est inventé.

## NVS : besoins fonctionnels et limites

- **Limites PAC** : validation des consignes immédiatement après redémarrage,
  sans exiger une excursion 0x22. Stockage uniquement sur changement confirmé
  dans un rapport valide et cohérent, avec `pac_identity` explicite (1–63
  caractères) et modèle. Une identité différente ou un autre modèle ignore le
  cache. Sans identité, aucune réutilisation persistante ; YAML et valeurs
  officielles fournissent les secours. L'identité est une liaison déclarée par
  l'installateur, pas un numéro de série PAC automatiquement vérifié : la changer
  lors d'un remplacement. Une autre PAC déclarée sous la même identité reste
  indiscernable avec les champs actuellement identifiés.
- **Consignes non nulles des zones** : mémoire existante nécessaire à la remise
  en marche individuelle après OFF. Une valeur nulle ou une température mesurée
  n'écrase pas ce souvenir. Écriture uniquement sur changement observé.
- **Journal de retour K1** : valeur initiale, valeur temporaire, mode et phase,
  commis avant transmission. Permet une réconciliation après interruption, sans
  rejeu aveugle. Une réserve identique déjà commise n'est pas réécrite lors d'un
  simple report de soumission pour traiter des événements USB.
- **Budgets de récupération et redémarrage USB** : sécurité préexistante,
  conservée pour empêcher les boucles après reboot.

Aucun cache NVS n'est ajouté pour versions, tarifs, programmes, dates de vacances,
énergies, coûts, diagnostics ou mesures 0x24. Une absence de ces valeurs après
reboot exige seulement une nouvelle lecture ; elle ne bloque pas les commandes.
Une nouvelle persistance reste possible si une fonctionnalité future la justifie.

## API native et Home Assistant

Vérification dans ESPHome installé **2026.11.0**, `api_connection.cpp` : les
réponses numériques transmettent `state` et `missing_state = !has_state()`.
`ObservedSensor::invalidate()` positionne NaN, retire `has_state`, notifie les
callbacks et le ControllerRegistry. Une nouvelle observation rétablit l'état.
Les capteurs textuels et sélecteurs utilisent également leur état manquant ;
les climates retirent leur état et publient des températures NaN.

L'[intégration officielle Home Assistant](https://github.com/home-assistant/core/blob/dev/homeassistant/components/esphome/sensor.py)
retourne une valeur absente si `missing_state` ou si le nombre n'est pas fini :
l'état devient **unknown**, sans garantir le libellé « unavailable ». Une perte
API rend les entités **unavailable**. Les deux signalent l'absence d'une mesure
actuelle. Recorder reste inchangé.

Les tests natifs vérifient NaN, `has_state`, conservation, rétablissement,
cache lié à l'installation et écritures flash sur changement. La vérification
bout en bout dans HA après flash reste à réaliser : sortie de 0x24, silence
>60 s, déconnexion PAC, nouvelle réception et reconnexion API ; contrôler états,
graphes historiques, entités ECS et paramètres conservés. La lecture des sources
API ne remplace pas cette qualification matérielle.

Les [outils développeur et la migration des noms](development.md) détaillent la séparation entre diagnostics utilisateur et primitives Debug, ainsi que les deux options requises pour les captures USB/trames détaillées.

## Classement Home Assistant

Les thermostats, températures de zone, modes, ECS, vacances, énergie et
programmations formatées sont des entités principales. Les cinq actions de
lecture et de surveillance sont des boutons `diagnostic`, activés par défaut.
Les informations de limites, état USB/protocole, versions, sondes techniques,
coûts et outils Debug restent des diagnostics. Les entités facultatives gardent
leurs options de visibilité existantes : une catégorie ne garantit pas une
mesure disponible lorsque le rapport correspondant n'est pas actif.

Home Assistant conserve l'état d'activation des entités déjà enregistrées : une
nouvelle valeur par défaut ne réactive pas nécessairement une entrée existante.
Vérifier l'intégration et la présence des cinq boutons après installation du
firmware avant toute intervention ciblée dans le registre ; ne pas supprimer
les entrées pour résoudre une indisponibilité transitoire.


## Activation initiale des résultats d'acquisition

Lorsqu'elles sont configurées, les versions TOP/BOT (0x20), limites et tarifs
(0x22), programmations formatées (0x23), et les quatre sondes AIR confirmées
(0x24) sont activées par défaut. Le ventilateur intérieur est activé par défaut
sur AIR, validé sur l'installation de référence ; son attribution AquaAIR reste
incertaine et il reste désactivé par défaut sur ce modèle. Les températures
extérieures et énergies l'étaient déjà. Les coûts chauffage, climatisation et total sont également activés sur AIR ;
ils restent des estimations susceptibles d’être recalculées, pas une facture.
Les champs inconnus, sondes AquaAIR non validées ici, fréquences et coûts
AquaAIR restent facultatifs et désactivés par défaut.
Les compteurs internes ne sont pas activés par ce changement. La politique des
outils Debug reste celle définie par `developer_mode`, sans nouveau changement.

Une valeur YAML explicite `disabled_by_default` reste prioritaire. Ces valeurs
ne créent aucune entité non configurée et ne modifient ni les états HA existants,
ni les règles d'invalidation ou de persistance décrites ci-dessus. Home Assistant
conserve l'état d'activation déjà enregistré : vérifier les entités existantes
après la prochaine installation. Les mesures 0x24 ne sont disponibles que
pendant une réception valide de ce rapport.
