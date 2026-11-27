# Captures T.One AIR — 26 novembre 2026

Matériel personnel AIR, trois zones, sans ECS. Offsets zéro-based sur la trame complète, en-tête compris.

`frames.jsonl` : trames RX complètes reconstituées à partir des lignes RAW RX +offset des logs fournis et de la capture 0x26 collée dans la conversation. Déduplication par horodatage et octets ; les noms des sources ont été retirés. Toutes vérifiées : longueur annoncée, marqueur FE avant checksum, somme des octets modulo 256 = 0. Ce n'est pas un journal exhaustif des transactions TX/RX. Les timestamps sont ceux des logs ESPHome, pas nécessairement ceux de l'IHM. Une sélection de trois photos IHM vérifiées visuellement est jointe dans `ihm/`, sans métadonnées.

## 0x26 — compteurs cumulés

Trame à 22:06:40.686, 175 octets. Bloc final offset 149, six uint32 LE : [0,119,3145,0,32130,849150]. Ordre selon mapping communautaire et rapprochement IHM : ECS, froid, chaud en kWh, puis ECS, froid, chaud en milli-euros. Chauffage 3145 kWh, 849.15 EUR; froid 119 kWh, 32.13 EUR; total 3264 kWh, 881.28 EUR. IHM vers 20:51 et 20:59 : 3145 kWh / 849 EUR; 119 kWh / 32 EUR; 3264 kWh / 881 EUR (affichage entier). Ne pas donner de période aux autres blocs sans preuve.

Navigation réelle : à 22:06:30.886 TX ACK25 FD FA 08 FF 45 25 FE 9A depuis 21, confirmé 22:06:40.660, RX26 valide 22:06:40.680. À 22:07:12.916 TX ACK26 FD FA 08 FF 46 26 FE 98 depuis 26, confirmé 22:07:20.664, RX21 valide 22:07:20.680. Consignes identiques 18/19/18. Boucle complète observée une fois depuis 21. Depuis 24, ACK25 -> 26 -> ACK26 -> 24 observé deux fois. Pas d'automatisation par défaut avant répétition de la boucle depuis 21.

## 0x24 — rapprochements IHM (AIR uniquement)

### 18:04–18:05, PAC à l'arrêt

Trame 18:05:12.630. IHM : K1/K2/K3 OFF, mode Air OFF, compresseur 0 Hz, courant 0 A, ventilateur UI 0 rpm, UE niveau 0, ThoA 11 °C, Th5 22 °C, Th6 23 °C, Th3 22 °C, ThoR1 11 °C, sortie compresseur 30 °C, EEV1 250 pulses, désurchauffe 0, débit cible 0 m³/h, pression statique cible 10 Pa.

### 20:52–20:53, chauffage

Trame 20:52:02.726. IHM : K1 ON, K2/K3 OFF, K1 18/17.8 °C, K2 18/18 °C, K3 0/15.5 °C. Compresseur cible 15 Hz, réel 34.7 Hz, ventilateur UI cible/réel 290 rpm, UE niveau 5, ThoA 8 °C, Th5 56 °C, Th6 56 °C, Th3 57 °C, ThoR1 6 °C, sortie compresseur 59 °C, EEV1 143 pulses, courant 4.1 A, protection 04, vitesse air cible 4 m/s, pression statique 12 Pa, débit cible 230 m³/h.

Les valeurs IHM sont relevées dans la même période, pas synchronisées à la milliseconde avec les trames. Le tableau suivant contient des rapprochements à vérifier contre les photos, pas une spécification constructeur.

| Offset | Type / échelle candidate | Arrêt | Chauffage | Correspondance |
|---|---|---:|---:|---|
| 25 | int16 LE / 1 | 0 | 3 | inconnu (0 puis 3; pas un masque de bouches validé) |
| 37 | int16 LE / 1 | 0 | 275 | inconnu, probablement lié ventilation |
| 39 | int16 LE / 10 | 0 | 290.1 | ventilateur UI réel rpm, probable |
| 41 | int16 LE / 10 | 0 | 15 | fréquence cible compresseur Hz, forte concordance |
| 43 | int16 LE / 10 | 0 | 35 | fréquence réelle compresseur Hz, forte concordance |
| 45 | int16 LE / 100 | 11 | 8.3 | ThoA °C |
| 51 | int16 LE / 100 | 22.18 | 56 | Th5 °C, confirmé sur AIR par la session de midi |
| 53 | int16 LE / 100 | 23.04 | 55.52 | Th6 °C, confirmé sur AIR par la session de midi |
| 59 | int16 LE / 100 | 22.49 | 56.84 | Th3 °C, confirmé sur AIR par la session de midi |
| 67 | int16 LE / 100 | 10.6 | 6.3 | ThoR1 °C, confirmé sur AIR par la session de midi |
| 75 | int16 LE / 100 | 31.62 | 30.18 | inconnu, ne pas nommer sortie compresseur sur AIR |

Les offsets 5,7,9 donnent les consignes des trois zones en uint16 LE /100. Ne pas transposer les offsets AquaAIR sans validation AIR. Les champs 47/49/57/65 valent notamment -40 dans ces trames; traiter les sentinelles selon le champ, ne pas en déduire une température exploitable. L'état individuel des bouches reste inconnu; aucune entité hvac_action ne doit en être dérivée.

### 20:59–21:01, deux bouches ouvertes (IHM uniquement)

K1 et K2 ON, K3 OFF; consignes 18/19/0. Compresseur cible 33.3 Hz et réel 34.7 Hz, ventilateur UI cible 325 et réel 324 rpm. Pas de trame 24 simultanée identifiée : ne pas associer arbitrairement ce relevé à une autre capture.

## Autres rapports

Les trames 20, 22, 23, 24 et 25 présentes dans les logs sont incluses; le mapping 22/23 doit être rapproché de la documentation communautaire et des fixtures du dépôt. Pas de décodeur spéculatif pour les historiques 25, 27, 28. Les trames 27/28 ne sont pas incluses. La collecte automatique de 24 reste interdite en attendant un retour fiable à 21. Les écritures restent désactivées.

Nombre de captures distinctes par page (horodatage + octets) : {'0x20': 11, '0x21': 245, '0x22': 14, '0x23': 12, '0x24': 58, '0x25': 1, '0x26': 1, '0x4A': 19}

## Anonymisation

Les trames 0x20 ont les octets 13–19 remplacés par zéro par précaution : leur
signification exacte n'est pas établie. Dans 0x21, les dates de vacances aux
offsets 5–12 et l'horloge aux offsets 77–80 sont mises à zéro. Le checksum de
chaque trame a été recalculé ; les offsets et longueurs restent inchangés.
Les noms de fichiers source ont été retirés ; les heures des trames sont conservées
pour permettre leur rapprochement avec les photos et chronologies. Ces captures
ne permettent pas d'exclure un identifiant dans des champs encore inconnus.
Les originaux sont conservés localement dans `captures/`, exclu de Git.

## Session IHM de midi, 27 novembre

`report24-ihm-2026-11-27.jsonl` contient 27 trames 0x24 complètes, vérifiées en longueur et checksum, extraites du journal fourni. Seuls les rapports 0x24 sont reproduits : aucun nom, chemin local, adresse réseau, secret ou identifiant connu. Les rapports 0x20 et 0x21 contenant des champs potentiellement sensibles sont exclus. Les heures sont celles des logs, parfois retardés ou groupés ; les champs inconnus peuvent néanmoins contenir des données non identifiées. Voir le [rapprochement IHM](../report24-reverse-engineering.md#validation-ihm-complémentaire--27-novembre-midi).
