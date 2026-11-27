# Rapport 0x21 : inventaire des octets et analyse différentielle

Analyse du 27 novembre 2026 ; offsets zéro-indexés sur la trame complète, pas
sur la charge utile. Les constantes sont des **observations**, pas des octets
réservés. Aucun test actif n'a été effectué pour cette analyse.

## Corpus et méthode

- H : `captures/frames.jsonl`, 245 trames `FF FD 5A FF 21` de 90 octets,
  complètes et à checksum valide, du 26 novembre. Réassemblées et dédupliquées
  auparavant à partir des journaux ; les sources comportent des lacunes et des
  séquences séparées. La version publique `docs/captures/frames.jsonl` est le
  même corpus après anonymisation des dates et recalcul du checksum : ne pas
  l'ajouter une deuxième fois.
- W : `captures/writes-2026-11-27-original.log`, 56 entrées RAW RX complètes
  valides entre 23:53:10.590 et 00:11:10.593. Plusieurs entrées proches peuvent
  correspondre à un même rapport ; les fréquences sont des nombres d'entrées,
  pas de cycles physiques indépendants. Les trames rejetées, fragments et TX
  sont exclus. `docs/captures/writes-2026-11-27.json` est un extrait anonymisé
  de W, non un corpus supplémentaire ; ses paires invalides illustrent le risque
  de mélanger deux versions d'un buffer PAC.
- Les fixtures de commande, `write_readbacks.h` et les vecteurs de tests sont
  utiles pour vérifier offsets et masques, mais ne constituent pas de nouvelles
  observations indépendantes. Les images IHM et les validations matérielles
  sont utilisées uniquement avec leur contexte documenté, pas comme données
  synchronisées à la milliseconde. Les récents essais de navigation rapportés
  oralement ne possèdent pas ici de journal brut exploitable complet.

Pour chaque corpus, `n` compte les entrées et `Δ` les changements entre deux
entrées successives de ce corpus ; les trous et répétitions empêchent d'en
faire une fréquence temporelle ou un nombre exact d'événements PAC. Aucun Δ
n'est calculé à la jonction H/W. Les interprétations multi-octets sont LE sauf
mention contraire. Un `00` peut être une valeur, une sentinelle, un champ non
applicable ou une partie d'un mot plus large.

## Cartographie complète des 90 octets

| Offsets | Interprétation et niveau de preuve | Observations / limites |
|---|---|---|
| 0–1 | Confirmé : signature `FF FD` de ce format local | Ne pas généraliser à un autre 21 `FA FD` de forme inconnue. |
| 2 | Confirmé : longueur `5A` = 90 | Constante H/W. |
| 3 | Constant `FF`, rôle exact inconnu | Peut être un champ d'en-tête ; pas déclaré réservé. |
| 4 | Confirmé : type `21` | Constant par sélection du corpus. |
| 5–8 | Date départ vacances FAT LE32, mapping communautaire | Zéro en H et W sur cette installation ; écriture d'annulation séparément documentée. |
| 9–12 | Date retour vacances FAT LE32, mapping communautaire | Idem ; zéro lu ne démontre pas tous les états vacances. |
| 13–14 | Consigne K1 LE16 /100, confirmée localement | Valeurs et readback comparés lors d'écritures. Zéro est un état de zone, pas 0 °C ambiant. |
| 15–16 | Consigne K2 LE16 /100, confirmée localement | Idem. |
| 17–18 | Consigne K3 LE16 /100, confirmée localement | Idem. |
| 19–20 | Consigne K4 LE16 /100, mapping communautaire | Toujours zéro ici ; zone non installée selon l'utilisateur. |
| 21–22 | Consigne K5 LE16 /100, mapping communautaire | Toujours zéro ici ; non validée sur cette PAC. |
| 23–24 | Consigne K6 LE16 /100, mapping communautaire | Toujours zéro dans H/W ; l'essai ultérieur depuis 24 n'a pas de readback 21 confirmé. |
| 25–52 | Inconnus, individuellement constants à zéro en H/W | 28 octets examinés ; toute interprétation alignée ou non en 8/16/32 bits vaut zéro sur les deux corpus, sans preuve de réservation. |
| 53–54 | Température candidate K1, int16 LE /100 | Varie comme une température ; cohérence approximative avec capteur voisin rapportée, identité physique non établie pour toutes versions. |
| 55–56 | Température candidate K2, int16 LE /100 | Idem. |
| 57–58 | Température candidate K3, int16 LE /100 | Zéro parfois observé, valeur absente/démarrage possible ; identité et sentinelle à confirmer. |
| 59–60 | Température candidate K4, int16 LE /100 | Zéro en H/W ; canal inutilisé sur cette installation. |
| 61–62 | Température candidate K5, int16 LE /100 | Zéro en H/W ; attribution communautaire non vérifiée localement. |
| 63–64 | Température candidate K6, int16 LE /100 | Zéro en H/W ; attribution communautaire non vérifiée localement. |
| 65–72 | Inconnus, individuellement constants à zéro en H/W | Huit octets examinés. En uint8, mots LE16/LE32, signés ou bitfields : zéro observé, signification inconnue. |
| 73 | Jauge ECS uint8, confirmation IHM communautaire | Zéro en H/W ; installation AIR sans ECS, donc ne valide pas ici l'échelle. |
| 74 | Inconnu, constant zéro | Ne pas supposer qu'il prolonge la jauge. |
| 75–76 | Abaissement Éco actif fortement probable | `00 00` en Confort puis `C8 00` en Éco, avec retard d'un cycle ; LE16 /100 donne 0 et 2 °C. Échelle et sémantique exactes à qualifier avec une troisième valeur. |
| 77–80 | Horloge locale FAT LE32 | Décodage corroboré ; les captures publiques sont anonymisées. L'horloge n'est pas une preuve d'écriture USB. |
| 81 | Mode Air uint8, confirmé localement | H : 0 et 1 ; W : 0, 1 et 2. Le mode peut être changé hors USB. |
| 82 | Mode ECS uint8, mapping communautaire | Zéro sur cette PAC AIR ; pas de validation locale ECS. |
| 83 | Aiguillage de vanne hypothétique, constant `02` en H/W | Concorde avec Air sur la passerelle Modbus ; aucune transition sur la T.One AIR, mapping USB non confirmé. |
| 84–85 | Inconnus, constants `00` en H/W | Peuvent former un mot ou faire partie d'un champ plus large. |
| 86 | Inconnu : `09` en H, `0A` en W | Détails ci-dessous ; pas un masque de bouches démontré. |
| 87 | Inconnu, constant `00` en H/W | Ne pas confondre avec le checksum de la commande 10. |
| 88 | Confirmé : terminateur `FE` | Constant par validation. |
| 89 | Confirmé : checksum additif complément à deux | Dépend de tous les octets ; les changements ne sont pas un paramètre PAC. |

Dans H, les valeurs distinctes des consignes K1/K2/K3 en centièmes sont
respectivement `{0,1600,1800}`, `{0,1600,1700,1800,1900,2000}` et
`{0,1700,1800,1900,2000}`. Les températures candidates K1/K2/K3 varient
respectivement sur 14, 12 et 9 valeurs ; K3 vaut zéro 11 fois. Ces ensembles
ne décrivent pas les limites acceptées par la PAC. La granularité réelle des
sondes et la signification de `FFFF` ou `0000` doivent être validées par champ.

## Inventaire exhaustif des inconnus : valeurs et transitions

Les lignes à plage indiquent que **chaque octet de la plage** présente
individuellement la distribution indiquée ; aucune variation cachée n'est
regroupée. `valeur:n` indique le nombre d'entrées.

| Offset(s) | H : valeurs, n=245, Δ/244 | W : valeurs, n=56, Δ/55 | Corrélations permises |
|---|---|---|---|
| 3 | FF:245, 0/244 | FF:56, 0/55 | Aucune ; identique aux changements de réglages observés. |
| 25–52 | chaque octet 00:245, 0/244 | chaque octet 00:56, 0/55 | Aucune ; K1–K3 et le mode changent malgré ces constantes. |
| 65–72 | chaque octet 00:245, 0/244 | chaque octet 00:56, 0/55 | Idem ; PAC sans ECS. |
| 74 | 00:245, 0/244 | 00:56, 0/55 | Aucune. |
| 75 | 00:245, 0/244 | 00:37, C8:19, 2/55 | Voir détail ci-dessous. |
| 76 | 00:245, 0/244 | 00:56, 0/55 | La paire 75–76 donne 0/200 en LE16. |
| 83 | 02:245, 0/244 | 02:56, 0/55 | Ni mode Air ni consignes ne suffisent à expliquer cette constante. |
| 84–85 | chaque octet 00:245, 0/244 | chaque octet 00:56, 0/55 | Aucune. |
| 86 | 09:245, 0/244 | 0A:56, 0/55 | Association avec corpus/session ; nombreuses variables confondues. |
| 87 | 00:245, 0/244 | 00:56, 0/55 | Aucune. |

Pour les paires alignées complètement dans 25–52 et 65–72, uint16/int16 = 0 ;
les blocs LE32 entièrement inclus valent également 0. Pour 74–77, les mots
chevauchants et l'horloge rendent tout alignement hypothétique : 75–76 vaut
0 ou 200 en uint16/int16, tandis que les uint32 chevauchant l'horloge ne sont
pas interprétables indépendamment de celle-ci. Pour 83–86, le mot 83–84
vaut 2 ; 85–86 vaut 2304 en H et 2560 en W ; LE32 83–86 vaut `09000002`
en H et `0A000002` en W. Le signe, l'unité et les frontières restent inconnus.
`09 XOR 0A = 03` change deux bits ; ce n'est pas la preuve d'un compteur ni
d'un bit par bouche. Aucun `FF`, `FFFF` ou entier négatif n'apparaît dans ces
plages inconnues ; leur absence dans le corpus ne définit pas une sentinelle.

### Offsets 75–76 : abaissement Éco probable

Dans W, Air `1 → 2` est observé entre 00:03:10.598 et 00:03:30.685 alors que
75 reste `00`. Le premier `C8` suit à 00:03:50.599 ; entre les deux entrées
valides encadrant cette transition, seul 75 change hors horloge et checksum.
Air `2 → 0` est observé entre 00:09:30.619 et 00:09:50.603 alors que 75 reste
`C8`, puis 75 revient à `00` à 00:10:10.591. Un décalage d'environ un rapport
est compatible avec une mise à jour différée liée à Eco, mais aussi avec un
autre événement corrélé. `C8` apparaît dans 17 entrées Eco et 2 Off ; `00`
apparaît dans 31 Confort, 2 Eco et 4 Off. Ces comptes ne prouvent donc pas une
égalité avec le mode. Aucun contrôle indépendant de la fonction n'est fourni.

Une seconde expérience contrôlée par USB, rapportée par l'utilisateur, a donné :

| Heure | Mode Air 81 | 75–76 |
|---|---|---|
| 03:49:11 | `01` Confort | `00 00` |
| 03:49:31 | `02` Éco | `00 00` |
| 03:49:51 | `02` Éco | `C8 00` |
| 03:50:11 | `02` Éco | `C8 00` |
| 03:50:31 | `01` Confort | `C8 00` |
| 03:50:51 | `01` Confort | `00 00` |
| 03:51:11 | `01` Confort | `00 00` |

Les consignes sont restées inchangées. La lecture LE16 /100 suggère fortement
un abaissement actif de 0 °C en Confort et 2 °C en Éco, différé d'un cycle de
publication. Deux valeurs seulement ne démontrent ni l'échelle ni la sémantique
exacte. Dans les 14 captures locales de `0x22`, les offsets 39–40 contiennent
aussi `C8 00` : ce rapprochement numérique pourrait correspondre à un paramètre
Éco configuré, mais une valeur commune n'établit pas le lien. Une troisième
valeur et une comparaison différentielle sont nécessaires. La nouvelle
expérience est rapportée ; ses trames brutes ne sont pas dans le corpus H/W.

### Offset 86 : 09 puis 0A

H reste à `09` à travers 14 configurations consigne/modes distinctes, y compris
Air Off. W est déjà à `0A` au premier rapport disponible, avant la première
écriture USB de ce journal, et le reste durant les écritures K1/K2/K3 et les
changements de mode. Le passage exact et son déclencheur sont **absents** des
captures brutes disponibles. Le relevé matériel de bouches K1/K2 ouvertes dans
H contre K1/K3 plus tard ne fournit pas un échantillon différentiel synchronisé
sur les seules bouches ; `09` et `0A` ne démontrent pas un bitfield des zones.
Un état de session, une configuration, un compteur non universel ou un champ
composite restent possibles. Il ne faut ni publier cet octet comme état des
bouches ni l'écrire pour provoquer une navigation.

Dans un essai ultérieur rapporté, K1 est passée de 18 à 20 °C ; K1 et K2 se
sont ouvertes, K2 naturellement. Les champs inconnus de 21 ne changent pas
avec cette ouverture, et 86 reste `0A` avec zéro puis deux bouches ouvertes.
Un masque direct des bouches à cet offset est écarté pour ces configurations,
sans exclure une information codée autrement ou présente dans un autre rapport.

## Comparaison avec l'écriture 0x10

La commande capturée a 88 octets, `FD FA 58 FF 10`, et n'est pas un 21
recopié. Offsets 5–12 : dates vacances masquées à `FF` sauf annulation.
13–24 : seul le mot de consigne choisi change ; les cinq autres restent `FFFF`.
25–52 : `FF` dans le modèle de commande contre `00` observé en lecture.
53–72 : vingt octets `00` dans la commande, alors que 53–64 contiennent des
températures en lecture et 65–72 restent inconnus. 73–80 : `FF` dans le modèle,
dont les octets de l'horloge ; 81 et 82 sont les modes ciblables, sinon `FF` ;
83–85 : `FF`. Offset 86 : **terminateur `FE`**, et 87 : **checksum**, alors que
86 et 87 sont des données inconnues dans 21. Le masque et les vingt zéros sont
validés pour les scénarios de consignes/modes testés, pas pour tous les champs,
appareils ou états. Ils ne prouvent pas l'existence d'une écriture USB d'un
champ inconnu ni son absence d'effet.

## Rapprochements Modbus et pistes non thermiques

Les correspondances de K1–K3 et du mode Air sont appuyées par des valeurs et
changements observés, mais la table Modbus utilisateur de la passerelle
personnelle et la table de la télécommande TOUG ne sont pas interchangeables.
La TOUG documente notamment les registres d'état des canaux `5029`, défauts,
version, horloge `16–17`, devise `31015` et tarif `31013` dans son contexte.
Aucune série simultanée de ces registres avec 75 ou 86 n'est disponible ici :
il s'agit de candidats de corrélation, non de mappings. La jauge ECS ne peut
être identifiée sur une installation AIR sans ballon. Le tarif HP se reflète en
22 offsets 87–88 ; son changement depuis 20 a précédé 22 et non 21. Horloge,
devise, dates de vacances et programmes sont des pistes fonctionnelles, mais
aucun nouvel encodage d'écriture USB non thermique dans 10 n'est démontré.
L'horloge et les programmes peuvent affecter le fonctionnement ; les vacances
peuvent modifier la régulation. Écarter reset de compteurs et paramètres de
sécurité comme sondes de navigation.

## Expériences différentielles proposées

1. **Passive, priorité haute :** enregistrer simultanément RAW 21 et Modbus
   (mode Air, bitfield de canaux, bouches si exposées, compresseur, ventilateur,
   défauts) lors des cycles naturels et changements usuels ; conserver temps,
   âge et qualité. Pour 75, rechercher plusieurs transitions Eco/Confort/Off
   dans les deux sens et séparer le décalage éventuel. Un 75 identique sous
   deux modes, ou changeant sans changement de mode, réfuterait un codage direct.
2. **Passive, priorité haute :** comparer 86 et les états Modbus/physiques de
   toutes les bouches pendant leurs ouvertures et fermetures naturelles, dans
   une même session et sans modifier les consignes. Recueillir plusieurs
   combinaisons et transitions ; un octet inchangé malgré une transition de
   bouche exclut un masque direct de cette bouche dans ce contexte.
3. **Passive, priorité moyenne :** comparer les champs 25–52 et 65–76 avec les
   états et configurations d'une AquaAIR possédant ECS et zones supplémentaires,
   en demandant des trames 21 valides synchronisées aux relevés IHM. Deux
   appareils différents confondent version et équipement : une variation
   contrôlée sur un même appareil serait plus forte.
4. **Différentielle encadrée, priorité moyenne :** si une opération non thermique
   est déjà souhaitée par l'utilisateur, capturer simultanément la commande USB
   native officielle et les 21/22 avant/après, avec confirmation indépendante et
   restauration vérifiée. Comparer tarif, devise et horloge séparément. Ne pas
   inventer d'offset d'écriture depuis un offset de lecture. Une notification
   qui ne mène qu'à 22 n'établit pas un retour vers 21.
5. **Priorité exploratoire :** répéter l'essai utilisateur K1 ±0,5 depuis 24,
   avec surveillance indépendante et restauration manuelle explicite ; comparer
   livraison, retour 21 et readback. Cela modifie effectivement la régulation et
   ne constitue pas une solution non thermique. Ne pas en déduire la même
   réaction pour les paramètres non thermiques.

Sources : [Aldes Pilot, décodeur](https://github.com/kikisarem/aldes-pilot-community/blob/main/report21.py),
[TOUG, registres télécommande](https://github.com/djtef/toug/blob/main/doc/telecommande.md),
[passerelle Modbus utilisateur](https://github.com/guix77/esphome-aldes-tone),
[relevés locaux](captures/README.md) et [écritures locales](captures/writes-2026-11-27.md).
