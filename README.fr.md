# ESPHome Aldes USB gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

<sub>Ce projet n’est ni affilié, ni approuvé ou sponsorisé par Aldes.</sub>

**Une passerelle USB indépendante pour relier les équipements Aldes pris en charge à Home Assistant en local, avec un ESP32-S3 et ESPHome.** Consultez les températures et consommations, et pilotez votre installation sans cloud Aldes.

## Matériel et compatibilité

Il vous faut une **[ESP32-S3 DevKitC-1 équipée du module WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (lien affilié), avec 16 Mo de flash et 8 Mo de PSRAM, et un câble USB de données.

- **T.One AIR :** validé sur une installation à trois thermostats K1–K3.
- **T.One AquaAIR :** expérimental. Le refroidissement et K4–K6 ne disposent pas non plus d’une validation matérielle équivalente.
- **T.Flow :** un profil expérimental en lecture seule est disponible depuis un checkout du dépôt. Il expose des températures, la puissance, des indicateurs de fonctionnement et des compteurs d’énergie décodés par la communauté. Il n’a pas été testé sur matériel : la compatibilité avec chaque modèle ou firmware T.Flow, y compris le Nano, reste inconnue. Le profil n’est pas proposé par l’installateur Web. Voir le [guide T.Flow](docs/tflow.md) pour l’installation et les limites.
- **Autres équipements Aldes :** Discovery permet une exploration passive générique, sans établir la compatibilité d’un modèle.

Discovery a reçu des trames et fourni ses diagnostics sur la T.One AIR de référence ; les autres modèles restent à explorer.

Voir le [dossier de validation matérielle](research/validation/validation.md).

## Installation

[Guide d’installation Web](docs/installation.md#web-installation) · [Adopter dans ESPHome](docs/installation.md#adoption-into-esphome) · [Installer avec les packages ESPHome](docs/installation.md#esphome-packages-installation)

Pour l’installation Web, utilisez un ordinateur avec Chrome ou Edge, sans ESPHome Device Builder ni ligne de commande. Home Assistant 2026.11 ou ultérieur est nécessaire.

1. Laissez la PAC débranchée de la carte. Reliez l’ordinateur au port **COM** (USB/UART) de la carte conseillée.
2. Ouvrez l’[installateur Web](https://guix77.github.io/esphome-aldes-usb-gateway/), choisissez AIR ou AquaAIR et le nombre de thermostats configurés.
3. Cliquez sur **Connect**, sélectionnez le port de la carte, puis installez le firmware.
4. Renseignez votre réseau Wi-Fi dans l’installateur.
5. Dans Home Assistant, ajoutez l’appareil ESPHome découvert. Une clé de chiffrement propre à l’appareil est configurée automatiquement ; le fuseau horaire vient aussi de Home Assistant.
6. Pour T.One AIR et AquaAIR, **coupez l’alimentation électrique de la PAC et attendez 5 minutes**. Débranchez l’ordinateur, reliez le port **USB** (USB natif/OTG) de la carte à la prise USB de la PAC avec le câble de données, puis **remettez la PAC sous tension**. Attendez la connexion et vérifiez les températures avant de piloter.

C’est actuellement la seule procédure connue qui garantit un état initial correct de l’hôte USB de la PAC. Les mises à jour suivantes se font en OTA depuis Home Assistant, sans éteindre la PAC ni répéter cette procédure.

Ne combinez pas plusieurs alimentations sans vérifier le câblage. Voir les [précautions d’alimentation](docs/troubleshooting.md#usb-connections-and-power). En cas de difficulté ou pour réinstaller, consultez le [guide Web détaillé](docs/installation.md#web-installation).

## Utilisation et mises à jour

Le firmware Web permet les commandes utilisateur, les températures de zone, le mode Air, les informations et l’annulation des vacances, ainsi que les consommations et coûts fournis par la PAC. Les relevés énergétiques sont demandés toutes les heures. Les coûts sont des estimations de la PAC, pas des factures historiques.

AquaAIR expose également le mode et le niveau d’eau chaude sanitaire ; sa prise en charge reste expérimentale.

Les commandes sont activées avec les protections du contrôleur. Le firmware Web ne propose ni outils développeur, ni acquisitions techniques avancées, ni modification temporaire automatique de K1.

Installez les mises à jour proposées par l’entité **Firmware update** dans Home Assistant. Elles conservent le modèle, le nombre de zones, le Wi-Fi et la clé API. La mise à jour ne vérifie pas les opérations en cours : attendez la fin des commandes et acquisitions avant de la lancer. Pour changer de modèle ou de nombre de zones, utilisez à nouveau l’installateur Web.

Consultez le [guide d’utilisation](docs/usage.md) pour les commandes et les données au quotidien.

## Usage avancé et développement

Pour personnaliser votre appareil et accéder à des fonctionnalités supplémentaires, notamment expérimentales, consultez [l’installation YAML](docs/installation.md). Les [options de configuration](docs/configuration.md) et le [catalogue des entités](docs/entities.md) constituent la référence technique.

**[Discovery](docs/discovery.md)** permet d’observer les données USB d’autres équipements Aldes, sans émission applicative. Pour contribuer aux connaissances ou au code, consultez l’[analyse du protocole](research/reports/README.md) et le [guide de développement](docs/development.md).

Voir aussi le [changelog](CHANGELOG.md), l’[index documentaire](docs/README.md) et les projets précédents : [homeassistant-aldes](https://github.com/guix77/homeassistant-aldes) et [esphome-aldes-tone](https://github.com/guix77/esphome-aldes-tone).

## Remerciements

Ce projet s'inscrit dans la continuité de plusieurs années de recherches et de développements menés par la communauté autour des équipements Aldes.

Un grand merci à :

- **[Alexandre (kikisarem)](https://github.com/kikisarem/aldes-pilot-community)**, dont les travaux sur la passerelle USB T.One et le pilotage local constituent une base essentielle de cette implémentation ESPHome.
- **[tiagfernandes](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/505)**, pour ses captures USB de référence et ses premières identifications des données des thermostats.
- **[djtef](https://github.com/djtef/toug)**, pour ses travaux de reverse engineering des protocoles USB et Modbus de la T.One.
- **[RD13](https://forum.hacf.fr/t/aldes-t-one-air-aquaair/42974/619)**, pour ses recherches sur les rapports de programmation, les mesures techniques et les consommations énergétiques.
- **[Yann Doublet](https://github.com/YannDoublet/Open-connect-box)**, pour ses travaux pionniers sur la communication USB et le décodage du T.Flow.
- **[Neuvidor](https://github.com/Neuvidor/Open-connect-box)**, à l'origine des recherches communautaires sur le T.Flow, pour ses nombreuses découvertes complémentaires sur son protocole.
- **[saniho](https://github.com/saniho/aldes-bridge)**, pour ses travaux sur les échanges avec l'infrastructure Aldes et les correspondances des modes de fonctionnement.
- **[Yanis (arreus)](https://github.com/kikisarem/aldes-pilot-community/pull/2)**, pour l'extension de la prise en charge aux zones K5 et K6.

Merci également à tous les participants du [forum HACF](https://forum.hacf.fr/) qui ont partagé leurs observations, leurs expérimentations et leurs connaissances au fil des années.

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
