# Projet : mode OFF individuel des zones

## Limite des modes dynamiques dans l'intégration native

Vérification du 27 novembre 2026 sur ESPHome 2026.11.0 installé :
`APIConnection::try_send_climate_info` place `supported_modes` dans
`ListEntitiesClimateResponse`, tandis que `try_send_climate_state` publie
le mode courant et les températures sans nouvelle liste de modes. Une
publication d'état ne suffit donc pas à actualiser les capacités sur le client.
Dans le [code de l'intégration native Home Assistant](https://github.com/home-assistant/core/blob/dev/homeassistant/components/esphome/climate.py),
`_attr_hvac_modes` est construit à partir de `ClimateInfo.supported_modes` dans
`_on_static_info_update`, pas à partir du `ClimateState` reçu régulièrement.
Le code HA consulté est identifié par le blob
`5154e660e409bddec84daf2a4c7a2765c0b3906f` ; la version effective de HA n'a
pas été inspectée. Le code local ESPHome a été lu dans le conteneur existant.

Une implémentation qui ne modifierait que `traits()` peut changer les
capacités recalculées et la validation locale, mais ne garantit pas une
actualisation de la liste déjà affichée par HA à chaque changement global.
Au démarrage ou à une reconnexion, annoncer uniquement le mode alors observé
peut aussi laisser durablement l'interface avec une liste incomplète si le
mode change ensuite. Forcer des reconnexions de tous les clients ou dépendre
d'un rechargement HA introduirait d'autres effets non demandés.

**Alternative retenue :** annoncer de façon stable OFF, HEAT et COOL via
l'API native, puis refuser côté composant toute demande HEAT/COOL ne
correspondant pas au mode global actuellement observé. Par conséquent, HA
peut encore proposer COOL en chauffage ou HEAT en refroidissement ; ces
boutons ne modifient ni la zone ni le mode global. En arrêt global, seul OFF
peut avoir un effet ; les deux modes actifs sont refusés. Le filtre visuel
demandé n'est pas réalisable de façon fiable avec cette seule API d'état,
et n'est pas revendiqué comme satisfait. Un changement à l'intégration
native ou une interface HA distincte serait nécessaire pour une liste
visuellement dynamique, à vérifier sur la version effectivement installée.

Le mode OFF individuel est intégré aux Climate standards. Sur cette
installation, une consigne `0 °C` est utilisée quotidiennement par Modbus pour
arrêter individuellement les thermostats installés. L'écriture USB de zéro et
la restauration ont été validées sur K1 en chauffage, y compris après un
redémarrage logiciel, avec confirmation Modbus. Les autres zones, le
refroidissement et les autres installations restent à valider. Une
lecture nulle n'atteste pas non plus de la position physique d'une bouche.

## État avant implémentation

- `ZoneClimate::traits()` n'annonce aucun mode sélectionnable ; `control()`
  rejette les demandes de mode. `observed()` traduit seulement le mode Air
  global et publie une cible inconnue pour zéro et les valeurs >3500.
- `setpoint_command()` n'accepte que les températures dans les bornes normales
  et sur la grille de 0,5 °C. Le constructeur expérimental K6 sait produire
  zéro, mais il concerne une zone non installée : ce n'est pas une validation
  de la commande sur une zone installée.
- Les écritures normales passent par un unique `Session::begin()`, la
  livraison USB, puis une relecture `0x21` plus récente et correspondante.
  `ControlDisplay` fournit une publication optimiste et un rollback. Son cache
  ne garde que les consignes non nulles : il ne distingue pas le dernier zéro
  confirmé d'une ancienne valeur et ne survit pas au redémarrage.
- Chaque rapport `0x21` valide fournit les six consignes et le mode Air global.
  Il permet de constater une modification externe, sous réserve de la fraîcheur
  et de la validité de la trame. `0x24` n'est pas une source fiable pour toutes
  les zones et ne doit pas servir à remplir la mémoire persistante.

## Sémantique proposée

| Rapport `0x21` valide | Mode Climate affiché | Cible affichée | Comportement |
|---|---|---|---|
| Consigne zone = 0 | OFF | Dernière consigne confirmée connue si exploitable, sinon inconnue ; jamais 0 comme température | Arrêt individuel constaté, même si le mode global est actif. |
| Consigne non nulle valide, Air chauffage | HEAT | Consigne réellement lue | Zone active ; la cible est mémorisable. |
| Consigne non nulle valide, Air climatisation | COOL | Consigne réellement lue | Zone active ; la cible est mémorisable. |
| Consigne non nulle valide, Air global OFF | OFF | Consigne réellement lue | OFF reflète ici l'arrêt global ; ne pas déduire que la zone est individuellement arrêtée. |
| Consigne `FFFF` ou hors domaine reconnu, mode Air invalide ou rapport périmé | Indisponible / inconnu selon le cas | Inconnue si nécessaire | Ne pas interpréter comme un zéro ou mémoriser la valeur. |

Le `Climate` ne possède qu'un mode OFF : global OFF et zone à zéro peuvent
donc produire le même affichage tout en représentant des situations distinctes.
La décision de restauration doit utiliser la **consigne brute confirmée**,
pas le seul mode Climate affiché. Si le mode global change alors que la zone
vaut zéro, le Climate reste OFF et **aucune commande n'est envoyée**.

Pour que Home Assistant puisse réellement envoyer un mode, les traits doivent
annoncer OFF et les modes actifs autorisés. ESPHome valide les appels Climate
contre ces traits avant `control()`. Proposer OFF, HEAT et COOL, avec ces règles :

- OFF sur une zone non nulle envoie une commande spéciale zéro ; OFF sur une
  zone déjà confirmée à zéro est idempotent et ne transmet rien.
- HEAT ou COOL sur une zone à zéro restaure sa consigne confirmée, seulement
  si le mode Air global observé est déjà de la famille demandée. Une demande
  incompatible, ou un mode global OFF/inconnu, est refusée explicitement ;
  elle ne change pas le mode global. Sur une zone déjà non nulle, une demande
  compatible ne retransmet rien. HEAT/COOL sont des commandes de réactivation
  locales, pas des commandes du mode global.
- Un changement de température reçu alors que la zone est OFF doit avoir une
  règle explicite : proposer de le refuser avec une indication claire et de
  demander d'abord la réactivation, plutôt que d'envoyer silencieusement une
  valeur non nulle ou de modifier une préférence non confirmée. Les limites
  visuelles restent celles d'une régulation normale ; zéro n'est pas offert
  comme température cible.
- Pour un appel combinant mode et température, effectuer **au plus une**
  transaction. OFF + température est refusé ; réactivation + température est
  également refusée dans la première version pour éviter de substituer une
  valeur non confirmée à la restauration. Les appels incompatibles ou concurrents
  ne doivent pas publier un succès optimiste.

Les traits OFF/HEAT/COOL peuvent laisser croire que le Climate commande la
PAC globale ; le libellé et la documentation doivent expliciter cette limite.
La disponibilité des modes et les appels groupés doivent être vérifiés dans
Home Assistant avec la version d'ESPHome installée avant déploiement.

## Préférences et choix de restauration

Utiliser les préférences ESPHome, avec une clé stable et distincte par instance
de passerelle et par zone, dérivée d'une identité persistante de l'entité et
d'un espace de noms réservé à cette fonctionnalité. Ne pas réutiliser les clés
des Climate ESPHome ni celles du budget NVS de récupération. Enregistrer une
structure versionnée, de taille et plages vérifiées, en entiers de centièmes ;
une valeur absente, corrompue ou hors plage est invalide. Prévoir migration ou
rejet explicite d'une version inconnue. Ne jamais envoyer de commande au
chargement d'une préférence ou au redémarrage.

Le choix minimal proposé est **une dernière consigne non nulle par zone**, sans
deux mémoires chauffage/climatisation dans cette première version. Le rapport
ne prouve pas que la PAC conserve deux consignes distinctes, et dupliquer une
valeur au moment d'un changement global créerait de faux historiques. Lors de
la restauration, vérifier la valeur contre les limites en vigueur et la grille
acceptée pour le mode global actuel ; ne pas l'arrondir, la tronquer ni la
remplacer automatiquement. Si elle est absente ou incompatible, refuser la
réactivation et expliquer qu'une consigne valide doit d'abord être obtenue ;
ne pas inventer 18 °C. Dans la première version, l'utilisateur peut établir une
consigne non nulle par une autre interface, puis laisser une lecture `0x21`
valide la mémoriser. Une voie HA permettant de choisir une première cible depuis
OFF reste une amélioration à concevoir séparément : elle ne doit pas modifier
la signification de « restaurer la dernière consigne confirmée ».

Une mémoire distincte chaud/froid serait pertinente si l'on observe des
consignes différentes attribuables à ces deux modes et si l'interface permet de
les configurer clairement. Elle impose de définir une première activation sans
historique pour la famille courante et de ne pas affecter à chaud ou froid une
observation faite lorsque Air est OFF. Ne pas la déduire d'une seule consigne
PAC partagée. Si retenue plus tard, versionner la structure et traiter la
migration sans copier silencieusement une valeur dans les deux familles.

Ne mettre à jour la mémoire que depuis des **rapports `0x21` complets et
valides réellement reçus**, jamais depuis l'affichage optimiste, une commande
soumise, une livraison USB ou un rapport expiré. Une consigne non nulle lue
hors transaction est une observation de la PAC, y compris après un changement
IHM, thermostat ou Modbus ; sa provenance exacte n'est pas identifiable par
la trame seule. Pendant une écriture concernant cette zone, différer toute
persistance de la zone jusqu'à l'issue de la transaction : une relecture
correspondante après livraison confirme la nouvelle valeur ; en cas d'échec,
timeout ou valeur différente, conserver la dernière observation réelle valable
pour le rollback et ne jamais enregistrer la demande optimiste comme confirmée.
Définir et tester la prise en compte d'un changement externe réellement observé
pendant cette fenêtre après la fin de la transaction, sans le confondre avec
une confirmation de la commande.

Écrire les préférences uniquement lorsque la valeur confirmée change. Le
`save()` ESPHome peut être différé par sa politique de synchronisation flash :
ne pas promettre une persistance instantanée après coupure brutale. Vérifier
les retours d'erreur et la politique de flush choisie, puis tester redémarrage
normal, coupure avant/après synchronisation et mémoire invalide. Éviter une
écriture flash à chaque publication inchangée ; isoler ce stockage du budget
de sécurité existant.

## Implémentation

1. Ajouter un constructeur de commande **spécifique OFF de zone** produisant
   zéro avec le masque existant, sans élargir `setpoint_command()` aux
   températures normales nulles. Préserver les champs des autres zones et
   le mode global, les bornes de zone et le checksum.
2. Ajouter la mémoire persistante et mettre à jour ses valeurs au point de
   réception des `0x21` valides, avant toute projection optimiste ; séparer
   valeur réelle, valeur mémorisée et valeur affichée.
3. Adapter les traits, le traitement des appels et l'affichage Climate selon
   le tableau, sans générer de commande lors des changements externes ou du
   mode global. Le rollback doit représenter un zéro réel comme OFF, au lieu
   de réutiliser aveuglément la dernière consigne non nulle de `ControlDisplay`.
4. Réutiliser la file **à une seule transaction**, `writes_available_`,
   `Session::begin`, TX_DONE, `matches()` et les deadlines : aucun envoi ou
   rejeu automatique. Les commandes pendant une indisponibilité continuent
   d'être refusées ; leur mise en attente est un chantier séparé du TODO.
5. L'option expérimentale a été supprimée après la validation locale de K1.
   Pour les variantes non encore testées, relever les consignes des autres
   zones et vérifier la relecture, le thermostat et le mode global.

## Tests à prévoir

- Masques et checksums du zéro pour K1–K6 ; refus zéro en consigne normale ;
  autres zones, mode global et vingt octets conservés selon le modèle d'écriture.
- Traits Climate, OFF/HEAT/COOL, global OFF, demande incompatible, appel groupé,
  zones déjà arrêtées et autres zones inchangées ; zéro jamais affiché comme
  cible thermique ni déduit du mode global.
- Publication optimiste OFF et restauration, relecture correspondante après
  TX_DONE, mismatch, hybride/checksum invalide, expiration, refus concurrent,
  erreur de transport et rollback vers la **dernière observation réelle**,
  y compris zéro ; aucune commande rejouée.
- Changement externe de consigne et passage externe à zéro ; changement du
  mode global alors qu'une zone est à zéro ; aucune réactivation automatique.
- Six mémoires indépendantes, redémarrage, valeur absente/corrompue/hors plage,
  limites chaud/froid différentes, changements de limites et de mode, grille
  invalide, écriture/synchronisation échouée et usure limitée aux changements.
- Aucun stockage de l'optimiste ni d'une trame invalide, prise en compte d'une
  observation externe après transaction, collisions de clés et coexistence
  avec le stockage Climate et le budget NVS. Vérifier l'intégration HA réelle
  des traits et des appels OFF/HEAT/COOL avant toute généralisation.
