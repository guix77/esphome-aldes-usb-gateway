# ESPHome Aldes USB Gateway

[English](README.md) · **[Participer à la validation matérielle et à l'étude du protocole USB](docs/community-validation.md)** (guide en anglais)

Cette passerelle ESPHome utilise un ESP32-S3 et une connexion USB locale pour
communiquer avec des équipements Aldes. La validation matérielle concerne pour
l'instant une installation T.One AIR ; la compatibilité d'autres appareils et
versions reste à établir.

## Thermostats

Chaque thermostat peut être arrêté et réactivé indépendamment, avec restauration
de sa dernière consigne. Le choix du chauffage ou du refroidissement s'effectue
uniquement via Global air mode, même si les deux modes apparaissent dans
l'interface du thermostat.

Au démarrage normal, les écritures sont disponibles dès réception de données
valides et récentes. Après une erreur de connexion, trois relevés valides sont
nécessaires. L'entité de diagnostic **Last message** indique l'état de la
connexion et le résultat des commandes. Si une commande envoyée n'est pas
confirmée ou si sa livraison est incertaine, vérifiez la valeur actuelle avant
de réessayer. Les commandes ne sont ni mises en attente ni rejouées.

Le [README en anglais](README.md) présente la configuration et l'installation.
Pour préparer un essai matériel, consultez aussi le [guide de validation](docs/hardware-validation.md).

## Soutien

Si ce projet vous est utile, vous pouvez, si vous le souhaitez, [soutenir son développement](https://buymeacoffee.com/guix77).

Le fonctionnement quotidien conserve 0x21 et l’énergie automatique ; les rapports techniques sont [acquis à la demande](docs/automatic-acquisition.md). L’[inventaire des entités](docs/data-policy.md) précise conservation, disponibilité et NVS.

Les [outils Debug et la migration Home Assistant](docs/development.md) précisent les primitives conservées, les gardes K1, les noms modifiés et l’activation des captures détaillées.
