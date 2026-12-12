# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>Ce projet n’est ni affilié, ni approuvé ou sponsorisé par Aldes.</sub>

**Une passerelle USB indépendante pour relier les équipements Aldes pris en charge à Home Assistant en local, avec un ESP32-S3 et ESPHome.** Consultez les températures et consommations, et pilotez votre installation sans cloud Aldes.

## Matériel et compatibilité

Il vous faut une **[ESP32-S3 DevKitC-1 équipée du module WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (lien affilié), avec 16 Mo de flash et 8 Mo de PSRAM, et un câble USB de données.

- **T.One AIR :** validé sur des installations à trois et six thermostats, jusqu’à K6. Voir le [dossier de validation matérielle](research/validation/validation.md#first-community-hardware-validation-hugz-six-zone-reading--4-december-2026).
- **T.One AquaAIR :** prise en charge standard ; validation matérielle partielle et contributions sur des installations à [cinq zones](research/validation/validation.md#aquaair-field-feedback--6-december-2026) et [six zones](research/validation/validation.md#aquaair-ecs-and-navigation-handoff-10-december-2026), avec des limites propres à chaque fonction.
- **T.Flow Hygro+ avec VMC intégrée :** Benjamin rapporte une communication USB stable, les modes Auto/Boost/Comfort/Vacation et les changements de consigne entre 50 et 65 °C fonctionnels sur son B200-FAN en v0.5.0. Installation Web, adoption et OTA disponibles. Nano et Hygro+ sans VMC restent expérimentaux, par packages uniquement. Voir le [guide T.Flow](docs/tflow.md).
- **InspirAIR Top :** profil expérimental en lecture seule ; rôle et compatibilité USB non vérifiés. Package ESPHome local uniquement ; voir le [guide InspirAIR](docs/inspirair.md).
- **Autres équipements Aldes :** Discovery permet une exploration passive générique, sans établir la compatibilité d’un modèle.

Discovery a reçu des trames et fourni ses diagnostics sur la T.One AIR de référence ; les autres modèles restent à explorer.

Voir le [dossier de validation matérielle](research/validation/validation.md).

## Installation

### Installation Web (recommandée)

Installez la passerelle directement depuis votre navigateur, sans ESPHome Device Builder ni ligne de commande.

**[Accéder à l’installateur Web](https://guix77.github.io/esphome-aldes-usb-gateway/)**

### Installation et personnalisation avec ESPHome

- [Adopter une passerelle installée depuis le Web](docs/installation.md#adoption-into-esphome)
- [Installer directement avec les packages ESPHome](docs/installation.md#esphome-packages-installation)

## Utilisation et mises à jour

Pour T.One, le firmware Web permet les commandes utilisateur, les températures de zone, le mode Air, les informations et l’annulation des vacances, ainsi que les consommations et coûts fournis par la PAC. Les relevés énergétiques sont demandés toutes les heures. Les coûts sont des estimations de la PAC, pas des factures historiques.

AquaAIR expose également le mode et le niveau d’eau chaude sanitaire. Les deux modèles sont disponibles dans l’installateur Web.

Le T.Flow Hygro+ avec VMC intégrée expose les données d’eau chaude, Auto/Boost/Comfort/Vacation et une consigne de 50 à 65 °C. Les autres variantes T.Flow et InspirAIR restent hors distribution Web.

Les commandes sont activées avec les protections du contrôleur. Le firmware Web ne propose ni outils développeur, ni acquisitions techniques avancées, ni modification temporaire automatique de K1.

Les mises à jour du firmware sont proposées dans Home Assistant.

Consultez le [guide d’utilisation](docs/usage.md) pour les commandes et les données au quotidien.

## Usage avancé et développement

Personnalisez votre appareil et explorez les fonctionnalités supplémentaires, notamment expérimentales, avec les [options de configuration](docs/configuration.md) et le [catalogue des entités](docs/entities.md).

**[Discovery](docs/discovery.md)** permet d’observer les données USB d’autres équipements Aldes, sans émission applicative. Pour contribuer aux connaissances ou au code, consultez l’[analyse du protocole](research/reports/README.md) et le [guide de développement](docs/development.md).

Voir aussi le [changelog](CHANGELOG.md), l’[index documentaire](docs/README.md) et les projets précédents : [homeassistant-aldes](https://github.com/guix77/homeassistant-aldes) et [esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone).

## Remerciements

Cette intégration s’appuie sur les recherches historiques de la communauté et les projets antérieurs autour des équipements Aldes.

Ces travaux ont rendu possible cette implémentation ESPHome :

- **[Alexandre (kikisarem)](https://github.com/kikisarem/aldes-pilot-community)**, dont les travaux sur la passerelle USB T.One et le pilotage local constituent une base essentielle de cette implémentation ESPHome.
- **[tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)**, pour ses captures USB de référence et ses premières identifications des données des thermostats.
- **[djtef](https://github.com/djtef/toug)**, pour ses travaux sur les protocoles USB et Modbus de la T.One.
- **[RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)**, pour ses recherches sur les rapports de programmation, les mesures techniques et les consommations énergétiques.
- **[Yann Doublet](https://github.com/YannDoublet/Open-connect-box)**, pour ses travaux pionniers sur la communication USB et le décodage du T.Flow.
- **[Neuvidor](https://github.com/Neuvidor/Open-connect-box)**, à l'origine des recherches communautaires sur le T.Flow, pour ses nombreuses découvertes complémentaires sur son protocole.
- **[benjaminsavoie33](https://github.com/guix77/esphome-aldes-usb-gateway/discussions/2#discussioncomment-20299712)**, pour le premier retour matériel communautaire positif T.Flow.
- **[saniho](https://github.com/saniho/aldes-bridge)**, pour ses travaux sur les échanges avec l'infrastructure Aldes et les correspondances des modes de fonctionnement.
- **[Yanis (arreus)](https://github.com/kikisarem/aldes-pilot-community/pull/2)**, pour l'extension de la prise en charge aux zones K5 et K6.

Merci à tous les contributeurs passés et actuels, sur le [forum HACF](https://forum.hacf.fr/) et dans ce projet, pour leurs recherches, développements, essais matériels, captures, retours et contributions à la maintenance.

Les contributions et leurs sources sont détaillées dans le [dossier de recherche](research/sources.md).

Travail original : MIT, Copyright (c) 2026 Guillaume Duveau. Les adaptations d’Aldes Pilot Community restent sous Apache-2.0 et celles d’Open-connect-box sous MIT ; le firmware compilé inclut le runtime ESPHome sous GPLv3 et les licences de ses dépendances. Voir [LICENSE](LICENSE), [NOTICE](NOTICE) et les [licences tierces](licenses/).

## Contribuer au projet

### Testez votre équipement

Vous possédez un appareil Aldes ? Aidez à valider les fonctionnalités existantes et à étendre la compatibilité à de nouveaux modèles.

[Voir les validations recherchées](research/validation/community-validation.md)

### Participez aux recherches

Plusieurs défis techniques restent ouverts : connectivité USB, acquisition des rapports, décodage des protocoles et exploration de nouveaux équipements.

[Découvrir les recherches en cours](TODO.md#open-protocol-research)

### Une question, une observation, un résultat à partager ?

Retrouvez la communauté sur GitHub pour échanger autour de vos installations, partager vos expériences et faire avancer les recherches.

[Rejoindre les discussions](https://github.com/guix77/esphome-aldes-usb-gateway/discussions)

Les modalités de participation, notamment au code, figurent dans le [guide de contribution](CONTRIBUTING.md).

### Soutenir mon travail

Je consacre beaucoup de temps au développement, aux tests matériels et à la maintenance de cette passerelle. Si vous souhaitez soutenir mon travail et contribuer aux futurs développements, vous pouvez m'offrir un café.

<div align="center">

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

</div>
