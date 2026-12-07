# PlayGuard et Home Assistant

[English](home-assistant.md) · **Français**

PlayGuard peut publier l'état du contrôle parental de la console et son temps
de jeu sur un broker MQTT, et recevoir des ordres par lui. Home Assistant
affiche alors la console comme un appareil (limites, temps restant, temps de
jeu par jeu, heure du coucher, restrictions) et peut changer les limites,
ajouter du temps ou verrouiller la console depuis un tableau de bord ou une
automatisation. Le lien est **facultatif et désactivé par défaut**, reste sur
votre réseau local et fonctionne avec n'importe quel broker MQTT ; l'application
Mosquitto de Home Assistant est le plus simple.

> [!NOTE]
> Seul, le lien fonctionne **tant que PlayGuard est ouvert** sur la console :
> les ordres envoyés quand il est fermé ou que la console est en veille
> attendent sur le broker et sont exécutés à la prochaine ouverture de
> PlayGuard. L'**agent** facultatif le garde en permanence
> ([plus bas](#garder-le-lien-quand-playguard-est-fermé)).

## Ce qu'il faut

- Home Assistant **2026.5 ou plus récent** (les entités `time` du coucher : un
  plus ancien refuse tout l'appareil), avec l'intégration **MQTT** configurée, et un broker : le
  application **Mosquitto broker** (Paramètres › Applications ; un module complémentaire dans un Home Assistant plus ancien) ou tout
  autre broker MQTT, en version 5.0 ou 3.1.1 (EMQX, HiveMQ, NanoMQ, VerneMQ…) :
  *Réglages du broker › Version de MQTT* est automatique (5.0, sinon 3.1.1).
- Un utilisateur du broker pour PlayGuard. Avec l'application Mosquitto, tout
  utilisateur de Home Assistant peut se connecter : créez-en un nommé
  `playguard` (Paramètres › Personnes › Utilisateurs, « connexion depuis le
  réseau local uniquement »), ou ajoutez un identifiant dans la configuration
  de l'application.
- La console sur le même réseau que le broker, avec une version de PlayGuard
  qui a *Console › Accès à distance*.

## Le configurer sur la console

1. Ouvrez PlayGuard › **Console › Accès à distance › Réglages du broker** :
   l'écran est partagé avec les autres homebrews Boréale, qui lisent les
   mêmes réglages.
2. **Adresse du broker** : l'adresse IP ou le nom de la machine du broker
   (celle de Home Assistant, pour l'application). **Port** : 1883 (8883 pour
   TLS : activez aussi *Connexion sécurisée (TLS)*).
3. **Utilisateur** et **Mot de passe** : l'utilisateur du broker créé plus
   haut. Un broker qui accepte les clients anonymes : *Utilisateur › Se
   connecter sans nom d'utilisateur*.
4. **Nom de la console** : le nom de l'appareil dans Home Assistant (*Salon*,
   *Switch de Léa*…). Laissé vide, c'est le surnom de la console (Paramètres
   de la console › Console › Surnom), ou *Nintendo Switch* quand *Publier les
   versions et le matériel* est désactivé.
5. Activez **Se connecter au broker**. La console reçoit un identifiant
   aléatoire (8 caractères, jamais le numéro de série), et **État** (de retour
   sur *Accès à distance*) affiche *En ligne* en quelques secondes.

Changer l'un de ces réglages demande le code PIN quand *Sécurité › Protéger PlayGuard par le
code PIN* vaut *Avant un changement* : le lien peut modifier la console.

## Garder le lien quand PlayGuard est fermé

L'**agent** est un petit module facultatif en arrière-plan (un sysmodule
Atmosphère, [`sysmodule/agent`](https://github.com/boreale-labs/boreale-link/blob/main/agent/README.md)) qui tient le
même lien quand PlayGuard est fermé, avec les mêmes réglages :

1. PlayGuard › **Boréale › Modules facultatifs › Agent Boréale ›
   Installer** (PlayGuard le contient ; ou extrayez `boreale-link.zip` de
   la release à la racine de la carte SD). Il démarre aussitôt, puis à chaque
   démarrage.
2. Rien d'autre à régler : il lit *Accès à distance*. Son **État** affiche
   alors *En ligne · par l'agent*.
3. Après une mise à jour de PlayGuard, il propose de mettre l'agent à jour au
   démarrage ; l'agent précédent est remis si le nouveau ne répond pas.

Quand PlayGuard est ouvert, l'agent reste le seul client MQTT de la console
(Home Assistant ne la voit jamais hors ligne) ; PlayGuard lui passe ce qu'il
lit et exécute les ordres, avec sa confirmation, sa vérification du code PIN
et son historique habituels. Quand PlayGuard est fermé, l'agent lit la console
lui-même toutes les `poll_s` secondes et n'exécute les ordres **qu'avec
*Les exécuter aussitôt*** : avec *Demander sur la console*, ils attendent
PlayGuard. Il ne change rien quand PlayGuard était en mode lecture seule ou
après une mise à jour du système que PlayGuard n'a pas encore vérifiée. Ce
qu'il a changé apparaît dans l'historique des changements de PlayGuard, avec
son heure, à la prochaine ouverture de PlayGuard.

## Ce qui apparaît dans Home Assistant

Paramètres › Appareils et services › MQTT : un appareil au nom de la console,
créé par la découverte MQTT (désactivez *Créer l'appareil dans Home
Assistant* pour gérer les topics vous-même). C'est la console telle que
Nintendo la nomme, son modèle (*Nintendo Switch – OLED Model*, HEG-001) et son
système comme firmware (*23.0.1 · Atmosphère 1.12.1*) ; PlayGuard en est
l'origine.

| Type | Entités |
|---|---|
| Capteurs | Temps de jeu aujourd'hui (le journal de jeu : chaque jeu, avec ou sans limite), Temps d'écran utilisé (le décompte du minuteur, désactivé), Temps d'écran restant, Temps d'écran prolongé, En cours de jeu (inconnu tant que PlayGuard est ouvert : personne ne joue alors), Âge de classification, Firmware, Atmosphère, Dernier ordre |
| Capteurs binaires | Contrôle parental configuré, Code PIN défini, Appli mobile liée, Minuteur, Jeu bloqué (son *reason* : `limit` ou `bedtime`), Horloge réseau exacte |
| Verrou | Contrôle parental : verrouillé tant qu'il s'applique ; déverrouillez-le pour le suspendre (avec *Les ordres peuvent changer le temps de jeu* activé), verrouillez-le pour le réactiver |
| Nombres | Limite dimanche … samedi (désactivées), Limite tous les jours, Temps d'écran max aujourd'hui (0 à 1440 minutes ; 1440 = pas de limite) |
| Heures | Coucher, Lever |
| Interrupteurs | Bloquer tous les jeux, Alarme « temps écoulé », Alarme du coucher, Mode VR restreint, Publication sur les réseaux sociaux restreinte, Communication restreinte |
| Sélecteurs | Niveau de restriction (*unrestricted* : sans restriction, young child, child, teen, custom), Profil (vos profils enregistrés) |
| Boutons | Synchroniser maintenant, Temps en plus +15 / +30 min / +1 h, Fin du jeu pour aujourd'hui, Supprimer la limite, Exporter un rapport de diagnostic |
| Événement | Événements : chaque ordre exécuté, refusé (avec la raison) ou mis en attente de la console ; et, venant de l'agent, ce que la console fait d'elle-même : un jeu lancé ou arrêté, 10 minutes restantes sur la limite du jour, les jeux bloqués (la limite ou le coucher) |
| La console | Modèle, Surnom de la console, Région, hekate, Système (sysMMC / emuMMC), PRODINFO masqué, Numéro de série (désactivé, voir plus bas), Espace libre et taille de la carte SD, Espace libre et taille du stockage interne, Batterie, En charge, Sur le dock, Température, Connexion, Adresse IP, Signal Wi-Fi, Réseau Wi-Fi (désactivé), Dernier démarrage |
| Jeux | Jeux installés, Temps de jeu (depuis toujours), Comptes utilisateurs ; l'intégration ci-dessous liste chaque jeu sur *Jeux installés*, avec son temps de jeu, et garde l'historique de chacun dans une statistique à long terme |

Ce qu'un tableau de bord utilise est activé ; le reste est désactivé dans Home
Assistant jusqu'à ce que vous l'activiez, sur la page de l'appareil (*entités
non affichées*) : Temps d'écran utilisé (celui du minuteur), la limite de
chaque jour, Âge de classification, Dernier ordre, Horloge réseau exacte, Exporter un rapport de
diagnostic, Comptes utilisateurs, et celles de la console sauf l'espace libre,
Batterie, En charge et Sur le dock.

**Données publiées** (*Accès à distance › Données publiées*, derrière le
code PIN) : le contrôle parental et le minuteur le sont toujours ; le temps de
jeu, les jeux, les icônes des jeux, l'état de la console (batterie, stockage, dock), le réseau
(adresse IP, Wi-Fi), les versions et le matériel (modèle, firmware,
Atmosphère) et les rapports de diagnostic ont chacun leur interrupteur,
tous activés par défaut. Ce que vous désactivez est effacé du
broker et ses entités quittent Home Assistant (l'intégration ci-dessous
suit aussi) ; réactivé, elles reviennent.

Les entités de la console lisent `boreale/<id>/system`, que l'agent tient à
jour quand PlayGuard est fermé ; celles des jeux lisent
`boreale/<id>/playguard/games`, que PlayGuard publie après chaque lecture du journal
de jeu. L'icône de chaque jeu (installé ou joué) va
sur `boreale/<id>/icon/<id du jeu>`, envoyée une fois par PlayGuard quand
il est ouvert et le lien en ligne ; l'agent ajoute celle du jeu en cours
quand PlayGuard l'a lue sans l'envoyer. Un jeu installé depuis la dernière
ouverture de PlayGuard a son icône à la prochaine. Seuls les jeux sont
listés (leurs noms, icônes, temps de jeu par jeu) : un homebrew (un forwarder
du menu HOME, celui de PlayGuard ou un autre) compte dans le temps de jeu en un
seul total, les homebrews et les forwarders en nombres dans le document des
jeux, et celui au premier plan est nommé dans *En cours de jeu*, jeu ou
homebrew. **Le numéro de série** n'est publié qu'une fois *Accès à distance ›
Données publiées › Publier le numéro de série* activé (activé par défaut) : il part alors vers
le broker, et jamais dans un rapport. Sur une console dont le PRODINFO est
masqué, c'est le vrai, tiré de la sauvegarde qu'Atmosphère en garde sur la
carte SD. Son entité, et le nom du réseau Wi-Fi, sont désactivés dans Home
Assistant jusqu'à ce que vous les activiez.

Les entités portent pour l'instant leurs noms anglais (*Used screen time*,
*Limit Monday*…), ceux de l'intégration *Nintendo Switch Parental Controls*
de Home Assistant quand le sens est le même ; renommez-les dans Home Assistant
si besoin. Celles qui changent le minuteur n'apparaissent qu'une fois *Les
ordres peuvent changer le temps de jeu* activé (plus bas), et disparaissent
quand il est désactivé.

Les chiffres du journal de jeu (temps par jeu aujourd'hui, les 7 derniers
jours, les jours terminés) sont aussi sur le broker
(`boreale/<id>/playguard/activity`, `…/week`, `…/activity/<date>`), pour vos propres
modèles ou l'intégration ci-dessous.

## L'intégration PlayGuard (facultative)

L'[intégration PlayGuard](https://github.com/boreale-labs/boreale-ha), un dépôt
personnalisé de la Marketplace de Home Assistant, remplace l'appareil MQTT de la console par les mêmes
entités et ajoute : *En ligne*, *Agent actif*, *Vu pour la dernière fois*,
*Temps de jeu cette semaine*, *Fin de partie prévue*, *Activité*, *Homebrews*
et *Forwarders* ; les noms des jeux ; le temps de jeu de chaque compte
aujourd'hui et cette semaine ; les parties dans un calendrier ; l'icône du jeu
en cours ; une entité de mise à jour *PlayGuard* (la version de la console
face à la dernière release de PlayGuard) ; les statistiques à long terme ; des
actions ; une entité d'événement pour chaque ordre traité ; ses propres
déclencheurs et conditions dans l'éditeur d'automatisations ; Assist (le temps
de jeu du jour, du temps en plus, plus de jeu aujourd'hui, à la voix ou par
écrit) ; des blueprints prêts à l'emploi ; des corrections ; en 14 langues.
Son
[README](https://github.com/boreale-labs/boreale-ha/blob/main/README.fr.md) les
détaille. Elle demande Home Assistant 2026.11 ou plus récent, qui a la
Marketplace intégrée (*Paramètres › Marketplace*) ; HACS, qu'elle a remplacé,
n'est plus nécessaire.

[![Ouvrez votre instance Home Assistant et ouvrez un dépôt dans la Marketplace.](https://my.home-assistant.io/badges/marketplace_repository.svg)](https://my.home-assistant.io/redirect/marketplace_repository/?owner=JigSawFr&repository=boreale-ha&category=integration)
[![Ouvrez votre instance Home Assistant et commencez à configurer une nouvelle intégration.](https://my.home-assistant.io/badges/config_flow_start.svg)](https://my.home-assistant.io/redirect/config_flow_start/?domain=boreale)

Depuis la console : **Accès à distance › Home Assistant › Connecter à Home Assistant ›**
(sous l'interrupteur *Créer l'appareil dans Home Assistant*) affiche les deux mêmes liens en QR codes, pour
un téléphone où Home Assistant s'ouvre (My Home Assistant demande une fois son
adresse). Le premier ouvre le dépôt dans la Marketplace : *Installer* ; la console
apparaît alors d'elle-même dans *Paramètres › Appareils et services*. Le second l'ajoute à la main sinon,
avec l'identifiant de la console affiché dessous.

Une fois installée, l'intégration indique à la console la version qui tourne
(retenue sur `boreale/<id>/integration`, à chaque démarrage de Home
Assistant) : la ligne garde son nom et n'en dit rien tant qu'une version plus
récente n'existe pas. PlayGuard cherche la dernière version de l'intégration avec ses
propres mises à jour (*Rechercher les mises à jour chaque jour*, ou
*Rechercher les mises à jour* dans À propos) ; une version plus récente est
dans la cloche des notifications et sur cette ligne (*0.1.0 · 0.2.0
disponible*). *Nouveautés* montre ce qui a changé depuis la version installée
et le QR code qui ouvre l'intégration dans la Marketplace : *Mettre à jour*, puis
redémarrez Home Assistant. Rien ne passe par Internet pour elle tant que
l'intégration n'est pas installée.

## Les ordres

**Ordres reçus** règle ce que fait PlayGuard d'un ordre :

- **Demander sur la console** (par défaut) : la console affiche l'ordre et
  demande avant de l'exécuter. Personne devant la console, rien ne se passe ;
  l'ordre attend.
- **Les exécuter aussitôt** : aucune question, et pas de code PIN demandé pour
  l'ordre (le broker a déjà vérifié qui l'envoie).
- **Les refuser** : Home Assistant ne fait que regarder.

**Les ordres peuvent changer le temps de jeu** est activé par défaut. Sans
lui (désactivé), le lien peut observer, reverrouiller la console et changer les
restrictions, mais pas les limites, l'heure du coucher ni le temps en plus.
Avec lui, un ordre se passe exactement comme un changement fait sur la
console : quand le minuteur décompte, PlayGuard déverrouille un instant le
contrôle parental avec le code PIN enregistré, écrit, puis reverrouille.

Avec *Sécurité › Contrôle parental en pause dans PlayGuard* activé, le
contrôle parental est en pause pendant que vous êtes dans PlayGuard : Home
Assistant voit toujours la console telle qu'elle est pour l'enfant.
*Déverrouillé* activé à ce moment-là garde ce déverrouillage une fois PlayGuard
quitté ; *Réactiver le contrôle parental* met fin à la pause, comme sur la
console.

Chaque ordre figure dans l'historique (*Historique › Historique des modifications*,
« Lien à distance »). Certaines choses ne sont **jamais** possibles par le
lien : supprimer le contrôle parental, délier l'appli mobile, et lire, définir
ou changer le code PIN. Le mode lecture seule (un firmware que PlayGuard ne
connaît pas encore) refuse tous les ordres.

## Exemples

Un bouton de tableau de bord qui donne 30 minutes de plus :

```yaml
type: button
name: +30 min
icon: mdi:timer-plus-outline
tap_action:
  action: perform-action
  perform_action: button.press
  target:
    entity_id: button.salon_extra_time_30_min
```

Les limites du week-end le vendredi soir :

```yaml
alias: Limites du week-end
triggers:
  - trigger: time
    at: "18:00:00"
conditions:
  - condition: time
    weekday: [fri]
actions:
  - action: number.set_value
    target:
      entity_id: [number.salon_limit_saturday, number.salon_limit_sunday]
    data:
      value: 180
```

Une notification quand un ordre est refusé :

```yaml
alias: Ordre PlayGuard refusé
triggers:
  - trigger: state
    entity_id: event.salon_events
conditions:
  - condition: template
    value_template: "{{ trigger.to_state.attributes.event_type == 'command_rejected' }}"
actions:
  - action: notify.notify
    data:
      message: "PlayGuard a refusé {{ trigger.to_state.attributes.entity }} : {{ trigger.to_state.attributes.reason }}"
```

Une notification 10 minutes avant la fin de la limite du jour, avec un bouton
qui ajoute un quart d'heure (l'agent envoie `time_warning` pendant une partie ;
*Les ordres peuvent changer le temps de jeu* activé pour le bouton) :

```yaml
alias: PlayGuard plus que 10 minutes
triggers:
  - trigger: state
    entity_id: event.salon_events
conditions:
  - condition: template
    value_template: "{{ trigger.to_state.attributes.event_type == 'time_warning' }}"
actions:
  - action: notify.mobile_app_mon_telephone
    data:
      message: "Plus que {{ trigger.to_state.attributes.minutes_left }} minutes de jeu"
      data:
        actions:
          - action: PLAYGUARD_EXTRA_15
            title: +15 min
  - wait_for_trigger:
      - trigger: event
        event_type: mobile_app_notification_action
        event_data:
          action: PLAYGUARD_EXTRA_15
    timeout: "00:10:00"
    continue_on_timeout: false
  - action: button.press
    target:
      entity_id: button.salon_extra_time_15_min
```

Les identifiants d'entités dépendent du nom de la console ; vérifiez-les sur
la page de l'appareil.

## Sécurité

- Donnez à PlayGuard **un utilisateur du broker qui lui est propre**. Avec un
  Mosquitto classique, une liste d'accès peut le limiter à ses topics :

  ```
  user playguard
  topic readwrite boreale/#
  topic readwrite homeassistant/device/#
  topic read homeassistant/status
  ```

  Les topics étaient sous `playguard/` avant l'arbre commun de Boréale :
  une liste d'accès écrite alors a besoin de `boreale/#`, et garde
  `playguard/#` et `homeassistant/device/#` jusqu'à ce que la console ait
  effacé ses anciens topics (à sa première connexion après la mise à jour).

- Quiconque peut publier sur `boreale/<id>/playguard/…/set` peut envoyer des ordres.
  Gardez le broker sur votre réseau local, et laissez *Les ordres peuvent
  changer le temps de jeu* désactivé si vous n'en avez pas besoin.
- Les réglages du broker, mot de passe compris, sont dans
  `sd:/config/boreale/link.conf` (partagé avec les autres homebrews de
  Boréale), ceux de PlayGuard dans `sd:/config/playguard/sync.conf`, en
  clair. Aucun de ces fichiers n'est jamais dans un rapport de diagnostic ni
  dans un envoi en ligne ; la section *Remote link* du
  rapport ne contient que les interrupteurs et les compteurs.
- **TLS** : port 8883 et *Connexion sécurisée (TLS)*. La console vérifie le
  certificat du broker avec son propre magasin de certificats ; pour une
  autorité de certification privée, copiez son fichier PEM sur la carte SD et
  ajoutez `ca_file=/config/playguard/sync/ca.pem` dans `link.conf`. TLS n'a
  pas encore été essayé sur une console.

- **sysMMC et emuMMC** : les deux utilisent les mêmes réglages (réglés une
  fois), mais chacun a son propre contrôle parental, donc chacun est un
  appareil distinct dans Home Assistant : l'identifiant de l'emuMMC diffère de
  celui de la console par son premier chiffre (*Accès à distance ›
  Identifiant de la console* montre celui utilisé) et son nom se termine par
  *(emuMMC)*. Un ordre n'atteint que le système auquel il a été envoyé, quand
  ce système démarre.

## Quand la connexion échoue

*Accès à distance › État* dit pourquoi, et *Journal* ouvre un écran avec les dernières
lignes (en anglais), les plus récentes en haut (chacune avec son heure ; filtre par
application, lien ou boucle ; une ligne ambre est un arrêt de la boucle de l'agent ;
export sur la carte SD) :

| État | À vérifier |
|---|---|
| *Incomplet : l'adresse du broker manque* | Renseignez *Adresse du broker* (*Réglages du broker*). |
| *Non connecté : cannot find …* | Le nom n'est pas résolu : utilisez l'adresse IP. |
| *Non connecté : connect: Connection refused* / *no answer from the broker* | Mauvaise adresse ou mauvais port, broker arrêté, ou pare-feu. |
| *Non connecté : the broker refused the connection: bad user name or password* | Le nom d'utilisateur ou le mot de passe. |
| *Non connecté : the broker refused a subscription* | La liste d'accès de l'utilisateur (plus haut). |
| *Non connecté : the broker does not speak this MQTT version* | *Version de MQTT* est réglée sur une version que le broker refuse : remettez *Automatique*. |
| *Non connecté : the broker does not keep retained messages* | Le broker (5.0) dit ne pas garder les messages retenus ; le lien en a besoin : activez-les dans ses réglages. |

La console réessaie d'elle-même : après 5 secondes, puis deux fois plus
longtemps à chaque fois, jusqu'à 5 minutes. *Synchroniser maintenant* republie
tout aussitôt.

## Sous le capot

Les topics, les documents, les ordres et leurs bornes, et chaque clé de
`sync.conf` sont dans [`sync-protocol.md`](sync-protocol.md) ; la conception
et ses raisons dans [`sync-design.md`](sync-design.md).
