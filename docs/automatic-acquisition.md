# Acquisition énergétique automatique et lectures techniques à la demande

Pour la v0.1.0, le pilotage quotidien reste sur **0x21** avec acquisition
énergétique **0x26** toutes les quinze minutes. La configuration personnelle
n'engage aucune excursion technique automatique et n'autorise aucune variation
automatique K1 en fonctionnement normal.

Le contrôleur partagé conserve la navigation adaptative, les délais et la
sérialisation. Les rapports secondaires spontanés sont toujours décodés.
La [politique des données](data-policy.md) inventorie toutes les entités,
leur disponibilité, leur conservation dans HA et leur éventuelle NVS.

## Actions utilisateur

Boutons optionnels, indépendants de `developer_mode`, classés Diagnostic et activés par défaut dans le registre HA : `refresh_system_information` (0x20),
`refresh_tariffs_and_limits` (0x22), `refresh_weekly_schedules` (0x23),
`start_technical_monitoring` (0x24), `resume_normal_operation` (retour).
Une demande cible une nouvelle réception, pas une ancienne valeur en cache.
`Last message` indique progression, résultat complet/partiel et retour normal.
Une demande manuelle présentée sur un 0x21 valide mais encore en cours de
stabilisation est conservée au plus six minutes, à condition que les autres
gardes soient satisfaites. Aucun départ n'a lieu avant trois rapports valides et
le délai ACK ; la validité, le mode, K1, les limites et le transport sont
réévalués avant l'envoi. Une commande utilisateur annule cette demande en attente
ou une reprise sur 0x21 ; elle conserve ses propres gardes d'écriture et aucune
consigne utilisateur n'est mise en file. Une deuxième acquisition concurrente
est refusée. Une perte de communication ou un changement de génération USB
annule la demande en attente.

L'accès direct et le retour neutre ne sont pas garantis. ACK21 depuis 21 peut
conduire à 20, 22 ou 23 ; ACK20, ACK22 et ACK23 sont choisis d'après la page
réellement reçue. Le couple 20 puis 21 est traité après drainage des événements,
avec stabilisation d'une seconde. Six contrôles / six minutes bornent l'accès ;
les livraisons USB conservent 90 s et l'attente de résultat ACK 180 s.

Une demande peut conduire à 24 même si elle vise une autre page. Le départ
exige donc une sortie autorisée et admissible : AIR, `allow_writes`, K1 active,
mode connu, variation de 0,5 °C dans les limites effectives. Sans ces conditions,
la demande est refusée clairement. Le retour K1 automatique n'est pas qualifié
pour AquaAIR ; ses outils développeur et son décodage ECS restent disponibles.

La surveillance reçoit 24 à sa cadence native, sans ACK répété. Sa durée est
bornée par `technical_monitoring_duration` (10 min par défaut, 1–60 min),
mesurée depuis le premier 0x24 valide de la session, pas depuis le bouton.
Le budget de navigation est de six contrôles/six minutes avant 0x24 ; la
surveillance n'est pas interrompue par cette limite une fois 0x24 reçu. Après
la durée choisie, un délai de 90 s est prévu pour amorcer la sortie ; une
transaction K1 déjà engagée et son journal suivent leurs propres gardes de
confirmation et de réconciliation, sans rejeu aveugle.
`Resume normal operation` demande la sortie sans interrompre une transmission.
La durée maximale déclenche une tentative de retour, pas une garantie que la
PAC exécutera la demande. Un retour spontané termine aussi la surveillance.

```yaml
aldes_usb:
  model: AIR
  allow_writes: true
  energy_poll_interval: 15min
  secondary_polling:
    enabled: false
    allow_temporary_setpoint_return: false
  technical_monitoring_duration: 10min
  start_technical_monitoring:
    name: Start technical monitoring
  resume_normal_operation:
    name: Resume normal operation
```

Dans cet exemple quotidien, les demandes nécessitant le retour K1 sont refusées.
Pour une session technique volontaire, autoriser explicitement
`allow_temporary_setpoint_return: true`. Cela autorise la sortie transactionnelle
des demandes ; avec `enabled: false`, aucune excursion périodique n'est lancée.

L'ancien polling reste une option avancée expérimentale avec `enabled: true`,
`technical_interval: 15min` (minimum 5 min), `configuration_interval: 6h`.
Les acquisitions spontanées repoussent leur échéance. À quinze minutes, jusqu'à
96 variations K1 suivies de restauration, soit 192 écritures/jour, sont possibles.
Les rapports initiaux manquants sont réessayés après cet intervalle depuis le
départ précédent ; pas de boucle immédiate.

## Limites et retour transactionnel

Bornes intégrées AIR/AquaAIR : chauffage 16–24 °C, froid 22–31 °C, selon la
[notice Aldes commune](https://assets.aldes.fr/assets/docsFR/t.one-aquaair-t.one-air-notice-d-utilisation.pdf).
Cela ne rend pas réversible un modèle chauffage seul et ne définit aucune borne ECS.

Priorité : dernier ensemble 0x22 cohérent → cache lié au modèle et `pac_identity`
→ bloc local `fallback_temperature_limits` → bornes intégrées. Bloc facultatif :

```yaml
fallback_temperature_limits:
  heating_min: 16
  heating_max: 24
  cooling_min: 22
  cooling_max: 31
```

Ces valeurs servent exclusivement à la validation locale, jamais à une écriture
sur la PAC. Les bornes actives et `Temperature limits source` sont des diagnostics.
Les commandes ordinaires n'attendent pas 0x22. Voir la politique de cache et
l'obligation de changer l'identité déclarée lors d'un remplacement de PAC.

Pour quitter 24, relire K1 dans un 0x24 frais ; privilégier −0,5 °C en chauffage,
+0,5 °C en froid, ou l'autre direction si la borne l'exige. K1 à 16 °C en chauffage
admet donc 16,5 °C. Persister le journal avant transmission, puis confirmer
par un nouveau 21 post-livraison. Restaurer uniquement si la valeur courante
est encore la valeur temporaire et le mode concorde. Une autre valeur observée
est préservée comme modification externe.

Les événements USB arrivés pendant le commit NVS font reporter la soumission
et réévaluer les preuves après drainage. Ils ne sont pas assimilés à un refus
permanent. Les autres refus sont journalisés avec leur raison. Une restauration
déjà engagée avant reboot n'est pas rejouée aveuglément. Une issue incertaine
reste signalée ; vérifier K1 sur l'IHM.

Aucune écriture conditionnelle n'existe : une modification externe pendant
la transmission, ou exactement vers la valeur temporaire, demeure indiscernable.
Le transport USB IRQ sans DMA et la confirmation par readback restent inchangés.

## Validation avant publication

Les tests natifs couvrent gardes, navigation, 0x20 lent, acquisition partielle,
K1 à la borne minimale, événements pendant commit NVS, retour/restauration,
redémarrage et absence de rejeu, surveillance chronométrée/sortie explicite,
limites et politique de données. Les cas YAML et la compilation complètent ces tests.

Sur matériel : qualifier les cinq boutons et leurs messages, la restauration
K1, concurrence externe contrôlée, arrêt de surveillance, NaN immédiat à la
sortie de 24, perte de communication, nouvelle réception et états HA. Les essais
automatiques ont acquis tous les rapports utiles sur AIR ; la nouvelle sortie
transactionnelle K1 n'a pas encore été validée sur matériel. Ne pas annoncer
AquaAIR qualifiée sur cette base. Aucun reset USB n'est utilisé comme retour neutre.

## Refus de départ

`Last message` indique le premier obstacle constaté : autorisation de retour
K1, écritures désactivées, modèle, zone, mode, consigne ou limites, état USB,
persistance, opération concurrente ou stabilisation 0x21. Plusieurs conditions
peuvent être fausses simultanément ; corriger la première ne garantit pas que
les autres soient satisfaites. `Writes available` vérifie l'aptitude d'écriture,
tandis que le départ d'une acquisition exige aussi trois rapports 0x21 valides.

Les limites intégrées sont disponibles sans acquisition 0x22 préalable : un
0x22 valide ou un cache identifié peut les remplacer. À 16 °C en chauffage,
le choix de secours est +0,5 °C si les limites effectives l'autorisent. La
sortie de 0x24 exige ensuite un 0x24 frais : c'est une preuve requise au retour,
pas une donnée secondaire exigée au départ. `enabled: false` interdit le
polling technique périodique ; `allow_temporary_setpoint_return` contrôle
séparément l'autorisation nécessaire aux excursions manuelles.
