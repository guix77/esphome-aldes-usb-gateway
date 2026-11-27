# Rapport 0x20 : inventaire des octets et analyse différentielle

Analyse du 27 novembre 2026. Les offsets sont comptés depuis zéro dans la trame
complète. L'objectif est de documenter les observations, pas de définir un
format constructeur. Les constantes ne sont pas considérées comme réservées.

## Corpus et limites

- **L — captures locales originales** : 11 rapports `0x20` complets de 41
  octets, reconstitués à partir de journaux du 26 novembre 2026 et conservés
  dans `captures/frames.jsonl` (fichier local non publié). Tous ont la signature
  attendue et une somme valide ; leurs octets sont identiques. Les timestamps
  vont de 17:06:22.873 à 21:28:22.731. Certains extraits proviennent de sources
  recoupées et deux timestamps sont séparés de 2 ms : ce ne sont pas 11
  installations ni nécessairement 11 événements physiques indépendants.
- **P — copie publique** : les 11 entrées de `docs/captures/frames.jsonl` et
  la fixture `tests/fixtures/secondary_captures.h` reproduisent L après
  anonymisation des offsets 13–19 et recalcul du checksum. Elles ne constituent
  pas des observations supplémentaires ; leurs zéros à ces offsets ne sont
  pas des données PAC. Les sommes originales ne sont pas reproduites ici.
- Le journal local `captures/writes-2026-11-27-original.log` ne contient pas de
  rapport 20 complet valide dans ses blocs RAW RX reconstitués. D'autres essais
  de navigation ont été rapportés, mais leurs trames brutes complètes ne sont
  pas disponibles dans ce corpus. Les tests synthétiques et les trames RX 21/22
  ne sont pas comptés comme rapports 20 indépendants.
- **C — référence communautaire** : [HACF, message 583](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/583)
  rapporte une version Reg. TOP `0x8125` aux offsets 5–6 et une version Reg. BOT
  aux offsets 9–10 ; le même fil rapporte l'affichage TOP 8125 / BOT 03 dans un
  relevé IHM. La trame complète de cet exemple n'est pas disponible dans les
  sources examinées : on ne peut comparer que les champs et déclarations
  rapportés, pas tous ses octets ni son checksum. Il s'agit de références
  communautaires, non de captures brutes indépendamment réanalysées ici.

Les octets 13–19 sont masqués dans ce document, ainsi que le checksum original
qui pourrait révéler indirectement leur somme. Leur caractère identifiant n'est
pas démontré ; ils sont traités comme sensibles par précaution. D'autres champs
inconnus peuvent également contenir des informations sensibles. Les données
publiques ont un checksum recalculé et ne permettent pas d'exclure un identifiant
à ces offsets. Ne pas comparer un checksum anonymisé à l'original comme une
variation PAC. Les valeurs d'identifiant IHM et les octets masqués ne sont pas
reproduits ici.

## Cartographie complète des 41 octets

Toutes les valeurs et fréquences numériques de ce tableau se rapportent au seul
corpus L : chaque valeur non masquée est présente dans **11/11** trames et aucun
changement n'est observé entre les 10 paires successives. Cette absence de
variation n'identifie aucune fonction. `LE16` signifie entier 16 bits little
endian, sans préjuger des frontières réelles.

| Offset(s) | Valeur(s) L | Niveau de preuve et interprétations |
|---|---|---|
| 0 | `FA` | Confirmé dans L : premier octet de signature RX. |
| 1 | `FD` | Confirmé dans L : second octet de signature RX. |
| 2 | `29` | Confirmé dans L : longueur 41 octets, trame complète incluse. |
| 3 | `FF` | En-tête constant ; rôle précis inconnu, pas prouvé réservé. |
| 4 | `20` | Confirmé dans L : type du rapport. |
| 5 | `34` | Avec 6, LE16 `0x8134` = 33076 : égalité exacte avec le registre Modbus utilisateur `0x0001` rapportée sur cette installation. |
| 6 | `81` | Second octet du mot 5–6. La communauté rapporte un Reg. TOP à cet emplacement ; l'égalité locale corrobore l'association, pas son extension à toutes les variantes. |
| 7 | `08` | Inconnu ; avec 8, LE16 = 8. Version ou sous-version supplémentaire possible, sans preuve. Peut aussi appartenir à un champ plus large ou à un bitfield. |
| 8 | `00` | Inconnu ; second octet possible du mot 7–8. |
| 9 | `03` | Inconnu localement ; avec 10, LE16 = 3, actuellement exposé comme Bottom Version. L'attribution Reg. BOT est rapportée par la communauté, mais aucune comparaison locale indépendante de l'IHM BOT n'est fournie. |
| 10 | `00` | Second octet possible du mot 9–10. |
| 11 | `02` | Inconnu ; avec 12, LE16 = 2. Autre version/sous-version possible, sans preuve. |
| 12 | `00` | Inconnu ; second octet possible du mot 11–12. |
| 13 | masqué | Inconnu, constant dans L ; potentiellement identifiant. |
| 14 | masqué | Inconnu, constant dans L ; potentiellement identifiant. |
| 15 | masqué | Inconnu, constant dans L ; potentiellement identifiant. |
| 16 | masqué | Inconnu, constant dans L ; potentiellement identifiant. |
| 17 | masqué | Inconnu, constant dans L ; potentiellement identifiant. |
| 18 | masqué | Inconnu, constant dans L ; potentiellement identifiant. |
| 19 | masqué | Inconnu, constant dans L ; potentiellement identifiant. |
| 20 | `00` | Inconnu ; frontière de champ non établie. |
| 21 | `25` | Inconnu ; uint8 = 37, ou partie d'un mot. Aucune unité ni sémantique établie. |
| 22 | `00` | Inconnu. |
| 23 | `00` | Inconnu. |
| 24 | `00` | Inconnu. |
| 25 | `01` | Inconnu ; booléen, enum, bitfield ou octet d'un mot sont possibles. |
| 26 | `03` | Avec 27, LE16 = 3, égal au nombre de zones installées rapporté par l'utilisateur. Candidat uniquement : même valeur qu'au mot 9–10 et qu'à l'octet 26 ; une seule configuration ne montre pas lequel, s'il y en a un, code les zones. |
| 27 | `00` | Inconnu ; second octet possible du mot 26–27. |
| 28 | `02` | Inconnu ; avec 29, LE16 = 2 ; peut aussi être un enum ou un bitfield. |
| 29 | `00` | Inconnu ; second octet possible du mot 28–29. |
| 30 | `02` | Inconnu ; avec 31, LE16 = 514 ou deux octets distincts de valeur 2. |
| 31 | `02` | Inconnu ; frontière et signification indépendantes non établies. |
| 32 | `00` | Inconnu, constant dans L. |
| 33 | `00` | Inconnu, constant dans L. |
| 34 | `00` | Inconnu, constant dans L. |
| 35 | `00` | Inconnu, constant dans L. |
| 36 | `00` | Inconnu, constant dans L. |
| 37 | `00` | Inconnu, constant dans L. |
| 38 | `34` | Inconnu ; même valeur que l'octet 5 dans L, sans démonstration d'un lien. |
| 39 | `FE` | Terminateur observé, vérifié sur les trames valides du corpus. |
| 40 | masqué | Checksum additif complément à deux : somme de tous les octets modulo 256 = 0. Sa valeur originale n'est pas publiée pour protéger les octets masqués ; elle ne doit pas être traitée comme un champ PAC autonome. |

Des regroupements différents restent possibles : par exemple, 5–8 vaut
`0x00088134` si interprété comme LE32 ; il pourrait aussi s'agir de deux LE16 ou
d'autres champs. 9–12 donne `0x00020003` comme LE32 ; 25–28 donne `0x02000301`
comme LE32. Ces découpages arithmétiques ne prouvent ni largeur ni sens. Un
uint8 peut aussi représenter un enum ou un bitfield ; les zéros peuvent être
des valeurs, sentinelles, champs absents ou octets d'un champ plus large. En
l'absence de variation, les hypothèses signé/non signé ne peuvent pas être
tranchées. Pour 5–6, un décodage signé donnerait une valeur négative sans
correspondance démontrée ; l'égalité établie est la lecture **non signée**.

## Comparaison IHM et Modbus

L'utilisateur rapporte pour cette PAC une version logiciel Modbus `0x0001`
de 33076, soit `0x8134`, exactement égale à LE16(20[5–6]). L'ancienne
[passerelle Modbus](https://github.com/guix77/esphome-aldes-tone) définit ce
registre comme `Version logiciel` en U16 ; [TOUG](https://github.com/djtef/toug/blob/main/doc/telecommande.md)
nomme son registre de télécommande 1 « version du registre TOP ». L'accord
numérique local et l'attribution communautaire soutiennent fortement le champ
TOP. Les interfaces de télécommande et utilisateur ne sont pas nécessairement
interchangeables ; ni l'encodage d'affichage IHM ni un statut stable à travers
tous les firmwares n'en découlent automatiquement.

L'utilisateur rapporte aussi un identifiant IHM 32 bits issu de ses registres
Modbus `0x000E–0x000F`. Une recherche locale sur les **38 fenêtres contiguës de
quatre octets** de chaque trame originale, en comparant les formes little endian,
big endian et leurs inversions de mots, ne trouve aucune égalité directe. Cela
couvre également les fenêtres chevauchant la zone masquée. Ce résultat exclut
ces représentations contiguës pour la valeur rapportée et les captures L, pas
un identifiant transformé, tronqué, non contigu, différent ou absent du rapport.
Les octets sensibles et l'identifiant ne sont pas publiés ici. Un identifiant
IHM n'est pas automatiquement un identifiant matériel ni un numéro de série.

TOUG documente aussi un nombre de canaux réglés au registre télécommande 30026
(`0x754A`), avec une transformation indiquée dans sa table. La valeur 3 de
26–27 coïncide avec les trois zones de l'installation de référence ; elle ne
prouve ni que le champ est un nombre, ni son unité, ni une égalité avec ce
registre. La table TOUG signale une transformation : vérifier précisément le
brut et sa convention sur chaque appareil avant une comparaison, et distinguer
zones configurées, thermostats radio et bouches physiques.

## Variantes, version et capacités

La version TOP `0x8134` de L diffère du `0x8125` rapporté dans la source
communautaire ; cela démontre une différence entre **valeurs rapportées**, pas
qu'un autre octet du rapport varie avec la version ni quelle révision logicielle
ou matérielle la cause. La valeur `03` rapportée pour le BOT communautaire est
compatible numériquement avec LE16(9–10) = 3 dans L, sans permettre de prouver
un mapping universel. Les relevés communautaires de versions IHM et de firmware
ne sont pas nécessairement des captures synchronisées avec une trame 20 : ne
pas les associer à une trame précise sans preuve.

Dans L, `08` en 7–8 et `02` en 11–12 pourraient être des versions secondaires,
mais des enums, options et champs composites restent possibles. Plusieurs octets
égaux à 2 ou 3 rendent une coïncidence de valeur particulièrement peu
probante. Il n'existe pas de comparaison brute AIR/AquaAIR ou de changement de
version sur le même équipement dans le corpus analysé. **Aucun octet n'identifie
encore de façon fiable le modèle, la présence d'ECS, la réversibilité, le nombre
de zones ou les capacités matérielles.** Ne pas s'appuyer sur ces champs pour
configurer automatiquement le composant.

## Expériences différentielles prioritaires

1. **Versions, passif :** sur plusieurs AIR et AquaAIR, rapprocher les octets
   5–12 des versions TOP/BOT et IHM affichées, des registres Modbus disponibles
   et des références firmware. Une version différente avec un champ inchangé
   réfute une égalité directe dans ce contexte. Noter si les valeurs sont
   affichées en hexadécimal, en décimal ou sous forme de version.
2. **Zones et capacités, passif :** comparer plusieurs installations documentées
   ayant 1/2/3/4+ thermostats et bouches, avec/sans ECS et options ; comparer
   les octets 25–31, et pas uniquement 26–27. À nombre de zones identique,
   rechercher des modèles différents et, à modèle identique, des nombres de
   zones différents. Le registre TOUG 30026 n'est qu'un témoin indépendant
   éventuel, avec son échelle et son interface précisées.
3. **Démarrage :** si un démarrage est déjà prévu par le propriétaire, observer
   passivement les premiers 20 jusqu'aux versions stabilisées, sans provoquer
   de coupure pour la seule recherche. La communauté rapporte des octets `FF`
   initiaux ; documenter offsets, délai et conditions plutôt que généraliser
   cette sentinelle à tous les champs ou versions.
4. **Identifiants, analyse privée :** comparer hors publication les versions
   possibles et valeurs IHM avec les fenêtres brutes, les formats, inversions
   et éventuelles transformations. Partager les résultats d'égalité et les
   offsets uniquement lorsqu'ils ne révèlent pas l'identifiant ; ne pas coller
   les trames originales non anonymisées ni leur checksum d'origine.
5. **Même équipement avant/après modification légitime ou mise à jour prévue :**
   conserver versions et captures datées pour isoler les changements. Ne pas
   modifier la configuration ni installer un firmware pour la seule hypothèse.

Voir aussi [la validation communautaire](community-validation.md) pour les
captures attendues et leur anonymisation, [les captures locales publiques](captures/README.md)
et [le protocole](protocol.md). Aucun composant ni entité n'est modifié par
cette analyse.
