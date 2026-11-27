# ESPHome Aldes USB Gateway — TODO

> Liste de travail vivante pour la finalisation, la publication et les extensions du projet.
> État de référence : 27 novembre 2026.

## 0. Périmètre et état actuel

- **Projet :** `esphome-aldes-usb-gateway`.
- **Composant ESPHome :** `aldes_usb`.
- **Objectif :** remplacer localement l'AldesConnect Box pour les appareils Aldes qui utilisent son interface USB, avec un ESP32-S3 et un câble USB de données. Pas de cloud Aldes, de soudure, de PCB supplémentaire ni de passerelle intermédiaire.
- **Matériel validé :** T.One AIR, installation avec trois zones (K1–K3), ESP32-S3 à USB natif.
- **Ambition :** étendre la compatibilité à d'autres modèles USB, sans présumer qu'ils partagent tous le même protocole applicatif. I-Bus hors périmètre.
- **Règle :** distinguer systématiquement les fonctions validées sur matériel, celles couvertes uniquement par les tests ou le code, et les hypothèses.

### Déjà acquis

- [x] Renommage du projet en `esphome-aldes-usb-gateway` ; composant `aldes_usb` conservé.
- [x] Communication USB native ESP32-S3, en mode IRQ/Slave sans DMA, validée sur l'installation de référence.
- [x] Lecture du rapport `0x21` : températures, consignes, mode Air et autres champs décodés.
- [x] Écritures K1–K3 et modes Air Off, Heating Comfort et Heating Eco, vérifiées sur USB et indépendamment sur Modbus.
- [x] Confirmation par nouveau rapport valide, sans rejeu automatique ; traitement des rejets RX après livraison USB.
- [x] Restauration rapide des écritures après readback confirmé, y compris deux transactions successives.
- [x] Collecte périodique des consommations `0x26` depuis `0x21`, puis retour au rapport principal, validée sur un cycle automatique de 15 minutes.
- [x] Diagnostics séparant rejets RX, erreurs de trame et interruptions reconnues ; conservation du capteur `Invalid frames`.
- [x] Publication des âges de rapports toutes les 10 secondes, sans ralentir les contrôles internes.
- [x] Documentation des captures et fixtures de non-régression des écritures, checksums et transitions énergie.
- [x] Affichage optimiste contrôlé implémenté et validé sur le matériel par l'utilisateur ; confirmation toujours par readback.
- [x] Deux retours `0x24 → 0x21` après changement effectif de K1 par USB sur l'installation de référence, avec restauration confirmée ; ce n'est pas une navigation officielle ni une solution automatique.
- [x] Boutons expérimentaux K1 ±0,5 °C élargis aux autres rapports actifs à partir de la dernière consigne observée dans `0x21` ou `0x24` ; implémentation couverte par tests natifs, validation matérielle de toutes les pages encore ouverte.
- [ ] Réexaminer avant diffusion les conditions d'accès aux boutons K1 expérimentaux : ils peuvent actuellement écrire avec `allow_writes: false` et utiliser une consigne ancienne ; ils ne doivent pas être assimilés aux commandes ordinaires.

## 1. P0 — Finalisation technique et fiabilité

### Affichage optimiste contrôlé

- [x] Projection optimiste implémentée, validée sur matériel par l'utilisateur et couverte par tests natifs pour les transactions et retours arrière.
- [ ] Compléter la validation sur matériel des modes et modèles non encore essayés, notamment ECS ; conserver la PAC comme source de vérité et le readback comme confirmation.

### Navigation des rapports — priorité technique principale restante

- [ ] Résoudre le retour de `0x24` vers `0x21`, de manière déterministe et sans modifier les réglages de la PAC.
- [ ] Privilégier une resynchronisation sans changement de réglage ; les deux retours après changement effectif de K1 sont une piste de dernier recours, pas une commande officielle.
- [x] Implémenter le retour temporaire K1 avec journal durable et tests ; validation matérielle de l’automatisation encore requise, voir le guide d’acquisition.
- [x] Implémenter la collecte automatique `0x24`, activable explicitement sur AIR ; qualification matérielle avant publication.
- [ ] Vérifier la préservation des mesures précédentes et la reprise des écritures après toute navigation secondaire.
- [ ] Documenter les séquences validées et les échecs, avec captures et fixtures correspondantes.

### Collectes secondaires

- [ ] Confirmer sur le firmware actuel que le prochain cycle énergie incrémente le compteur des interruptions reconnues sans incrémenter `Frame errors` pour ces interruptions.
- [ ] Observer plusieurs cycles `0x21 → 0x26 → 0x21`, y compris avec des demandes d'écriture autour du cycle, sans perte de données ni commande concurrente.
- [ ] Définir une stratégie de collecte des rapports secondaires réellement utiles : `0x20` (informations de versions, signification TOP/BOT à préciser), `0x22` (bornes de consigne), `0x23` (programmations A–D), `0x24` (technique), `0x26` (énergie).
- [ ] Concevoir l'acquisition automatique `0x20`, `0x22`, `0x23`, `0x24` et son intégration au cycle énergétique `0x26`, avec navigation adaptative selon les rapports réellement reçus et retour vérifié à `0x21`.
- [ ] Déterminer pour chacun la cadence pertinente, le retour au rapport principal, les délais, la fraîcheur des données et les conditions d'écriture.
- [ ] Conserver le rapport principal prioritaire ; ne pas multiplier les navigations simplement parce qu'elles sont possibles.

### Stabilité et expérience utilisateur

- [x] Valider sur matériel le démarrage rapide, une écriture confirmée avant le troisième rapport et les messages utilisateur associés.
- [ ] Valider sur matériel la récupération après une véritable déconnexion, les trois rapports de stabilisation et les messages associés.
- [ ] Laisser fonctionner plusieurs jours et vérifier : continuité USB, retours de rapports, compteurs, fraîcheur, mémoire disponible, collecte énergie et absence de redémarrages anormaux.
- [ ] Vérifier le démarrage à froid, redémarrage ESP32, reconnexion USB, OTA et récupération après indisponibilité de la PAC, sans action involontaire sur ses réglages.
- [ ] Vérifier la disponibilité des entités et la cohérence des états `ready`, `usb_pending`, `awaiting_readback`, `recovery_blocked`.
- [ ] Vérifier les valeurs de configuration par défaut, notamment autorisation d'écriture, fréquence des collectes et activation des diagnostics ; documenter les choix de sécurité.
- [x] Classification utilisateur, diagnostic et développeur implémentée ; configurations de référence séparées. Vérifier sur Home Assistant le comportement des entités déjà enregistrées et leurs préférences.
- [ ] Préserver les identifiants des entités, l'historique Home Assistant et la compatibilité des configurations existantes.
- [ ] Évaluer la nécessité de conserver toute l'instrumentation détaillée USB/EP0 en production ; ne pas modifier le transport validé sans raison et sans essai dédié.

### Disponibilité des entités

- [ ] Auditer le comportement actuel avant toute modification ; distinguer USB, données PAC, fraîcheur par rapport et disponibilité des écritures.
- [ ] Éviter de rendre indisponibles des données secondaires encore exploitables au seul motif que `0x21` n'est pas actif ; préciser les délais et la reprise après reconnexion.

### Arrêt individuel des thermostats

- [x] Valider sur K1 installée l'écriture USB de zéro et la restauration en chauffage, avec relecture et témoin Modbus.
- [x] Proposer un [plan pour le mode OFF individuel](docs/individual-zone-off-plan.md), ses limites et les tests de persistance et de relecture.
- [x] Intégrer le mode OFF Climate individuel, avec consignes confirmées persistantes par zone ; validation locale du redémarrage logiciel et de la synchronisation Modbus.
- [ ] Valider les autres zones, le refroidissement, la coupure d'alimentation et les autres installations ; l'API native ne met pas à jour dynamiquement la liste de modes affichée par HA.
- [ ] Trancher la sémantique des appels mode + température en l'absence de consigne restaurable et étudier une mémoire chaud/froid distincte sur la base d'observations.

### Commandes pendant l'indisponibilité des écritures

- [ ] Étudier l'acceptation et la mise en attente des commandes Home Assistant au démarrage et pendant l'acquisition de rapports secondaires ou d'autres indisponibilités temporaires.
- [ ] Définir coalescence par zone et type, ordre, durée de validité et expiration des commandes différées, ainsi que leur publication optimiste, leur annulation et leur rollback.
- [ ] Préserver la confirmation par relecture et la sérialisation ; distinguer une commande en attente non transmise d'une commande déjà livrée ou de résultat incertain, sans rejeu automatique de cette dernière.

### Prochaines validations IHM regroupées

- [x] Confirmer sur AIR Th5, Th6, Th3 et ThoR1 avec les relevés IHM de midi et les trames USB.
- [ ] Poursuivre les rapprochements de la consigne ventilateur, de la sortie compresseur, du courant et de l’EEV1 ; AquaAIR reste à valider.
- [ ] Relever les durées compresseur ON/OFF et leurs unités, les informations système et le jour de semaine incohérent ; privilégier les variations naturelles et conserver les lectures inchangées ou contradictoires.
- [ ] Valider sur matériel le cycle énergétique automatique ; le cycle manuel et la disponibilité rapide au retour ont été observés, voir [validation.md](docs/validation.md#retour-de-0x24-et-disponibilité-des-écritures--27-novembre-2026).

### Abaissement Éco

- [x] Décoder les offsets 75–76 de `0x21` et exposer l'abaissement actif en capteur diagnostic ; validation matérielle du nouveau capteur à effectuer.
- [ ] Confirmer l'échelle et le lien éventuel avec 39–40 de `0x22` avec une troisième valeur.
- [ ] Valider dans Home Assistant les tarifs HP et HC en lecture `0x22` ; le mapping HP a été confirmé par variation, le HC demande encore une variation contrôlée. Aucune écriture tarif USB n'est implémentée.
- [ ] Étudier la représentation de la consigne effective sans la confondre avec la consigne configurée.

## 2. Limitations connues et pistes de recherche

> Ces points doivent être annoncés honnêtement. Ils ne constituent pas tous des conditions bloquantes pour une première version publique expérimentale.

### État individuel des bouches

- [ ] Identifier l'ouverture/fermeture réelle de chaque bouche, sans confondre consigne, demande de chauffage et position physique.
- [ ] Exploiter les captures existantes : toutes fermées, K1 seule, K3 seule, combinaisons de bouches lorsque leurs états physiques sont attestés.
- [ ] Reprendre les offsets 25–26 de `0x24` (0/3, ni nombre ni masque direct des bouches dans les cas testés ; corrélation compresseur non identifiée), le registre TOUG `5029` / `0x13A5` et les éléments historiques du forum (.hst, piste AndroidDRE).
- [x] Corroborer `indoor_fan_speed` (39–40 de `0x24` /10) avec la vitesse IHM sur AIR.
- [ ] Étendre la validation aux autres variantes et à une lecture indépendante du registre TOUG 61.
- [ ] Si nécessaire, réaliser des captures synchronisées avec l'observation physique des bouches et comparer les rapports disponibles.
- [ ] Exposer des entités d'état individuelles uniquement après validation de leur sémantique.

### Champs et commandes encore inconnus

- [ ] Clarifier les versions TOP/BOT du rapport `0x20`.
- [ ] Étudier les champs inconnus de `0x21`, `0x22`, `0x24` et des autres rapports, dont les offsets 13–19 de `0x20` et le rapport `0x28` accessible via ACK `0x27`.
- [ ] Offset 86 de `0x21` : `09` dans 245 captures historiques et déjà `0A` au premier des 56 rapports de la campagne suivante ; le passage n'est pas capturé. `0A` persiste avec zéro puis deux bouches ouvertes : pas de masque direct dans ces cas, sémantique inconnue.
- [ ] Documenter les rapports/commandes connus, leurs signatures, tailles, checksums, champs et séquences, ainsi que les zones encore inconnues.
- [ ] Exploiter les travaux de reverse engineering des firmwares et applications Aldes si de nouveaux éléments exploitables sont obtenus ; ne pas présumer que les firmwares actuels sont déjà déchiffrés.

### Écritures et modèles non validés sur matériel

- [ ] K4–K6 : solliciter une installation équipée pour valider lecture et écriture des zones supplémentaires.
- [ ] Modes climatisation : tester à la saison appropriée, sans modifier inutilement le fonctionnement de la PAC.
- [ ] T.One AquaAIR : valider les mappings spécifiques (notamment `0x24`), les entités et écritures ECS sur un appareil réel.
- [ ] Solliciter une validation communautaire AquaAIR du capteur expérimental `valve_routing` : comparer l'offset 83 de `0x21` aux transitions observées indépendamment entre Air, ECS et autres états ; le `02` constant de la T.One AIR ne valide pas le mapping.
- [ ] Vacances : valider l'annulation et les autres commandes déjà présentes ou envisagées, en distinguant celles effectivement implémentées.
- [ ] Programmer des vacances depuis l'IHM, capturer `0x21`, puis valider l'annulation USB et rechercher séparément l'écriture des dates.
- [ ] Vérifier le fuseau réellement utilisé par la PAC et son horloge FAT ; rechercher la commande USB d'écriture de l'horloge.
- [ ] Valider l'ordre des jours des programmes hebdomadaires A–D par modification ciblée depuis l'IHM ; la lecture formatée est implémentée, pas l'écriture.
- [ ] Vérifier les bornes, modes et cas de refus sur les variantes de matériels ; ne pas annoncer une compatibilité non testée.
- [ ] Surveiller les éventuelles modifications spontanées des consignes : le phénomène existait déjà avant la passerelle USB ; comparer les observations sans l'attribuer automatiquement au nouveau composant.

## 3. P0 — Préparation du dépôt pour les utilisateurs

### Documentation publique

- [ ] Rédiger un `README.md` principal **en anglais**, orienté utilisateur et non développeur.
- [ ] Ajouter un `README.fr.md` en français, avec liens de navigation réciproques clairement visibles en haut des deux fichiers. Préférer deux pages courtes et synchronisées à un long README bilingue.
- [ ] Présenter immédiatement la proposition de valeur : un ESP32-S3 + un câble USB de données = une passerelle locale Aldes pour Home Assistant.
- [ ] Ajouter une capture d'écran Home Assistant présentant les fonctionnalités réelles du projet.
- [ ] Indiquer les équipements validés, les équipements potentiellement compatibles mais non testés et les limitations importantes.
- [ ] Fournir une liste du matériel : carte ESP32-S3 exacte testée, connecteur USB natif/OTG correct, câble de données adapté à la PAC, coût indicatif et éventuel boîtier facultatif. Ne pas confondre port USB-UART et USB natif.
- [ ] Décrire pas à pas le premier flash, les paramètres Wi-Fi, le raccordement à la PAC, l'intégration ESPHome dans Home Assistant et les mises à jour OTA.
- [ ] Fournir un YAML utilisateur simple, reproductible à partir d'une version publiée, avec secrets séparés et sans chemins propres à mon installation. Documenter les options avancées séparément.
- [ ] Expliquer comment activer le contrôle en écriture et vérifier la disponibilité avant d'agir ; documenter le comportement optimiste et la confirmation réelle si utile à l'utilisateur.
- [ ] Ajouter un dépannage court : mauvais port/câble, absence de rapports, USB non monté, écritures indisponibles, appareil non reconnu, procédure de retour à la configuration précédente.
- [ ] Reporter toute l'explication « under the hood », les commandes hexadécimales, les détails de transport et la compilation de développement dans un document séparé (`docs/development.md` ou équivalent), relié à la documentation protocolaire existante.
- [ ] Vérifier la cohérence de la description GitHub, des liens, du nom du dépôt et du nom du composant après renommage.

### Installation et première version

- [ ] Tester le parcours du README depuis un environnement propre, sans copie locale du composant ni fichier privé.
- [ ] Vérifier la compilation du YAML public avec la version ESPHome annoncée et les cartes réellement prises en charge.
- [ ] Vérifier si une installation facilitée (firmware précompilé / ESP Web Tools) est utile et raisonnablement maintenable ; ne pas en faire un prérequis à la première publication.
- [ ] Vérifier la licence du dépôt, les licences et attributions des travaux réutilisés, et les conditions de redistribution des éventuelles captures ou sources externes.
- [ ] Préparer une première release/tag, avec changelog, version ESPHome testée et limitations explicites ; choisir un statut expérimental si la validation le justifie.
- [ ] S'assurer qu'aucun secret, identifiant Wi-Fi, donnée personnelle, capture brute non anonymisée ou chemin local inutile ne figure dans les fichiers publiés, fixtures et historique pertinent.
- [ ] Vérifier que les tests natifs passent ; compiler et flasher les configurations de référence sur matériel avant la release. Conserver la règle : Codex exécute les tests natifs ; je réalise les compilations ESPHome et les OTA.

## 4. P1 — Outiller le dépôt pour les contributeurs et les autres appareils USB

> Objectif : permettre à quelqu'un disposant d'un autre appareil Aldes USB de contribuer sans devoir reconstruire tout notre travail ni disposer de ma T.One AIR.

### Documentation de développement et méthode d'investigation

- [ ] Rédiger un guide de contribution (`CONTRIBUTING.md`) : environnement, compilation des tests, organisation du composant, style, captures, issues et pull requests.
- [ ] Documenter l'architecture : transport USB, réassemblage, décodage, session, transactions d'écriture et adaptateur ESPHome ; identifier les points spécifiques au modèle.
- [ ] Documenter la topologie USB et les rôles réellement observés (PAC hôte, passerelle émulant le périphérique attendu), descripteurs/énumération, endpoints, limites et choix IRQ/Slave sans DMA.
- [ ] Centraliser la référence protocolaire dans la documentation existante (`docs/protocol.md` et `docs/captures/`) ; conserver les faits, hypothèses, captures sources et validations.
- [ ] Fournir une configuration de diagnostic/recherche prête à l'emploi, en lecture seule par défaut, avec journalisation des trames et outils de navigation expérimentaux clairement identifiés.
- [ ] Expliquer comment capturer une séquence depuis le démarrage, relever les valeurs IHM, faire varier un seul paramètre à la fois, annoter les timestamps et vérifier les checksums.
- [ ] Fournir une procédure reproductible de nettoyage/anonymisation des captures avant partage (horloge/dates privées, identifiants, champs sensibles éventuels), en conservant les propriétés nécessaires aux tests.
- [ ] Fournir une procédure pour transformer une capture en fixture et rejouer les rapports, paquets et transitions hors matériel.
- [ ] Vérifier ou ajouter un script d'analyse/diff des trames (offsets, longueur, checksum, extraction des paquets, comparaison avant/après), réutilisable par les contributeurs.

### Extension multigamme

- [ ] Mettre en place une matrice de compatibilité : modèle/référence, firmware, connexion USB, carte ESP32-S3, énumération, rapports reçus, lectures, écritures et limites, avec niveau de preuve.
- [ ] Fournir un modèle d'issue « nouvel appareil » demandant ces informations et des captures anonymisées ; ajouter un modèle de rapport de bug.
- [ ] Recenser les appareils officiellement compatibles avec l'AldesConnect Box **via USB** et leurs variantes ; vérifier les références constructeur avant publication.
- [ ] Prioriser T.One AquaAIR et les autres appareils pour lesquels des testeurs volontaires disposent du matériel ; pistes à vérifier : T.Flow, InspirAIR et autres gammes USB.
- [ ] Identifier les points d'extension du code et séparer progressivement transport commun et décodage spécifique si les captures d'autres modèles le justifient. Ne pas créer prématurément une architecture multigamme abstraite sans données réelles.
- [ ] Définir une méthode de détection des variantes et un comportement sûr pour un appareil inconnu : pas d'écriture sur des mappings non validés.
- [ ] Documenter le protocole et les fixtures de chaque nouveau modèle ; valider en lecture seule avant d'autoriser les écritures.
- [ ] Évaluer une CI pour exécuter automatiquement les tests natifs et les sanitizers sur les contributions, si elle n'existe pas déjà.

## 5. P0 — Soutien financier et liens matériels

Objectif : publication v0.1.0 le 27 novembre 2026.

- [x] Buy Me a Coffee configuré : https://buymeacoffee.com/guix77.
- [x] Ajouter un lien de soutien discret dans les deux README et configurer `.github/FUNDING.yml`.
- [x] Rédiger une invitation courte et facultative au soutien du projet, sans paywall ni pression.
- [ ] Décider si des liens Amazon affiliés valent la peine : environ 7 € pour un ESP32-S3, environ 10 € pour le montage complet (ordre de grandeur à confirmer). Comparer les commissions réelles, le coût de maintenance des liens, la disponibilité des cartes et la friction pour les utilisateurs.
- [ ] Si affiliation retenue : utiliser uniquement des références réellement adaptées, signaler clairement les liens affiliés, proposer également un lien non affilié ou les caractéristiques exactes permettant d'acheter ailleurs, vérifier les règles Amazon et celles du forum HACF avant d'y publier des liens.
- [ ] Si affiliation écartée : conserver une liste de matériel neutre et Buy Me a Coffee comme seul appel au soutien.

**Décision de lancement :** Buy Me a Coffee seul pour le lancement ; affiliation Amazon envisagée sous réserve d’admissibilité GitHub, non bloquante. L'affiliation matériel est facultative et pourra être ajoutée si le volume ou le nombre de références le justifie. Ne pas retarder la publication pour ce sujet.

## 6. P0/P1 — Préparation de la publication sur le forum HACF

### Clin d'œil historique (quelques phrases seulement)

- [ ] Relire le fil HACF (https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974) et retrouver la date de mon ancien message sur l'ESP32-S3.
- [ ] Respecter le déroulé historique suivant, d'après mes souvenirs : j'ai publié le premier composant `homeassistant-aldes` (reverse engineering de l'API AldesConnect, dépôt aujourd'hui archivé, avec des projets dérivés), puis créé le premier PCB Modbus. J'ai ensuite laissé le projet de côté parce que ma solution fonctionnait très bien chez moi. La communauté a poursuivi avec la TOUG (djtef), puis les avancées sur l'USB avec TinyUSB et le Pico. J'avais également évoqué la piste ESP32-S3, que je concrétise maintenant avec cette passerelle. Vérifier les dates et les éventuelles affirmations de primauté avant publication.
- [ ] Limiter l'introduction publique à quelques phrases, sans citer individuellement les personnes ni raconter tout l'historique. Conserver le ton spontané de l’accroche proposée ci-dessous, sans dévaloriser les travaux précédents. Garder les références techniques et les crédits utiles dans la documentation du dépôt.

**Brouillon du message HACF (texte de l'auteur, non publié) :**

- Après la première intégration via l'API AldesConnect...
- Après le premier PCB Modbus...
- Après avoir laissé le sujet de côté car ça fonctionnait très bien chez moi...
- Après la TOUG...
- Après les avancées récentes sur le protocole USB avec le Pico...

**ESPHome Aldes USB gateway : un ESP32-S3, un câble USB, un flash ESPHome. Et c'est tout.**

[Repo GitHub](https://github.com/guix77/esphome-aldes-usb-gateway)

Image

### Visuels de présentation

- [ ] Photographier ma carte ESP32-S3 (ou utiliser une image dont les droits sont vérifiés).
- [ ] Photographier le câble USB réellement utilisé.
- [ ] Préparer une capture Home Assistant lisible montrant températures, consignes, modes et consommations réellement disponibles ; masquer les informations personnelles.
- [ ] Composer le visuel d'accroche : **ESP32-S3 + câble USB = Home Assistant / passerelle Aldes locale**.
- [ ] Éventuellement ajouter une photo du montage réel ou du boîtier final pour montrer que l'installation est aussi simple que présentée.

### Rédiger le message HACF (en français)

- [ ] Accroche de quelques phrases seulement, légèrement humoristique : « on vient de loin ». Évoquer le parcours de mon intégration API et de mon premier PCB Modbus à la TOUG, puis aux avancées USB et à ma nouvelle passerelle ESP32-S3. Reprendre le brouillon ci-dessus, sans citer les personnes ni détailler la chronologie. Passer rapidement au résultat et aux explications techniques.
- [ ] Présenter le résultat : un ESP32-S3 et un câble, ESPHome, intégration directe à Home Assistant, fonctionnement local sans cloud Aldes.
- [ ] Montrer immédiatement le visuel et le lien GitHub ; donner les instructions minimales pour essayer.
- [ ] Distinguer les fonctions validées, les limitations et les appareils à tester ; rappeler que l'I-Bus n'est pas couvert.
- [ ] Expliquer suffisamment le protocole USB pour que les autres développeurs puissent reprendre les résultats : rôles USB, énumération, rapports, réassemblage des paquets, navigation ACK, confirmations d'écriture, checksum, reprises et limites.
- [ ] Présenter les découvertes sous trois angles : acquis de la communauté confirmés, nouveaux résultats de notre implémentation, questions encore ouvertes.
- [ ] Présenter la navigation USB, les transitions variables, délais, cycle énergétique, retours 0x24, variations K1 et trames interrompues ou hybrides ; distinguer captures, observations rapportées et hypothèses, et relier la [synthèse technique en anglais](docs/usb-navigation-findings.md).
- [ ] Illustrer le cas reproductible des rapports `0x21` incohérents lors des écritures (ancienne consigne, checksum de la nouvelle, puis rapport valide). Présenter l'actualisation non atomique du buffer PAC comme hypothèse fortement étayée, pas comme un fait établi.
- [ ] Expliquer les rapports décodés (`0x20`, `0x21`, `0x22`, `0x23`, `0x24`, `0x26` selon leur niveau de validation) et les séquences réellement confirmées ; renvoyer vers la documentation détaillée pour les octets et captures complètes.
- [ ] Faire un appel concret aux testeurs AquaAIR, T.Flow, InspirAIR et autres appareils USB, ainsi qu'aux développeurs intéressés par les bouches et les champs inconnus.
- [ ] Relire la publication, vérifier les liens et les règles HACF (notamment auto-promotion, liens de soutien ou affiliation). Publier d'abord dans le contexte du fil existant ou ouvrir un sujet dédié si pertinent selon les usages du forum.
- [ ] Diffuser en deux vagues : annonce complète dans le sujet historique HACF, puis messages adaptés aux fils connexes dans les 24 à 48 heures.
- [ ] Centraliser les retours dans les issues GitHub pour ne pas perdre les captures, résultats et pistes techniques.

## 7. P2 — Améliorations non bloquantes

- [ ] Référencer un modèle de boîtier existant compatible et éventuellement un boîtier commercial ; aucun modèle 3D spécifique à développer.
- [ ] Préparer éventuellement une courte démonstration vidéo de l'installation et du pilotage Home Assistant.
- [ ] Étudier une distribution facilitée du firmware et les autres cartes ESP32-S3 après retours utilisateurs.
- [ ] Enrichir les rapports et fonctionnalités à mesure que les nouvelles captures les justifient.

## Ordre de travail proposé

1. Observer plusieurs cycles énergie et poursuivre la validation des modèles et modes non encore essayés.
2. Étudier le retour `0x24 → 0x21` et la collecte technique automatique, y compris le dernier recours par consigne réversible ; poursuivre l'observation longue durée.
3. Préparer les README utilisateur, le YAML public, les documents de développement et le parcours de contribution.
4. Décider du niveau de maturité de la première release. Si `0x24` reste bloquant, décider explicitement de publier une version expérimentale sans collecte technique automatique plutôt que de présenter une fonction non fiable comme acquise.
5. Préparer Buy Me a Coffee, les visuels, le clin d’œil historique et le message HACF ; publier lorsque le parcours d'installation est vérifié.
6. Exploiter les retours matériels, étendre la matrice de compatibilité et poursuivre les recherches non bloquantes.

**Règle de finalisation :** ne pas attendre la connaissance exhaustive du protocole ou la validation de toutes les gammes pour partager une première version utile. En revanche, ne publier comme opérationnelles que les fonctions effectivement validées et documenter clairement les limites.

### Relevés du 27 novembre

- [x] Consigner les validations matérielles de vacances, programmes, tarifs,
  abaissement et versions dans `docs/validation.md`.
- [x] Recalculer les statistiques du rapport 24 sur les 70 trames.
- [ ] Vérifier les attributions sur d'autres installations.
- [x] Renommer le ventilateur AIR dans la configuration personnelle ; l'historique HA n'est pas requis.
- [ ] Réconcilier les constats du matin avec les anciennes lignes de ce TODO.

## Protocol reverse engineering

- [ ] Après publication : rapprochement exhaustif USB / Modbus utilisateur / Modbus télécommande.

## Acquisition automatique — implémentation

- [x] Contrôleur partagé énergie/technique, échéances par rapport et nouvelles tentatives initiales temporisées.
- [x] Éligibilité avant départ, K1 frais de 0x24, journal durable et restauration par readback ; tests natifs.
- [x] Configuration quotidienne : énergie automatique, technique à la demande ; option périodique expérimentale conservée.
- [x] Compiler pour ESP32-S3 et valider les configurations YAML.
- [ ] Qualifier sur matériel AIR selon [le protocole](docs/automatic-acquisition.md#validation-avant-publication), avant d’annoncer la fonction opérationnelle.

## Politique des données et acquisitions à la demande

- [x] Boutons utilisateur indépendants du mode développeur, surveillance bornée et sortie explicite.
- [x] Limites officielles par mode, secours YAML facultatifs, cache PAC lié à une identité explicite, diagnostics des limites utilisées.
- [x] Inventaire exhaustif des entités ; conservation RAM distincte de Recorder et NVS.
- [x] Invalidation immédiate des mesures 24 à la sortie, sur perte de communication et fraîcheur ; aucun cache flash de télémétrie.
- [x] Paramètres et compteurs conservés entre rapports ; NVS minimale avec justification fonctionnelle.
- [ ] Qualification matérielle des nouvelles actions, retour K1, messages et états HA unknown/unavailable, sans suppression d'historique.


## Revue de cohérence et instrumentation — 27 novembre

- [x] Noms en sentence case, primitives Debug séparées des cinq actions utilisateur.
- [x] Retirer les trois Advance, les écritures K6 et la réécriture identique K1.
- [x] Conserver K1 ±0,5 °C avec autorisation, fraîcheur, provenance USB et limites applicables.
- [x] Rendre les captures IRQ/EP0 et les dumps bruts conditionnels au mode développeur et à raw logging.
- [x] Préserver le contrôleur d’acquisition et les mécanismes de robustesse ; vérifier les quatre combinaisons de journalisation.
- [x] Documenter la migration des entités HA et les changements de chaînes des modes dans `docs/development.md`.
