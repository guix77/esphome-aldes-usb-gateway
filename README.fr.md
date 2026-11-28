# ESPHome Aldes USB Gateway

[English](README.md) · [Français](README.fr.md) · [Español](README.es.md) · [Português](README.pt.md) · [Italiano](README.it.md)

Une passerelle USB indépendante pour l’interopérabilité locale entre les équipements Aldes pris en charge et Home Assistant, avec un ESP32-S3 et ESPHome. Consultez les températures et consommations, et pilotez facultativement votre installation sans cloud Aldes. Ce projet n’est ni affilié à Aldes, ni approuvé ou sponsorisé par Aldes.

[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-Support-FFDD00?logo=buymeacoffee&logoColor=000000)](https://buymeacoffee.com/guix77)

## Matériel et compatibilité

Il vous faut une **[ESP32-S3 DevKitC-1 équipée du module WROOM-1 N16R8](https://www.amazon.fr/dp/B0DMN5T1GQ?tag=guix77-21)** (lien affilié) (16 Mo de flash, 8 Mo de PSRAM octale), un câble USB de données et ESPHome Device Builder ou la CLI. La version ESPHome de référence est **2026.11.0**. Identifiez les deux ports : **USB/UART pour la première installation**, **USB natif/OTG pour la PAC**. Vérifiez l’alimentation dans le guide d’installation.

- **T.One AIR :** validé sur une installation à trois thermostats K1–K3, dans les scénarios documentés.
- **T.One AquaAIR :** expérimental, sans validation matérielle équivalente. Le refroidissement et K4–K6 ne disposent pas non plus d’une qualification équivalente.
- **Autres équipements Aldes, dont T.Flow :** aucun pilotage annoncé. Les utilisateurs avancés peuvent explorer leur interface USB avec Discovery.

Consultez la [compatibilité et les limites de validation](docs/compatibility.md) avant de connecter votre équipement.

## Installation

1. Choisissez la [configuration AIR](examples/air.yaml) ou la [configuration AquaAIR expérimentale](examples/aquaair.yaml).
2. Adaptez le nom de l’appareil, le nombre et les noms des thermostats et le fuseau horaire ; conservez le Wi-Fi et une clé API unique dans votre fichier local `secrets.yaml`.
3. Suivez le [guide d’installation](docs/installation.md) pour Device Builder ou la CLI, la première installation par USB/UART et les mises à jour par le réseau.

Les exemples utilisent des packages distants épinglés par version. Le tag public doit exister pour les charger ; des exemples locaux sont disponibles pour le développement. Commencez en lecture seule : les écritures sont désactivées par défaut. Pour une mise à jour, conservez le même YAML local, changez le tag du package, validez, compilez et installez.

## Fonctionnalités au quotidien

- Thermostats et températures de zone, mode Air global, arrêt individuel et restauration d’une consigne confirmée.
- Acquisition énergétique toutes les 15 minutes, estimations des coûts par l’équipement, programmes hebdomadaires en lecture seule et informations/actions de vacances prises en charge.
- Lectures techniques à la demande, avec autorisations explicites lorsqu’un changement temporaire de K1 est nécessaire au retour normal.

Les fonctionnalités dépendent du modèle et des validations matérielles. Les coûts peuvent être recalculés après changement de tarif : ce ne sont pas des factures historiques. Aucune position physique de bouche n’est déduite. Voir la [configuration](docs/configuration.md), les [entités](docs/entities.md) et les [protections des acquisitions](docs/automatic-acquisition.md).

## Usage avancé, Discovery et développement

**Discovery** capture les données USB brutes reçues et les diagnostics USB, avec émission applicative interdite. Il n’implémente ni T.Flow ni un autre protocole applicatif. Utilisez le [guide Discovery](docs/discovery.md) et la [configuration Discovery](examples/discovery.yaml) ; chaque appareil conserve un seul YAML local et choisit un seul profil.

Pour étudier le protocole, consultez le [analyse du protocole](docs/protocol-analysis.md), les cartographies exhaustives et les captures anonymisées. Pour modifier le code, utiliser les exemples complets et exécuter les tests, voir le [développement](docs/development.md) et l’[architecture](docs/architecture.md).

## Contributions et licence

Contributions et observations bienvenues dans toutes les langues. Utilisez les Issues pour les anomalies reproductibles et propositions techniques, les Discussions lorsqu’elles sont activées pour la recherche, et les forums communautaires pour l’aide générale à l’installation. Le code et la documentation technique commune sont en anglais. Aucun délai de réponse ni support individuel garanti. Voir les [contributions](CONTRIBUTING.md), le [changelog](CHANGELOG.md) et l’[index documentaire](docs/README.md).

Travail original : MIT, Copyright (c) 2026 Guillaume Duveau. Les éléments issus de travaux Apache-2.0 conservent leur licence et leurs attributions. Voir [LICENSE](LICENSE), [NOTICE](NOTICE) et la [provenance](docs/references.md).
