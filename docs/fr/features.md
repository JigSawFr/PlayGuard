<!-- translated from docs/features.md, sha256 3dfefa80a8e1 -->
# Fonctions

Ce que fait chaque onglet, comment PlayGuard écrit sans risque, et ce que la console compte comme temps de jeu. Nouveau sur PlayGuard ? Commencez par la [prise en main](getting-started.md). Retour au [README](../../README.md).

<!-- github-only: the website shows each language's screenshots, in the page's theme -->

Les captures montrent le thème sombre, celui par défaut (en anglais).

| Aujourd'hui | Console |
|---|---|
| ![Aujourd'hui](../../images/screenshots/dashboard.png) | ![Console](../../images/screenshots/console.png) |
| **Temps de jeu** | **Temps de jeu › un jour en modification** |
| ![Temps de jeu](../../images/screenshots/play_timer.png) | ![Un jour en modification](../../images/screenshots/per_day.png) |
| **Activité** | **Un jeu** |
| ![Activité](../../images/screenshots/activity.png) | ![Un jeu](../../images/screenshots/activity_game.png) |
| **Restrictions** | **Temps de jeu › Horloge réseau** |
| ![Restrictions](../../images/screenshots/restrictions.png) | ![Horloge réseau](../../images/screenshots/clock.png) |
| **Sécurité** | **Préférences** |
| ![Sécurité](../../images/screenshots/security.png) | ![Préférences](../../images/screenshots/preferences.png) |

## Commandes

| Bouton | Ce qu'il fait |
|---|---|
| ↑/↓ | Déplacer |
| Ⓐ | Valider |
| Ⓑ | Retour ou annuler (deux fois sur la barre latérale pour quitter) |
| Ⓧ | Actualiser (sur les onglets qui relisent la console) |
| Ⓨ | Notifications, depuis n'importe quel onglet |
| **−** | Langue et thème, depuis n'importe quel onglet (dans le pied de page, laissé de côté en premier quand les touches d'un écran ont besoin de la place) |
| **+** | Enregistre les limites par jour (et la semaine modifiée dans *Temps de jeu*) |
| **ZR** | *Annuler*, pendant quelques secondes après l'enregistrement d'une modification |

L'application est organisée en onglets, comme les paramètres de la console ; chacun a sa section ci-dessous.

- **Ce qui a échoué est dit dans une boîte de dialogue, ce qui a réussi dans une notification.** Un dialogue ne dit que ce qui s'applique à cette console maintenant : que le jeu en cours serait suspendu, seulement quand un jeu est ouvert ; que l'application compagnon pourrait écraser une modification, seulement quand elle est associée et peut se synchroniser.
- **L'en-tête** indique, sur chaque onglet, que le contrôle parental est déverrouillé temporairement (sa pastille), et que l'application est en lecture seule (sa pastille dit alors *Lecture seule*, les actions qui écriraient sont grisées et refusées en disant où la désactiver) ; la toucher mène là où on l'annule (*Aujourd'hui › Réactiver*, l'écran du firmware ou *Développeur*). Le pied de page indique les touches qui les ouvrent depuis n'importe quel onglet : ⊖ pour la langue et le thème, Ⓨ pour les notifications (avec leur nombre).
- **En lecture seule**, les actions restent à leur place, grisées, et disent pourquoi quand on les choisit.

## L'apparence : Cadran

L'apparence de PlayGuard s'appelle Cadran : une barre d'icônes pour les onglets, une palette bleu nuit ou blanc froid (selon le thème), des cartes au lieu des listes. L'en-tête affiche le nom de l'appli et sa version, et la barre nomme l'onglet ouvert. Chaque onglet s'ouvre sur l'essentiel (un anneau, des tuiles, des cartes, des puces), ses autres réglages en dessous.

- **La pastille de l'en-tête** dit de quoi parle l'onglet (*Contrôle parental actif*, *Minuteur actif*…) ; contrôle parental déverrouillé, elle le dit sur chaque onglet, et la toucher ouvre *Aujourd'hui › Réactiver* ; en pause pendant votre visite (voir [plus bas](#le-code-pin-met-le-contrôle-parental-en-pause-pendant-votre-visite)), elle dit *Contrôle parental en pause*, sans alerte, et la toucher explique ce que c'est. Le texte secondaire ne descend jamais sous 15 px, pour se lire depuis le canapé sur une télé. L'horloge du pied de page affiche les heures et les minutes (*16:00*).
- **Les dialogues** sont des cartes aux boutons en pilules, la confirmation en turquoise (en corail quand elle supprime ou arrête quelque chose).
  - Les choix s'ouvrent en carte au-dessus des aides, le choix actuel sur un turquoise léger avec sa coche. Le contour turquoise n'est qu'au focus, partout : un niveau, un compte, un choix en vigueur garde le fond léger.
  - Un long dialogue s'estompe en bas tant que la suite continue, et son avertissement (une partie sur le point d'être suspendue) vient en premier, dans une carte orange.
  - Un échec a pour titre ce qui a échoué, le code d'erreur en petit sous la raison, et propose *Envoyer un rapport* quand c'est utile.
  - Les messages apparaissent en cartes sous l'en-tête, avec une coche turquoise pour ce qui a été fait et une marque orange pour ce qui a été refusé.
- **Les autres écrans** prennent la même allure : l'éditeur par jour d'un profil montre la semaine comme *Temps de jeu* (modifiée de la même façon, les remplissages rapides en tuiles) ; *Jeux installés* et *Tous les jeux* mettent leurs lignes en cartes ; *Profils* et *Aide et diagnostic* donnent son icône à chaque ligne.
- **Taille du texte** (*Préférences*, ou **AA** dans l'en-tête) :
  - *Automatique*, par défaut, agrandit tous les textes de 25 % quand la console est sur sa station, sur la TV, et les remet en mode portable ; *Plus grande* les garde agrandis, *Normale* jamais.
  - Les noms d'onglets de la barre latérale grandissent aussi, de 25 % eux aussi ; le titre, la pastille et la date de l'en-tête, les touches et l'heure du pied de page grandissent un peu moins (de 15 à 20 %), leurs lignes étant déjà pleines. Un nom trop long pour sa place dans une langue est dessiné un peu plus petit, jamais plus petit qu'en taille normale, plutôt que coupé. Les noms des niveaux de *Restrictions* gardent leur taille, déjà grands.
  - Le changement est immédiat, sur tous les écrans, sans relancer.
  - Les 25 % viennent d'une TV 55" en 4K : le plus petit texte (15 px) y fait alors 14,6 mm de haut en capitales, 20′ d'arc à 2,5 m, où la lecture est confortable (16′ en taille normale, le strict minimum).
- **Effets visuels** (*Préférences*) : *Automatique : complets sur la TV* garde le halo de fond et chaque mouvement de l'interface tant que la console est sur son dock : les écrans et leurs lignes qui prennent place, l'anneau qui se trace et glisse vers une nouvelle valeur, le battement de l'anneau de l'écran enfant dans ses dernières minutes, les petites réponses à une pression. En main (en portable ou sur son pied, chargée ou non), il les retire tous, et remettre la console sur le dock les fait revenir. *Toujours complets*, par défaut, les garde aussi en main. *Mouvements réduits* retire chaque mouvement décoratif, sur le dock aussi, et garde le halo : pour qui le mouvement fatigue.
- **Barre latérale** (*Préférences*) : *Automatique : ouverte pour choisir un onglet*, par défaut, garde la barre latérale sur ses icônes tant qu'un onglet a le focus, pour lui laisser la place ; revenu sur la barre (Ⓑ ou ← depuis un onglet, ou un toucher sur une icône), elle s'ouvre par-dessus l'onglet avec les noms, et se replie dès qu'on entre dans un onglet (→, Ⓐ ou un toucher sur l'onglet). L'onglet garde sa largeur dans les deux cas : rien ne bouge dessous. *Toujours ouverte* garde les noms à côté des icônes, comme avant ; *Icônes seules* ne garde que les icônes, les onglets plus larges. Repliée, la pastille ambre d'un onglet se place sur le coin de son icône.
- **Journaux** (*Préférences*) : *Journal ›* ouvre le journal comme un terminal (celui de l'agent ou de l'app : heure, niveau, module, texte ; défilement, filtre par niveau, module ou recherche, export). *Niveau enregistré* va d'Erreur à Verbeux (Debug et Verbeux seulement quand le mode développeur est actif) : Erreur et Avertissement disent ce qui a échoué ou été refusé, Info chaque changement d'un réglage, d'un profil, d'une sauvegarde ou d'un forwarder, Debug les décisions (quels jeux ont été vérifiés, quel fichier a été gardé ou mis de côté), Verbeux chaque lecture et écriture ; *Taille d'un fichier* et *Fichiers conservés* règlent la rotation des journaux de l'app et de l'agent. *Rapports conservés ›* règle combien de rapports enregistrés, de fichiers de plantage, de journaux de session et de liens de rapports envoyés en ligne sont gardés, par nombre, âge ou taille.
- **Annuler :** après l'enregistrement d'une modification, **ZR** *Annuler* reste quelques secondes dans le pied de page : il ouvre cette modification dans l'historique, pour remettre la valeur précédente. Un historique vide le dit dans une carte.

## Notifications — ce qui demande votre attention, depuis n'importe quel onglet

Une cloche dans l'en-tête, à gauche de la version, regroupe ce qui demande l'intervention du parent ; Ⓨ ouvre la liste depuis n'importe quel onglet. Son badge compte toutes les entrées de la liste, à faire ou pour information (*5* pour deux choses à faire et trois versions plus récentes) : orange tant qu'une est à faire, gris quand il n'y a que de l'information. Marquer une entrée comme lue, ou en ignorer une, la retire du compte. Les badges des onglets ne comptent que les entrées à faire qui relèvent d'un onglet : leur somme peut être inférieure au nombre de la cloche, et la liste le dit sur sa première ligne (*7 notifications, dont 4 sur des onglets*)..

À gauche de la cloche, la langue (son code, *FR*, *EN*…) et le thème (un soleil pour clair, une lune pour sombre, un cercle à moitié plein quand il suit la console), puis la taille du texte (**AA**, son grand A en turquoise quand le texte est agrandi) : un appui ouvre la même liste que dans *Préférences*, et **−** les propose depuis n'importe quel onglet. Un nouveau thème ou une nouvelle palette prend effet tout de suite sur chaque écran, sans rien refaire ; une nouvelle langue aussi, chaque écran refait sur le même onglet avec la sélection sur la même ligne, chinois et sa police compris. La liste des thèmes finit par la palette ([plus bas](#préférences)).

### À faire

Chacune avec un triangle orange, comptée en orange sur la cloche ; elle reste jusqu'à ce que ce soit réglé :

- pas encore de code PIN, ou un code PIN que n'importe qui essaierait en premier (0000, 1234, 1212, 2580… : vérifié sur la console, jamais affiché) ;
- un code PIN sur la console alors que PlayGuard s'ouvre sans lui (*Protéger PlayGuard par le code PIN* sur *Jamais*) ;
- le contrôle parental déverrouillé temporairement (*Réactiver*) ;
- du temps en plus d'un jour précédent à retirer ;
- l'alarme « temps écoulé » désactivée ;
- des modifications faites en dehors de PlayGuard ;
- la console qui ne compte pas le temps de jeu ;
- une horloge réseau imprécise.

### Pour information

Chacune avec un « i », comptée sur la cloche ; elle peut être marquée comme lue :

- une limite encore abaissée par *Arrêter le jeu pour aujourd'hui* un jour précédent (*Remettre*) ;
- une nouvelle version installée (*Nouveautés* ; après une mise à jour sur place, la version précédente gardée), ou une nouvelle version de PlayGuard ;
- un rapport envoyé en ligne (*Afficher le lien*), ou PlayGuard fermé de façon inattendue la dernière fois (*Envoyer un rapport*) ;
- le temps de jeu de la semaine (tous les 7 jours jusqu'à lecture ; avec la comparaison par jour avec la semaine d'avant), et une limite dépassée deux jours ou plus sur les 7 derniers quand la console se contente de prévenir ;
- une sauvegarde des réglages à faire (aucune, ou aucune depuis 30 jours) ;
- tous les jeux bloqués depuis une semaine ;
- un nouveau compte utilisateur ;
- l'application mobile associée ;
- l'horloge réseau trouvée décalée au lancement.

### Console

Les entrées qui concernent la console plutôt que le contrôle parental viennent en dernier, sur une ligne que Ⓐ ouvre (ouverte d'emblée quand il n'y a rien d'autre). Elles sont comptées sur la cloche comme les autres (la pastille de l'onglet Console ne compte que celles à faire) :

- des jeux installés qui ne peuvent pas démarrer (*Vérifier les jeux installés*), des patchs de jeux à vérifier ;
- la carte SD presque pleine (moins de 500 Mo) ;
- un fichier de PlayGuard qui n'a pas pu être mis de côté ou écrit sur la carte SD ;
- le sysmodule de récupération pas à jour (pas celui fourni avec cette version, ou installé avant qu'il n'indique sa version ; *Mettre à jour* installe celui que cette version contient), puis la console à redémarrer pour qu'il serve, jusqu'à ce qu'elle l'ait été ;
- une version qui n'a pas fini de démarrer et dont PlayGuard est revenu (*Envoyer un rapport*).

Celles pour information : un retour à la version précédente, un firmware non testé avec cette version, une nouvelle version d'Atmosphère, de hekate ou du firmware (lue dans les vérifications de l'agent quand il en fait (actives par défaut, *Accès à distance › Agent Boréale*), sinon vérifiée par PlayGuard en arrière-plan au démarrage quand la dernière vérification a plus d'un jour ; l'entrée du firmware conseille d'attendre qu'Atmosphère le prenne en charge), une nouvelle version de l'intégration Home Assistant (une fois qu'elle a indiqué la version que Home Assistant utilise : *Nouveautés* montre ce qui a changé depuis et le QR code qui l'ouvre dans la Marketplace), le numéro de série non masqué sur emuMMC, le contrôle parental propre à l'autre système, un fichier de PlayGuard trouvé endommagé et mis de côté (une notification au lancement y renvoie).

### Les autres homebrews Boréale

Sous les entrées de PlayGuard, chaque autre homebrew Boréale installé sur la console qui a quelque chose à dire a sa section, à son nom : ce qu'il télécharge, ce qui a échoué, ce qui vous attend chez lui (à faire ou en échec en orange). Ⓐ sur une entrée lance ce homebrew à l'écran qu'elle indique, une fois PlayGuard fermé ; quand PlayGuard n'a pas été lancé depuis le menu des homebrews, un message invite à l'ouvrir depuis ce menu. Rien de l'autre homebrew ne s'exécute dans PlayGuard. Ce qui est à faire ou en échec chez lui est compté sur la cloche avec les entrées de PlayGuard, relu chaque minute tant que l'écran principal est ouvert ; *Préférences › Notifications › Les notifications des autres homebrews Boréale* masque ces sections et leur compte. En retour, les entrées de PlayGuard s'affichent dans leurs cloches, et en ouvrir une lance PlayGuard sur l'onglet où elle se règle. Une fois par jour, la vérification de la mise à jour de PlayGuard cherche aussi une version plus récente de chaque autre homebrew Boréale installé, et garde la réponse dans `config/boreale/updates.conf` : un homebrew qui a une version plus récente a sa propre ligne dans cette liste (*PlayShelf 1.4 est disponible*), et Ⓐ dessus ouvre *À propos*. Les homebrews lisent ce fichier au lieu d'interroger chacun le réseau ; une vérification qui n'atteint pas le réseau laisse la dernière réponse en place.

### Comportement des entrées

- Chaque section liste ses entrées dans un ordre fixe, quelle que soit la vérification qui a fini la première.
- **Dans la barre latérale**, une pastille ambre à côté du nom d'un onglet compte ses entrées à faire, là où elles se règlent : l'onglet Sécurité (pas de code PIN, un code PIN trop simple, PlayGuard sans son code PIN, déverrouillé temporairement), Temps de jeu (l'alarme désactivée, la console qui ne compte pas), *Aujourd'hui* (des changements faits hors de PlayGuard, du temps en plus à retirer), la Console (ses entrées ci-dessus, et l'horloge réseau). Les entrées ignorées et celles pour information ne sont pas comptées.
- Dans l'onglet, la même pastille est sur la ligne où chacune se règle (*Horloge réseau*, *Jeux installés*, *Stockage*, *Patchs de jeux* ; *PIN ›* (la tuile, dans Sécurité : elle ouvre *Définir ou changer le code PIN*, *Protéger PlayGuard par le code PIN*) ; *Avancé* du Temps de jeu pour l'alarme), et l'onglet s'ouvre sur la première d'entre elles. Une ligne sans valeur propre dit à quoi sert la pastille, en orange, juste avant (*Facile à deviner*, *Imprécise*).
- **Ⓐ** sur une entrée fait la correction (*L'activer*, *La régler*, *Mettre à jour*…) ou ouvre l'onglet où elle se fait. Une entrée disparaît d'elle-même une fois réglé ce qu'elle signale.
- **Ⓧ** marque une entrée pour information comme lue ; **Ⓨ** les marque toutes. Une entrée marquée comme lue le reste au lancement suivant, jusqu'à ce que son texte change.
- **Ignorer :** quelques entrées à faire peuvent être ignorées avec Ⓧ, après une confirmation et le code PIN : un code PIN que tout le monde essaierait en premier, PlayGuard qui s'ouvre sans le code PIN, l'alarme « temps écoulé » désactivée, la carte SD presque pleine (jamais l'absence de PIN, le contrôle parental déverrouillé, l'horloge, le minuteur qui ne compte pas ni les fichiers de PlayGuard). Une entrée ignorée n'est plus comptée et s'affiche en dernier sous *Ignorés*, où Ⓐ la fait compter de nouveau. Elle revient d'elle-même 30 jours plus tard (sauf si *Rappeler les avertissements ignorés après 30 jours* est désactivé), dès que le problème a été corrigé puis se reproduit, ou, pour le code PIN, avec un nouveau code d'une autre longueur.
- *Préférences › Notifications* désactive trois types : versions d'Atmosphère, de hekate et du firmware ; temps de jeu de la semaine ; rappels (sauvegardes, second système de la console, jeux bloqués).
- L'état derrière est relu au lancement de PlayGuard, toutes les minutes sur l'écran principal, et toutes les 5 s tant qu'*Aujourd'hui* est affiché.

## Aujourd'hui — la journée en un coup d'œil

*[L'essayer dans le simulateur ›](https://guard.boreale.dev/simulator/?utm_source=github&utm_medium=docs)*

### L'anneau et la ligne

**Le temps restant** en anneau : un jour sans jeu dit *Pas de jeu*, pas *0 min* ; le temps en plus donné aujourd'hui y forme un segment plus clair à son extrémité, et l'anneau glisse vers chaque nouvelle valeur.

Dessous, ce qui arrêtera le jeu en premier :

- avant la fin du temps ou l'alarme du coucher, le reste de la journée sur une ligne, maintenant à gauche, chacune d'elles une marque avec son heure (*16:40 temps écoulé*, *21:00 coucher*), en sarcelle jusqu'à la première, en orange dans ses 15 dernières minutes ;
- sinon en mots : l'alarme du coucher une fois le temps du jour épuisé, l'heure où le jeu est de nouveau permis ; contrôle parental déverrouillé, la limite du jour en pause et pourquoi.

### Les actions

- **Temps en plus**, ses montants sur une rangée (+15 min, +30 min, +1 h), chacun à portée d'un appui, puis **…** pour tout autre (une durée, un autre jour) : un montant sélectionné déplace la fin du temps sur la ligne (*avec 15 min de plus*), ou dit sur la marque de l'alarme du coucher qu'elle arrive d'abord ; le premier ressort en sarcelle dès qu'il reste 15 min ou moins, ou plus rien.
- **Fini pour aujourd'hui**, **Écran enfant**.
- **Limite du jour…** : la limite du jour choisie sur place, écrite après une confirmation.
- **Le profil en vigueur**, par son nom, dès qu'un profil est enregistré (*Profils…* quand aucun ne correspond) : Ⓐ les liste, celui en vigueur coché, pour en appliquer un autre après une confirmation (les jours qui changent), ou *Gérer les profils…*.
- Contrôle parental déverrouillé, **Réactiver** passe en premier, sur toute la largeur, et *Temps en plus* s'efface.
- Sans limite sur aucun jour, **Définir les limites de la semaine** ouvre la semaine de *Temps de jeu*.

### Les cartes et les pastilles

- L'**alarme du coucher** (l'heure où le jeu est de nouveau permis, ou dans combien de temps elle sonne quand la console ne le dit pas ; désactivée, *Désactivée* en grand et Ⓐ *La régler*), le **contrôle parental** et l'**horloge réseau**, en cartes.
- L'état de la console en **pastilles** :
  - l'une dit si la redirection DNS d'Atmosphère bloque les serveurs de Nintendo, et Ⓐ dessus lesquels et ce que cela change : plus de synchro pour l'application mobile, une horloge réseau qui ne se règle plus seule ;
  - une autre, ouvert en application, que le temps passé dans PlayGuard est décompté : comme ce jeu quand il est ouvert par-dessus un jeu (*Ouvert depuis un jeu*), sous le nom de son icône quand il est lancé par un forwarder du menu HOME (*Ouvert par son icône HOME*), Ⓐ disant comment ;
  - un jeu laissé ouvert sur le menu HOME apparaît en pastille orange (*toujours décompté*, Ⓐ disant pourquoi), quand la pastille sur le temps de PlayGuard lui-même ne le dit pas déjà ;
  - ni l'une ni l'autre quand le contrôle parental est en pause pendant votre visite : le temps passé ici n'est alors pas celui de l'enfant.
- Les pastilles mettent d'abord ce qui demande le parent (orange, avec un triangle), puis ce qui est actif (sarcelle, avec une coche), puis le reste (gris, avec un point) : la forme le dit autant que la couleur.
- Ce qui va bien et ce qui est seulement signalé se replient en une pastille après celles qui demandent le parent (*✓ 3 vérifications OK*) ; Ⓐ dessus les affiche, tant que l'onglet reste ouvert.
- Sous les pastilles, le temps en plus encore à retirer (Ⓐ le retire) et l'alarme « temps écoulé » tant qu'elle est désactivée (Ⓐ la réactive).

### Premiers pas

Tant que le code PIN et les limites de la semaine ne sont pas définis, une carte au-dessus des cartes liste les trois étapes (le code PIN, une limite quotidienne, l'horloge réseau), chacune cochée en sarcelle une fois faite ou cerclée d'orange, avec combien sont faites (*1 sur 3*) ; Ⓐ sur l'une la fait sur place.

### La console décompte-t-elle ?

Le temps de PlayGuard lui-même compte quand il tourne comme une application : avec une limite aujourd'hui, le temps restant doit donc baisser tant qu'il est ouvert. S'il n'a pas bougé pendant environ 90 s à l'écran (minuteur actif, limite aujourd'hui, ni déverrouillage ni pause pendant votre visite, pas d'ouverture depuis l'album), une ligne orange sous le temps joué indique *La console ne décompte pas le temps de jeu en ce moment*, avec les causes probables :

- l'horloge a été reculée (le décompte reprendra plus tard) ;
- l'horloge réseau n'a jamais été réglée (*Temps de jeu › Horloge réseau*) ;
- une limite vient d'être écrite (lancez un jeu une minute, puis vérifiez).

Elle disparaît dès que le temps restant bouge de nouveau. *Temps de jeu* l'indique aussi.

### Modifié en dehors de PlayGuard

Le temps de jeu du jour reparti de zéro le même jour (un changement d'horloge fait cela), l'horloge de la console déplacée de plus de 5 minutes, des limites différentes de celles que PlayGuard a vues en dernier (l'application mobile, un autre outil) : une carte orange au-dessus de l'anneau jusqu'à ce qu'elle soit masquée (Ⓐ) ou jusqu'au lendemain, et une entrée dans l'historique des modifications. PlayGuard ne tourne pas en arrière-plan : il ne voit que ce qui a changé pendant qu'il était ouvert, ou depuis sa dernière ouverture, quand il relit la console.

### Les réglages ont bougé

Après une mise à jour qui a regroupé les écrans, la première ouverture d'*Aujourd'hui* affiche une carte turquoise qui dit où sont maintenant quatre réglages : l'horloge réseau (Temps de jeu › Fiabilité), les forwarders (Sécurité › Forwarders), les réglages de mise à jour (À propos › Mises à jour), l'accès à distance, les modules facultatifs et les homebrews Boréale (l'onglet Boréale). Ⓐ la masque pour de bon ; une première installation ne l'affiche jamais.

### À la limite

La console affiche « temps écoulé », puis suspend le jeu (sans « continuer ») ou se contente de prévenir : *Quand le temps est écoulé* indique lequel et permet de le changer, une fois une limite ou une heure du coucher réglée ([détails, en anglais](../parental-controls.md#when-the-time-runs-out)).

### Temps en plus et arrêt du jeu pour aujourd'hui

- **Temps en plus aujourd'hui** : +15 min, +30 min, +1 h par défaut.
- **Arrêter le jeu pour aujourd'hui** : limite à 0 pour aujourd'hui seulement, *maintenant* ou *dans 5 minutes* quand le temps joué est connu (la limite devient alors le temps joué + 5 min, le temps de sauvegarder). Au reverrouillage, le « temps écoulé » de la console apparaît, et la progression non sauvegardée peut être perdue — la confirmation le signale.
- **Le lendemain** — au lancement, ou à minuit si l'application est ouverte — PlayGuard remet la limite habituelle :
  - après du temps en plus, de lui-même, sans question ni code PIN (il ne fait que baisser la limite, comme la réactivation du contrôle parental), en déverrouillant un instant si le minuteur décompte et en reverrouillant aussitôt. Il attend tant qu'il ne peut pas écrire (mode lecture seule, firmware non pris en charge, *Bloquer tous les jeux* activé) et, une semaine plus tard le même jour, tant que la limite plus basse arrêterait le jeu en cours (alors le lendemain). Pour garder plus de temps un jour donné, changez la limite de ce jour ;
  - après *Arrêter le jeu pour aujourd'hui*, il demande s'il faut garder 0 ou remettre la limite (avec le code PIN, comme tout changement qui relève une limite), ou la remet comme tout changement (*Temps de jeu › Remettre la limite d'office après un arrêt du jeu*) ; remettre « sans limite » est toujours demandé.
- **Du temps en plus un autre jour** (*Temps en plus › Un autre jour…*, en fin de liste) : demain ou l'un des cinq jours suivants, chacun avec sa limite, puis la durée. La limite de ce jour est relevée tout de suite, pour cette date seulement, et remise d'elle-même (elle ne fait que baisser) à la prochaine ouverture de PlayGuard une fois la journée passée — pas sur une console où PlayGuard n'est pas ouvert, où le même jour suivant la garde aussi. Un seul à la fois : la liste propose alors de le retirer (sa limite remise aussitôt). Une modification de la limite de ce jour entre-temps (la semaine, un profil…) l'emporte : rien n'est remis.

### L'écran enfant

*Écran enfant* sur *Aujourd'hui*, pour confier la console :

- seulement le temps restant (contrôle parental déverrouillé, la limite du jour, en pause), l'heure de fin (*Fin vers 16:40* ; quand l'alarme du coucher arrive avant, l'anneau fait le compte à rebours jusqu'à elle, *45 min avant le coucher*, comme dans la dernière heure d'un jour sans limite), le coucher et ce qui se passe quand le temps est écoulé ;
- fait pour se lire de l'autre bout de la pièce, sur la TV ; son texte garde sa taille quelle que soit la taille du texte (seuls le titre et le pied de page la suivent, comme sur tous les écrans) ;
- dans les 5 dernières minutes (de jeu ou avant le coucher), la fin passe en orange et l'anneau pulse lentement ; le coucher passe en orange dans ses 30 dernières ;
- Ⓐ et Ⓨ, les touches du parent, sont indiquées en petit en haut à droite, pour que le pied de page ne montre que celle de l'enfant ;
- Ⓐ ouvre PlayGuard, les écrans du parent, avec le code PIN ; Ⓨ donne du temps en plus depuis là, après le code PIN (les montants de *Temps en plus*, l'écran enfant restant affiché) ; Ⓑ quitte PlayGuard, sans rien demander ;
- tant que le contrôle parental est déverrouillé temporairement (*Déverrouiller temporairement*), l'écran s'ouvre en proposant de le réactiver à la fermeture de PlayGuard (*Réactiver à la fermeture*) ou de le laisser déverrouillé : demandé à l'arrivée sur l'écran enfant, pas quand l'enfant le quitte ;
- avec *Préférences › Démarrer sur l'écran enfant*, PlayGuard s'ouvre dessus, à la place de l'écran verrouillé de *Pour ouvrir PlayGuard* (son code PIN est demandé par Ⓐ et Ⓨ) : les vérifications du démarrage et leurs écrans (nouvelle version, firmware, premiers pas) attendent l'entrée du parent.

En texte plus grand, *Aujourd'hui* tient toujours sur un écran : la ligne au-dessus du titre ne dit plus que le jour et sa limite (*JEUDI · 2 h*), les boutons et les cartes se resserrent un peu. Actualisation toutes les 5 s (Ⓧ pour actualiser tout de suite).

## Temps de jeu — la semaine sert d'éditeur

*[L'essayer dans le simulateur ›](https://guard.boreale.dev/simulator/?tab=play_timer&utm_source=github&utm_medium=docs)*

### Modifier la semaine

Ⓐ sur un jour le modifie :

| Bouton | Pendant la modification |
|---|---|
| ↑/↓ | Le changer de 15 min, par heure une fois maintenus |
| ←/→ | Passer au jour suivant |
| Ⓛ | Le copier du lundi au vendredi |
| Ⓡ | Le copier sur le week-end |
| Ⓨ | Pas de limite |
| Ⓧ | Une durée exacte (*Saisir une durée…* : ↑/↓ par 15 min, par heure une fois maintenus, Ⓛ/Ⓡ par 5 min, OK sélectionné) |
| Ⓐ ou Ⓑ | Terminer la modification (Ⓐ dit quel jour : *Fini pour lundi* ; rien n'est encore enregistré) |

- Au toucher, un jour touché passe en modification, puis toucher son haut ou son bas le change de 15 min.
- Les modifications s'enregistrent ensemble, avec **+** ou *Enregistrer*, comme dans l'éditeur par jour (la confirmation liste les jours modifiés, avant → après) ; *Annuler* les remet.
- Dans la barre de chaque jour, le temps joué à sa dernière occurrence (aujourd'hui compris, tous comptes confondus). Au-delà de la limite, la barre est pleine et son haut en corail, autant de la barre que le dépassement l'est du temps joué ; une légende sous la semaine le dit (*limite dépassée*), et la limite aussi est en corail. Les jours après aujourd'hui montrent le jeu de la semaine dernière, plus pâle (au focus : *Vendredi dernier : 2 h 10 joué sur 2 h*).
- Un jour modifié et pas encore enregistré a sa limite en orange et sa barre cerclée d'orange ; sous la semaine, les chiffres du jour sélectionné (*jeudi : 1 h 20 joué sur 2 h*).
- Au-dessus de la semaine, en orange, une limite atteinte et ce que fait alors la console, ou la console qui ne décompte pas le temps de jeu.
- `0` minute signifie *pas de jeu ce jour-là* ; *Supprimer la limite de temps de jeu* désactive le minuteur.

### Puces et réglages rapides

**Des puces** au-dessus et en dessous de la semaine ouvrent directement leurs choix : les profils (combien sont enregistrés), la même limite tous les jours, l'alarme du coucher et *Quand le temps est écoulé*. *Supprimer la limite* est la dernière ligne de l'onglet, à part (l'historique l'annule).

- **Même limite tous les jours :** liste rapide ou durée exacte (*Saisir une durée…* : ↑/↓ par 15 min, par heure une fois maintenus, Ⓛ/Ⓡ par 5 min).
- **Semaine et week-end › :** l'éditeur, qui demande la limite du lundi au vendredi puis celle du week-end.
- **Temps en plus ou arrêter le jeu aujourd'hui ›** ouvre *Aujourd'hui*, où sont les deux. Une note en dessous dit ce que fait la console à la limite. Pendant un déverrouillage temporaire du contrôle parental, le temps de jeu n'est *peut-être* pas décompté : la question reste ouverte ([docs, en anglais](../parental-controls.md#still-open)).
- Chaque confirmation liste les jours qui changent, avant → après.

### Pauses pour les yeux

*Temps de jeu › Pauses* demande une pause après un temps de jeu d'affilée (*Me rappeler après* : désactivées, 30, 45, 60 ou 90 min, ou une autre durée de 5 min à 4 h) et fixe la durée minimale d'une pause (*Une pause dure au moins* : 5, 10 ou 15 min, ou une autre de 1 min à 1 h, toujours plus courte que le temps de jeu). Exemple : deux heures de jeu en quatre blocs de 30 minutes, séparés de 5 minutes. En mode développeur, les listes ajoutent des valeurs courtes (2, 5 et 10 min pour le temps de jeu, 1 et 2 min pour la pause) et *Autre…* accepte un temps de jeu dès 2 min, pour essayer les pauses sans attendre ; la console tient ses limites en minutes entières, donc rien en dessous d'une minute.

- **Comment ça marche.** La console n'a qu'une limite par jour et rien ne peut s'afficher par-dessus un jeu : le rappel est donc le message de fin de temps de la console. L'agent Boréale règle la limite du jour sur la fin du bloc en cours, puis la remet après une pause, ou quand le jeu continue au-delà (un autre rappel revient un temps de jeu plus tard). Une pause, c'est le temps de jeu qui n'avance plus pendant au moins la durée de pause, quelle qu'en soit la raison : menu HOME, veille ou console éteinte. Le temps en veille ne compte pas comme du jeu : se reposer en veille ne coûte rien. La vraie limite du jour, quand elle arrive la première, reste la limite habituelle.
- **Demande *Quand le temps est écoulé › Avertir seulement*,** sinon la console arrêterait le jeu à chaque rappel (l'écran est grisé avec cette raison), et l'alarme « temps écoulé » activée (*Temps de jeu › Avancé*), sinon la console n'affiche aucun message. L'agent doit être installé (*Boréale › Modules facultatifs*) : PlayGuard ne tourne pas pendant qu'on joue.
- **L'appli Nintendo Switch Parental Controls voit la limite changer** à chaque bloc : environ une écriture par bloc, quatre pour deux heures en blocs de 30 minutes.
- **Où c'est gardé :** dans `rules.json` du dossier du système (`breaks`, [formats, en anglais](../contributing/formats.md)), relu à chaque fois : un changement fait depuis Home Assistant (*Intervalle de pause*, *Durée de pause*) est celui qu'on voit. La première fois, le fichier part de la semaine actuelle de la console, comme la semaine réglée par le parent.

### Profils

- **Profils** enregistrés sur la carte SD : appliquer (un profil déjà en vigueur le dit simplement), modifier, renommer ou supprimer un profil ; enregistrer les limites actuelles ou en créer un nouveau.
- N'importe quel nom, dans n'importe quelle écriture (*École*, *周末*, *Выходные* …) — un nom sans lettres latines reçoit son propre nom de fichier, et deux noms qui donneraient le même fichier sont repérés.
- **Profil programmé** (*Profils › Profil programmé*) : *Avec Home Assistant*. PlayGuard ne tourne que lorsqu'il est ouvert, il ne peut donc pas changer de profil le bon jour tout seul : Home Assistant le fait, depuis un agenda ou les vacances scolaires, une fois la console reliée par *Boréale › Accès à distance* (une automatisation qui règle son sélecteur *Profil* ; [le guide Home Assistant](../home-assistant.fr.md)). Un profil programmé avec une version précédente est toujours proposé quand sa période commence, et la ligne le modifie, le retire ou y met fin.

### Bloquer tous les jeux

*Bloquer tous les jeux*, sous les réglages de la semaine : un interrupteur qui met la limite de chaque jour à 0, donc un code PIN est nécessaire pour lancer un jeu — un blocage léger, sans classification par âge ni limite de communication.

- Il bloque le lancement des jeux, pas le menu HOME, et nécessite un code PIN.
- Les limites précédentes reviennent quand on le désactive.
- Tant qu'il est activé, *temps en plus* et *arrêter le jeu pour aujourd'hui* sont refusés, et des limites réglées autrement (un profil, une sauvegarde, l'historique…) le remplacent.

### Alarme du coucher

- L'heure de l'alarme (16:00 à 23:45, ou *Désactivé*) et l'heure où le jeu est de nouveau permis (05:00 à 09:00), la même tous les jours, réglées au stick : haut et bas d'un quart d'heure, L et R d'une heure.
- Ou, avec Ⓨ *Par jour* dans la fenêtre de l'alarme, du lundi au vendredi, le week-end ou un seul jour, les autres jours gardant la leur (chaque groupe de jours listé avec son heure). Quand les jours diffèrent, l'onglet indique *Varie selon le jour*, et la semaine de *Temps de jeu* montre l'alarme de chaque jour sous son nom.
- Sa place dans les réglages du minuteur, déduite des réglages de l'application mobile, est vérifiée sur une console (22.0.0) ; PlayGuard ne la modifie toujours que si la console indique ce qu'il y lit, vérifie la réponse de la console après la modification et remet les réglages précédents si elle diffère.

### Réglages du temps en plus et Avancé

- **Temps en plus :** les montants proposés (+15/+30/+1 h, +10/+20/+30 min…) et la remise d'office de la limite habituelle après *Arrêter le jeu pour aujourd'hui* (le temps en plus revient toujours sans rien demander). L'une comme l'autre se fait la prochaine fois que PlayGuard est ouvert, à partir du lendemain : tant qu'il n'est pas ouvert, la console garde la limite de ce jour-là.
- **Avancé ›**, un écran à part : l'interrupteur des actions de débogage et, tant qu'il est activé, l'alarme « temps écoulé » et la pause / reprise du décompte. Le même interrupteur permet à une sauvegarde ou à l'historique de remettre l'alarme.

### Limite de la semaine

*Limite de la semaine ›*, un écran à part, fixe un budget de temps de jeu pour toute la semaine, en plus de la limite de chaque jour : 1 h par jour au plus et 5 h sur la semaine, par exemple, les jours se choisissant librement. Aucune des deux limites n'est dépassée.

- Le budget est *Désactivée*, 3 h, 5 h, 7 h, 10 h ou une durée au choix ; le changer demande le code PIN comme toute hausse de limite. La semaine commence le jour que donne *Préférences › La semaine commence le*.
- L'écran montre ce qui a été joué cette semaine (tous les comptes) contre le budget, ce qui reste, et les jours que le budget abaisse (*Jeudi : 40 min au lieu de 1 h*). Quand il ne reste rien, le jeu s'arrête jusqu'au premier jour de la semaine.
- La console ne garde qu'une limite par jour de la semaine : le budget agit donc en abaissant la limite d'un jour. Celle d'aujourd'hui est la plus petite de la limite du jour et de ce qui reste de la semaine, et les jours à venir sont abaissés d'avance pour couvrir minuit. C'est l'agent (le module en arrière-plan) qui le fait, une fois par jour et à chaque changement du budget ; sans lui, les limites réglées au choix du budget restent telles quelles.
- Tant qu'un budget s'applique, la semaine de *Minuteur de jeu* est celle que vous avez réglée, pas celle que le budget a abaissée ; l'enregistrer enregistre aussi la semaine que le budget tient pour elle (les limites ne dépassent jamais le budget). *Désactivée* remet votre semaine tout de suite. L'appli Nintendo Switch Contrôle parental voit la limite du jour changer.
- Les réglages sont dans `nand/<système>/rules.json` (`week_budget_min`, `week_first_day`), lu par l'agent ; l'Historique range les écritures sous *Limite de la semaine*.
- Home Assistant la règle avec le nombre *Limite de la semaine* (minutes, 0 = aucune) et voit *Joué cette semaine* et *Reste cette semaine*. L'ordre ne change que `week_budget_min`, que PlayGuard soit ouvert ou que l'agent le prenne ; les limites suivent à la lecture suivante de l'agent (dans la minute).

### Horloge réseau

*Horloge réseau ›*, un écran à part — l'horloge dont dépend le minuteur. Une console qui n'atteint jamais les serveurs de Nintendo garde cette horloge imprécise, ce qui fausse le minuteur.

- **Horloges console et réseau**, fuseau horaire, précision. Quand la redirection DNS d'Atmosphère (`atmosphere/hosts`) envoie ailleurs le serveur d'heure de Nintendo (`aauth-lp1.ndas.srv.nintendo.net`), la console ne peut plus régler son horloge réseau elle-même : cet écran, l'entrée de la cloche et la carte d'*Aujourd'hui* le disent et renvoient à la mesure ci-dessous.
- **Choix d'un serveur NTP public** (≈ 50 intégrés, par région, ou le vôtre).
- **Mesure** sur 3 serveurs (médiane ; alerte orange en cas de désaccord) : une fenêtre affiche le résultat — l'avance ou le retard de l'horloge réseau, en grand, l'heure des serveurs face à celle de l'horloge réseau, la réponse de chaque serveur — et règle l'horloge réseau depuis là. Une mesure reste utilisable 2 minutes, avec un décompte sous *Régler l'horloge réseau*. La confirmation le dit : changer l'horloge remet à zéro le temps de jeu du jour, toute la limite redevient donc disponible.
- **Vérification de l'horloge réseau au lancement**, activée par défaut (*Horloge réseau › Vérifier l'horloge réseau au lancement*) : une alerte dans la cloche et une notification à partir d'une minute d'écart, une simple info à partir de 5 s ; elle ne règle jamais l'horloge. *Horloge réseau* montre cette même mesure à l'ouverture, sans relancer la mesure. *Temps de jeu* montre aussi son état dans une pastille à côté de *Coucher*.

#### Aucun serveur ne répond

Sur une console sans Internet, *Utiliser l'horloge de la console* est proposé dans la fenêtre du résultat, *Régler l'horloge réseau sur l'horloge de la console* sous la mesure (et sur la carte de l'horloge réseau d'*Aujourd'hui*, quand sa mesure échoue), derrière la même confirmation.

- PlayGuard n'a rien d'autre pour comparer l'horloge de la console : la confirmation affiche son heure et demande de la vérifier d'abord avec un téléphone ou une montre, et une horloge de console antérieure à 2026 (jamais réglée) est refusée.
- Avec *Synchroniser l'horloge via Internet* désactivé, l'horloge de la console ne bouge pas, et activer le réglage ensuite ne la fait plus sauter ; s'il est activé, l'horloge de la console suit déjà l'horloge réseau, et la confirmation indique de le désactiver et de régler l'heure à la main si elle est fausse.
- Seule l'horloge est écrite, pas le contrôle parental : aucun déverrouillage n'est nécessaire (le code PIN de *Protéger PlayGuard par le code PIN* s'applique toujours) ; comme tout changement d'horloge, cela remet à zéro le temps de jeu du jour.
- Pas encore essayé sur une console.

## Activité — qui a joué à quoi, et combien de temps

*[L'essayer dans le simulateur ›](https://guard.boreale.dev/simulator/?tab=activity&utm_source=github&utm_medium=docs)*

Temps passé sur chaque jeu **aujourd'hui**, sur les **7 derniers jours** et **depuis toujours**, lu dans le journal d'activité de la console — pour tous les comptes ou **un seul compte utilisateur** (les comptes en puces en haut, quand la console en a plusieurs). PlayGuard s'ouvre sur le dernier compte affiché, ou sur celui choisi dans *Compte affiché en premier* (tous les comptes, ou un seul ; en bas de l'onglet, avec *Tous les jeux*).

### En haut

- Les comptes en puces, la période et *Exporter*.
- Aujourd'hui, les 7 derniers jours et depuis toujours en chiffres. Sous les 7 derniers jours, la comparaison avec les 7 d'avant, par jour : ▲ *+20 min/jour vs semaine d'avant* en orange, ▼ de moins en sarcelle, *comme la semaine d'avant* à 5 minutes près.
- Les quatre jeux les plus joués en cartes (Ⓐ en ouvre un) ; sur les 7 derniers jours, celui qui a le plus augmenté par rapport à la semaine d'avant le dit, dès une demi-heure (▲ *+2 h vs semaine d'avant*).
- Rien de joué sur la période : une carte le dit, avec *Voir depuis toujours* quand il y a quelque chose à voir.

### Graphiques et résumé

- **Un graphique des sept derniers jours** (aujourd'hui à droite, une légende dessous), avec la limite de cette semaine pour chaque jour en trait et le temps au-delà en orange, marqué ! ; totaux du jour, de la semaine et depuis toujours.
- **Un résumé** sur la période choisie (aujourd'hui, les 7 derniers jours, les **30 derniers jours** ou depuis toujours), pour le compte affiché : moyenne par jour, le jeu le plus joué, les jours joués et le plus chargé (7 derniers jours), la session moyenne (depuis toujours).
- **Heures de jeu, 7 derniers jours** : un carré par heure de chaque jour, à partir du jour où la semaine commence (*Préférences* ; lundi par défaut dans une grande partie de l'Europe), plus il est vif plus on a joué (tous les jeux, le compte affiché) ; puis les sessions (le jeu entrecoupé de pauses de moins de 5 minutes compte pour une session, changement de jeu compris) et leur durée moyenne, la plus longue et son jour, les deux heures d'affilée les plus jouées, et le temps joué entre 21:00 et 06:00.

### Tous les jeux et la page d'un jeu

- **Tous les jeux**, sur un écran à part : chaque jeu joué sur la période, les plus joués d'abord, en **grille de jaquettes** ou en **liste** (Ⓨ bascule, et le choix est gardé), avec les chiffres du jeu sélectionné toujours en haut : son icône et son nom, le temps sur la période, depuis toujours, les lancements et la dernière partie. Ⓧ choisit la période (l'onglet Activité suit). Une ligne sous eux ouvre *Console › Jeux installés*.
- Les icônes sont lues autour du jeu sélectionné (pas en mode applet, pour économiser la mémoire) ; une manette grise les remplace en attendant, et pour un jeu qui n'en a pas.
- Une grande bibliothèque affiche ses 50 premiers jeux, puis *Afficher tous les jeux* (100 jeux au plus en mode applet) ; l'export les contient toujours tous. PlayGuard lit 256 jeux au plus (ceux de la semaine d'abord) : au-delà, l'onglet Activité, Tous les jeux et l'export (sauf CSV) signalent qu'il en manque, et le total depuis toujours ne les compte pas.
- **Ⓐ sur un jeu :** ses sept derniers jours en barres, ses lancements, ses première et dernière parties, le temps de chaque compte. Les jeux supprimés gardent leurs chiffres depuis toujours, même un jeu supprimé avant l'installation de PlayGuard tant que le journal de jeu de la console le cite encore, et leur nom dès que PlayGuard l'a vu (sinon *Jeu supprimé* et son ID de titre). Les programmes de la console elle-même (le menu HOME, l'Album, le Nintendo eShop…) ne comptent jamais comme des jeux : si l'ID de titre de l'un d'eux apparaît, il est appelé par son nom plutôt que comme un jeu inconnu.
- **Les homebrews** (un forwarder du menu HOME : celui de PlayGuard, ceux qu'il a créés, ceux d'une autre application) comptent dans l'Activité comme les jeux, puisque le minuteur de la console compte leur temps : chacun sous le nom de son homebrew, *PlayGuard* pour le sien, le dernier nom que PlayGuard a vu pour un forwarder supprimé depuis, sinon *Homebrew* et son ID de titre. *Accès à distance* ne publie que les jeux par leur nom ; le temps des homebrews y part en un seul total.

### Comptes

- Le temps d'un jeu qu'aucun compte utilisateur ne porte (certains jeux n'en demandent pas, ou le compte a été supprimé depuis) apparaît en *Sans compte*, à partir d'une minute.
- Un compte utilisateur que PlayGuard n'avait jamais vu est signalé en orange dans l'onglet pendant 30 jours (*Nouveau compte depuis le …* : créer un compte est une astuce connue pour repartir de zéro) et noté dans l'historique des modifications ; les comptes présents quand PlayGuard les liste pour la première fois ne sont pas signalés.

### Export

- **Export sur la carte SD** (*Exporter*) en CSV, JSON, XLSX (Excel) ou PDF, une colonne par jour, puis les 7 derniers jours, les 30 derniers jours et depuis toujours.
- **Le journal par jour** (*Exporter › Le journal par jour*) : chaque jour que PlayGuard a gardé, une ligne par jour, jeu et compte, dans les mêmes quatre formats. À chaque lecture des données de jeu, PlayGuard ajoute à son propre historique (sur la carte SD, un fichier par année et par système) les six jours complets avant aujourd'hui, la console ne retenant que les 7 derniers ; ouvrez l'application au moins tous les six jours pour ne laisser aucun trou. Le CSV et le JSON sont le [format `activity-daily`](../config.md#activity-daily-the-play-time-history-to-exchange), lisible par un tableur ou un autre outil.
- **Importer** (*Importer*, à gauche de *Exporter*) : lit un fichier de jours, un JSON ou un CSV au [format `activity-daily`](../config.md#activity-daily-the-play-time-history-to-exchange), dans `sd:/config/playguard/import/` (un tableur d'une autre console, un export plus ancien, un script), ou l'historique de l'autre système (*Depuis l'autre système*, sur une console avec un sysMMC et un emuMMC). Un aperçu dit combien de lignes ont été lues, la période et les jeux couverts, combien sont nouvelles, combien de jours ont déjà des données et quelles lignes sont sautées et pourquoi ; rien n'est écrit avant votre confirmation. Les lectures de la console l'emportent toujours sur un fichier ; entre deux imports, le premier reste. Un import forme un lot : *Imports faits* les liste, et chacun se retire d'un geste. Les jours importés alimentent le fichier d'historique et son export ; ils ne changent jamais une limite.
- **Cette année** et **Tout l'historique** (dans la liste des périodes, avec *30 derniers jours*) : les mêmes cartes, le même résumé et *Tous les jeux* sur l'historique daté que PlayGuard garde sur la carte SD (les jours complets de la console, lus à chaque ouverture de l'app, et ce que vous avez importé), le jeu d'aujourd'hui en plus ; ouvrez l'app au moins tous les six jours pour qu'aucun jour ne manque. L'écran d'un jeu liste ses douze derniers mois. *Depuis toujours* reste le total de la console plus ce que les imports ont ajouté, la part importée étant dite à part (*dont 3 h importées*) : un import qui couvre des jours que la console a déjà comptés dans son total compte deux fois, importez donc ce que la console n'a pas vu. Un import sans compte n'apparaît que sous *Tous les comptes*. Aucune de ces deux périodes n'est exportée ni envoyée à Home Assistant.
- S'ouvre aussitôt sur les derniers chiffres lus (gardés sur la carte SD d'un lancement à l'autre), actualisés en arrière-plan au-delà d'une minute ; Ⓧ les relit tout de suite, avec un indicateur de chargement.
- Durées approximatives si l'horloge de la console a été modifiée.

## Restrictions — niveau, classification par âge, communication

*[L'essayer dans le simulateur ›](https://guard.boreale.dev/simulator/?tab=restrictions&utm_source=github&utm_medium=docs)*

- **Le niveau de restriction :** Jeune enfant, Enfant, Adolescent et Personnalisé côte à côte en tuiles, chacun avec ce qu'il restreint (un cadenas corail pour restreint, une coche verte sinon, et les jeux installés qu'il bloque ; Ⓐ le choisit ; sur *Personnalisé* en vigueur, Ⓐ mène à ses réglages en dessous) ; *Aucun* en dessous. Le niveau en vigueur indique *✓ Actuel* ; l'anneau sarcelle marque seulement le focus. Ce qu'impose un niveau (limite d'âge, publications, communication) est redit avant de l'appliquer ; *Aucun* demande confirmation en corail, puisqu'il lève toutes les restrictions.
- **Les réglages du niveau :** classification par âge, publications sur les réseaux sociaux, communication avec d'autres joueurs. Sous un niveau prédéfini, ce sont les siens : en modifier un fait passer au niveau *Personnalisé*, à partir de ses réglages avec ce changement, après confirmation (les réglages listés).
- **Sous *Classification*,** l'**organisme de classification** (PEGI, ESRB, USK, CERO…) : la liste dit pour quels pays chacun classe les jeux (PEGI : la plupart de l'Europe, ESRB : États-Unis, Canada et Amérique latine, USK : Allemagne, PEGI BBFC : Royaume-Uni…).
- **Jeux installés bloqués** (sous *Classification* aussi) : combien de jeux installés le niveau en vigueur bloque selon leur classification par âge (*3 sur 15*), Ⓐ les liste avec leur classification (*PEGI 16*) ; la tuile de chaque niveau l'indique aussi (*Jeux bloqués · 3*).
  - Les classifications sont celles de chaque jeu (ses données de contrôle, lues par la vérification des jeux installés au démarrage ou depuis *Console › Jeux installés*), selon l'organisme qu'utilise la console.
  - Un jeu que cet organisme ne classe pas n'est pas compté, ni les exceptions réglées dans l'application mobile.
  - L'écran d'un jeu dans Activité affiche sa classification, et *bloqué au niveau actuel* le cas échéant.
- **Sous *Autres*,** le mode VR. Les jeux autorisés à communiquer figurent, bruts, dans le rapport de diagnostic tant que leur liste n'est pas comprise.

## Sécurité — code PIN, déverrouillage, menu homebrew, application mobile

*[L'essayer dans le simulateur ›](https://guard.boreale.dev/simulator/?tab=security&utm_source=github&utm_medium=docs)*

- **En haut**, trois tuiles : le code PIN, l'application mobile (*Appli Nintendo Contrôle parental*) et le menu homebrew, dans les mêmes tuiles compactes que le haut de *Préférences* (le nom, son état dessous) ; la valeur et le contour de la tuile passent à l'orange quand il faut intervenir (pas de code PIN ; une application mobile qui écraserait les limites) ; le menu homebrew dit *Ouvert* ou *Verrouillé* (ouvert convient sans forwarders).
- **PIN ›**, un écran à part, réunit tout ce qui touche au code PIN : le définir ou le changer (écran système), l'afficher, protéger PlayGuard par le code PIN, le redemander, mettre le contrôle parental en pause dans PlayGuard.
- **Afficher le code PIN** (*Sécurité › PIN*) : après un avertissement et le code PIN lui-même, demandé à chaque fois ; noté dans l'historique, puis un nouveau code PIN est proposé.
- **Déverrouiller temporairement**, et si PlayGuard le réactive de lui-même juste après une modification qui a demandé le déverrouillage (activé par défaut).

### Protéger PlayGuard par le code PIN

Le code PIN dans PlayGuard lui-même :

| Réglage | Effet |
|---|---|
| *Jamais* | Pas de code PIN dans PlayGuard (la cloche le signale tant que la console en a un) |
| *Avant une modification* (par défaut) | Tout le monde peut regarder, seul le parent modifie |
| *Pour ouvrir PlayGuard* | Un écran verrouillé au lancement |

- Une fois saisi, le code vaut jusqu'à la fermeture de PlayGuard ; *Redemander le code PIN après 5 minutes* (activé par défaut) le redemande après ce délai, et ramène l'écran verrouillé de *Pour ouvrir PlayGuard* quand PlayGuard revient après 5 min ou plus hors de l'écran.
- Vérifié dans la couche service, donc aucune modification n'y échappe ; reverrouiller ne le demande jamais. *Afficher le code PIN* le demande à chaque fois, dans tous les modes et même juste après sa saisie, et un `config.json` absent ou abîmé compte comme *Avant une modification*.
#### Le code PIN met le contrôle parental en pause pendant votre visite

- Seulement avec *Sécurité › Contrôle parental en pause dans PlayGuard* activé (activé par défaut ; désactivé, saisir le code PIN laisse alors le contrôle parental tel quel, et le temps passé dans PlayGuard compte comme du temps de jeu). L'activer demande le code PIN.
- Une fois le code PIN saisi (l'écran verrouillé de *Pour ouvrir PlayGuard*, la première modification avec *Avant une modification*, le retour depuis l'écran enfant…), PlayGuard déverrouille temporairement le contrôle parental : le temps passé dedans ne compte pas dans le temps de jeu de l'enfant, et *Ouvert depuis un jeu* quitte Aujourd'hui.
- La pastille de l'en-tête dit *Contrôle parental en pause*, en sarcelle ; la toucher explique ce que c'est, avec *Réactiver maintenant* (plus de pause ensuite jusqu'à la prochaine saisie du code PIN). Aujourd'hui montre la journée telle qu'elle est pour l'enfant, et la tuile de Sécurité dit *Contrôle parental en pause*, sans alerte.
- Il se réactive de lui-même dès que PlayGuard est quitté (menu HOME, veille) ou fermé, depuis le menu HOME aussi (la fermeture l'attend), et tant que l'écran enfant ou l'écran verrouillé est affiché. De retour dans PlayGuard, le code PIN valant toujours, il se remet en pause.
- Pas depuis l'album (le temps n'y compte pas, et un jeu peut rester ouvert derrière), pas en lecture seule, et jamais par-dessus un déverrouillage fait avec *Déverrouiller temporairement*, qui reste tel quel.
- Noté comme tout déverrouillage : si PlayGuard s'arrête sans reverrouiller, son prochain lancement reverrouille, et un redémarrage de la console le fait de lui-même. Cela repose sur le fait que le temps ne compte pas pendant un déverrouillage, déduit mais pas encore mesuré ([plus bas](#ce-qui-compte-comme-temps-de-jeu)).
- **Verrouiller le menu homebrew ›** ouvre *Security › Forwarders*, où il se verrouille après ses vérifications (voir [Forwarders](#forwarders)). Dans *Sécurité*, cette ligne et *Forwarders ›* sont réunies sous *Menu homebrew*, sous *Déverrouiller temporairement*.
- **Quitter** alors que le contrôle parental est encore déverrouillé propose de le reverrouiller (*Réactiver et quitter* ferme aussi le jeu par-dessus lequel PlayGuard a été ouvert, retour au menu HOME plutôt qu'à hbmenu) ; fermé depuis le menu HOME à la place, PlayGuard le reverrouille à son prochain lancement, et un redémarrage de la console le reverrouille de lui-même. La pause de PlayGuard lui-même ne demande rien : elle se termine à la fermeture.

### Application mobile

- Sur son écran (*Sécurité › Appli Nintendo Contrôle parental*) : association de l'application Contrôle parental Nintendo Switch, dernière synchronisation, et **dissociation** (sinon sa prochaine synchronisation écrase les limites réglées ici : tant qu'elle est associée, chaque modification que PlayGuard fait confirmer le rappelle).
- Quand la redirection DNS d'Atmosphère (`atmosphere/hosts`) détourne le serveur du contrôle parental de Nintendo, l'application ne peut pas se synchroniser : PlayGuard indique alors *synchro bloquée (DNS)* ici et ne la mentionne nulle part ailleurs (pas de note dans les dialogues, pas d'entrée dans la cloche, pas d'étape dans les premiers pas, pas de pastille sur *Aujourd'hui*, pas d'aide au décodage, et la dissociation se confirme sans dire ce que l'application écraserait).
- Tant qu'elle est associée et peut se synchroniser, *Avant de dissocier : aidez à décoder…* ouvre la comparaison du bloc (voir [CONTRIBUTING.md](../../CONTRIBUTING.md#no-code-needed), en anglais).

### Supprimer tout le contrôle parental

Deux confirmations, irréversible ; une sauvegarde des réglages est d'abord enregistrée.

### Bloqué ?

Le dernier de l'onglet : le sysmodule de récupération facultatif, pour un code PIN oublié avec une limite de 0 minute. Ⓐ l'ouvre dans *Boréale › Modules facultatifs*, qui l'installe.

### Forwarders

*Forwarders ›*, un écran à part, une ligne de *Sécurité* (aussi *Sécurité › Verrouiller le menu homebrew*) — un homebrew sur le menu HOME, avec son icône et son nom, lancé de là comme un jeu (un forwarder de NRO, comme sphaira les crée).

- **Une carte en haut** dit où en est le menu homebrew : verrouillé ou ouvert, ses chemins de retour (le forwarder de PlayGuard, les menus protégés, ceux jamais lancés depuis le menu HOME), ce qui l'ouvre encore sans le code PIN, et si le sysmodule de récupération est installé. Ⓐ dessus liste quoi faire, chaque action à portée d'un appui (l'étape suivante vers le verrou, protéger ou supprimer un forwarder qui l'ouvre sans code PIN, la vérification, la fiche de secours).
- **La liste par groupes :** celui de PlayGuard, les autres qu'il a créés (protégés ou non, dans une même carte : l'icône dit lequel), ceux d'une autre application, ceux qui ne sont plus sur le menu HOME. Un forwarder protégé a un cadenas sur son icône (une coche pour un menu vu en marche à travers son portail), un forwarder créé ici sans code PIN un cadenas ouvert orange.
- **Ⓨ** ouvre cette partie du guide (un QR code). Après avoir supprimé ou oublié un forwarder, ou changé ses heures sans code PIN, *Demander le code PIN* ou *Fermé une fois le temps de jeu du jour écoulé*, **ZR** le remet quelques secondes (réinstallé avec le même ID de programme, ou le réglage d'avant).
- **PlayGuard** en un appui : son icône et son nom, le forwarder lançant le `.nro` depuis lequel PlayGuard a été ouvert.
- **Un autre homebrew** (confirmé avec ce que le menu HOME affichera : son icône, son nom et son éditeur) : n'importe quel `.nro` du dossier `/switch` de la carte SD (et d'un dossier en dessous), listé de A à Z avec son éditeur, sa version et son dossier, ceux déjà sur le menu HOME marqués, son nom demandé d'abord (celui du `.nro`, à garder ou à changer). Son icône est celle du `.nro`, convertie dans le JPEG de 256 × 256 qu'affiche le menu HOME quand elle a une autre taille ou est un PNG (une manette à sa place quand le `.nro` n'en a pas), comme le fait sphaira. Un chemin qui contient un espace est passé au homebrew entre guillemets.
- **Les forwarders du menu HOME**, chacun avec son icône : ceux que PlayGuard a créés (Ⓐ : détails, renommer, changer l'éditeur, changer la version, reprendre le nom, l'éditeur et la version du `.nro`, réinstaller, supprimer) et ceux d'une autre application (détails, supprimer). Ⓐ ouvre une fiche par sections (*Ce forwarder*, *Au lancement*, *Protection*, *Installer et supprimer*) sous son icône et son état, chaque ligne avec son icône et ce qui est réglé (ses horaires ; un interrupteur pour *Demander le code PIN*, *Fermé une fois le temps de jeu du jour écoulé* et chaque option de lancement), *Supprimer* en rouge ; B ou un toucher en dehors la ferme. *Détails* liste ses règles de la même façon, puis son éditeur, sa version, son `.nro` et son ID de programme ; Ⓐ sur une règle (ou l'éditeur) la change, comme dans la fiche. Sous les forwarders protégés, une ligne dit ce que veut dire chaque icône qui y apparaît. Celui dont le `.nro` a disparu le dit ; celui supprimé dans les paramètres de la console reste listé jusqu'à ce qu'il soit réinstallé ou oublié. Réinstaller garde son ID de programme : l'entrée du menu HOME est remplacée, pas doublée ; un forwarder créé par un autre outil pour le même `.nro` est remplacé aussi. *Changer la version* règle la version que le menu HOME affiche pour lui (caractères imprimables, 15 au plus ; vidée, celle du `.nro` revient), et *Reprendre le nom, l'éditeur et la version du `.nro`* rend ce que le `.nro` dit de lui-même après un renommage ; les deux gardent l'ID de programme, l'icône, la protection et ses règles, et chacun est tracé dans le journal.
- **Protégé par le code PIN** (Ⓐ › *Protéger par le code PIN*, pour un forwarder créé par PlayGuard autre que le sien) : lancé depuis le menu HOME, le forwarder ouvre d'abord une petite porte (`config/playguard/gate.nro`, quelques centaines de kilo-octets que PlayGuard écrit depuis ses propres fichiers), qui affiche aussitôt l'écran du code PIN de la console, puis le homebrew une fois le bon code PIN entré ; B y ramène au menu HOME. Autour de l'écran du code PIN, celui de la porte : l'icône et le nom du homebrew, *Protégé par PlayGuard*, et l'issue (lancement, horaires libres, code PIN non saisi), à la manière de l'écran de chargement de PlayGuard, dans sa langue et son thème (*Préférences*) (`make gate-preview` le dessine sur un ordinateur). Il garde son ID de programme et son icône, et l'historique des modifications le note. Sa ligne montre ses règles en icônes, une par règle activée : une clé pour le code PIN, un cadenas ouvert pour des horaires sans code PIN, un carré (stop) pour des horaires où il ne s'ouvre jamais, un minuteur pour fermé une fois le temps de jeu du jour écoulé ; *Détails* (Ⓐ) les donne en toutes lettres. Il faut un code PIN sur la console. *Ne plus demander le code PIN* le demande d'abord, quel que soit le réglage *Protéger PlayGuard par le code PIN*, tout comme le supprimer ou le refaire sans code PIN (*Ajouter un forwarder* pour le même `.nro`). Seule l'icône du menu HOME est protégée : le `.nro` se lance toujours depuis le menu homebrew, sauf s'il est verrouillé (plus bas). Un forwarder protégé par un PlayGuard antérieur lance PlayGuard lui-même comme porte, ce qui fonctionne toujours ; *Tout réinstaller* le fait passer à la petite porte.
  - **Horaires sans code PIN** (Ⓐ sur un forwarder protégé) : tous les jours, du lundi au vendredi ou le week-end, d'une heure à une autre (y compris après minuit), ou *Du lundi au vendredi, et le week-end à part* (une plage pour chacun) ; *Détails* indique quand. Les régler demande le code PIN. Elles suivent l'horloge de la console, que les Paramètres de la console peuvent changer : dès qu'elle s'écarte de plus de 5 minutes de l'horloge réseau, la porte demande quand même le code PIN (*Pas d'horaires libres : l'horloge de la console diffère de l'horloge réseau*), et de même quand l'horloge réseau ne peut pas être lue pour la vérifier (*Pas d'horaires libres : l'horloge réseau ne peut pas être lue pour vérifier celle de la console*) ; *Temps de jeu › Horloge réseau* remet les deux à l'heure, sur une console sans Internet aussi.
  - **Heures où il ne s'ouvre jamais** (Ⓐ sur un forwarder protégé), réglées de la même façon : la porte dit alors *Pas à cette heure-ci* et les heures, et revient au menu HOME, même avec le code PIN (le coucher pour les homebrews). Elles passent avant les heures sans code PIN. Quand l'horloge de la console s'écarte de plus de 5 minutes de l'horloge réseau, il reste fermé dès que l'une des deux est dans ces heures, et la pause après les refus se compte à l'horloge réseau et à l'horloge continue de la console (qu'aucun réglage ne déplace) : changer l'heure ne les contourne pas.
  - **Fermé une fois le temps de jeu du jour écoulé** (Ⓐ sur un forwarder protégé) : quand la minuterie de la console n'a plus de temps aujourd'hui, la porte dit *Le temps de jeu du jour est écoulé* et revient au menu HOME, code PIN ou non. Désactivé tant qu'on ne le règle pas.
  - **Les règles sont dans le forwarder, pas sur la carte SD :** les horaires, la limite du jour et la pause après les refus vont dans les données du forwarder lui-même (sur la mémoire de la console) : un ordinateur ne peut pas ajouter d'horaires libres en modifiant un fichier ; en changer une refait le forwarder, en quelques secondes. Le forwarder garde aussi le SHA-256 de la porte (`config/playguard/gate-<empreinte>.nro`) : une porte modifiée sur la carte SD n'est pas lancée (erreur 2347-0100, [dépannage](troubleshooting.md#un-forwarder-protégé-affiche-lerreur-2347-0100)). Un forwarder protégé par un PlayGuard plus ancien lit ses règles sur la carte : ses horaires sans code PIN ne sont alors pas respectés, et la cloche propose *Refaire*.
  - **Une pause après des codes PIN refusés** (*Pause après des codes PIN refusés*, sous *Menu homebrew*) : cinq refus de suite (B sur l'écran du code PIN) et le forwarder ne le redemande plus pendant 15 minutes, la porte disant jusqu'à quand ; 3, 5 ou 10 essais et 15 minutes ou une heure, ou jamais. La cloche dit quel forwarder est en pause, sa ligne aussi (une icône pause, et jusqu'à quand) ; *Lever la pause* (Ⓐ dessus, code PIN demandé) le fait redemander aussitôt. Chaque pause et chaque levée figurent dans l'historique.
  - **Chaque tentative figure dans l'historique** : ouvert avec le code PIN, ouvert dans ses horaires, ou refusé (B sur l'écran du code PIN), à l'heure où c'est arrivé ; les tentatives d'un même type, un même jour, pour un même forwarder forment une seule entrée, avec leurs heures. La porte les note sur la carte SD ; PlayGuard les lit à son ouverture suivante. *Historique › Afficher › Homebrews et forwarders* ne montre que celles-ci, les forwarders et le verrou.
  - **Essais de la semaine** (dans *Historique* et sous *Menu homebrew*) : sur les sept derniers jours, les ouvertures de chaque forwarder, ses refus et quels jours, et les fois où il ne s'est pas ouvert ; gardés quatre semaines. Quand les refus de la semaine dépassent le double de ceux de la semaine d'avant (cinq au moins), la cloche le dit.
  - **L'écran de la porte en dit plus :** ses heures sans code PIN pendant qu'il le demande, et les refus du jour (en orange) pendant qu'il le demande et une fois refusé, sous *Demandez à un parent de saisir le code PIN*. Après *Protégé par PlayGuard*, une icône par règle qu'il porte, comme sa ligne dans PlayGuard : un cadenas ouvert (heures sans code PIN), un carré (heures où il ne s'ouvre jamais), un minuteur (le temps de jeu du jour). Une fois refusé, Ⓐ réessaie et Ⓑ ramène au menu HOME (attendre 15 secondes aussi), jusqu'à ce que la pause après les refus commence. Elle dit aussi jusqu'à quand il s'ouvre sans code PIN, quand une pause se termine (*dans 12 min*), le temps de jeu restant aujourd'hui (avec *Fermé une fois le temps de jeu du jour écoulé*) et le code d'erreur quand l'écran du code PIN ne peut pas s'ouvrir. Le contour de l'icône prend la couleur de l'issue. Si la porte venait à se bloquer en route vers le homebrew, elle se ferme au bout de 10 secondes, retour au menu HOME, plutôt que de laisser la console sur son écran.
  - **L'écran d'ouverture** (*Écran d'ouverture*, sous *Menu homebrew*) : lancée depuis le menu HOME, la porte ouvre d'abord le homebrew comme PlayGuard s'ouvre lui-même : centré sur le bleu nuit avec le cadran de Cadran à droite, l'icône du homebrew sur un léger halo turquoise, son nom, *Protégé par PlayGuard*, une barre qui se remplit et la marque de PlayGuard, son anneau tournant, en bas. Puis l'écran du code PIN de la console, et le homebrew aussitôt le bon code saisi (dans ses horaires libres, juste après la barre). Il dure 0,8 seconde, comme l'intro, ou 2, 3 ou 5 secondes, ou *Désactivé* (l'écran du code PIN aussitôt) ; Ⓐ ou Ⓑ passent le reste, et réessayer après un refus ne le remontre pas. Il est lu sur la carte SD à chaque lancement (`config/playguard/gate_wait.txt`) : le changer ne refait pas les forwarders.
- **Son icône depuis la bibliothèque PlayGuard ou l'album** (Ⓐ › *Changer l'icône*) : d'abord celle du `.nro` et les 35 icônes de PlayGuard, une par type de homebrew (émulateurs, jeux, sauvegardes, fichiers, installation, overlays, triches, mods, streaming, vidéo, musique…, aux couleurs de PlayGuard), celle que son nom suggère en premier (*Sauvegardes* pour JKSV, *Émulateurs* pour RetroArch) ; puis les 30 captures les plus récentes de l'album en grille, chacune telle que l'icône qu'elle donnerait, celle en place cochée, X passant d'une partie à l'autre ; à côté, l'icône que montre le menu HOME maintenant et celle qu'il montrera, le jeu où la capture a été prise et quand (*Aujourd'hui*, *Hier*, à la seconde près quand deux ont été prises la même minute). L et R déplacent le carré de l'icône le long de la capture (cinq positions, de son bord gauche à son bord droit), Y reprend celle du `.nro`, A celle qui a le focus : elle devient le JPEG de 256 × 256 du menu HOME. La réinstallation la garde, son cadre aussi. Un forwarder protégé par le code PIN porte le bouclier de PlayGuard avec un trou de serrure dans le coin de son icône, quelle qu'elle soit, sur un coin éclairé par l'aurore et un fin liseré à ses couleurs : le menu HOME montre ainsi ceux que PlayGuard garde ; l'aperçu le montre aussi.
- **Son icône depuis une image de la carte SD** (Ⓐ › *Changer l'icône*, la troisième partie, *Images de la carte SD*) : déposez des fichiers JPEG ou PNG dans `config/playguard/icons` sur la carte SD (depuis un PC, ou par FTP) ; ils arrivent en grille après l'album, par nom. Une image devient l'icône avec son carré découpé au milieu (L et R le déplacent le long d'une image qui n'est pas carrée), mis à 256 × 256 et écrit en JPEG du menu HOME ; l'aperçu montre le résultat avant que A le garde, Y reprend celle du `.nro`. Jusqu'à 40 images de 8 Mo et 4096 pixels de côté au plus sont lues ; tout autre fichier (WebP, GIF, un document) est écarté et compté sous la grille, et une image illisible le dit. Le dossier est créé à l'ouverture de la feuille, qui dit où déposer les fichiers tant qu'il est vide.
- **Icônes et langues :** une icône d'une autre taille, un PNG, ou un JPEG avec des données EXIF ou un codage progressif (le menu HOME les affiche en « ? ») devient un JPEG 256 × 256 simple. Les données de contrôle du forwarder ne déclarent que l'anglais américain, la langue de sa seule icône : l'icône s'affiche donc sur une console réglée dans n'importe quelle langue.
- **Au lancement** (Ⓐ sur un forwarder, comme les options de forwarder de sphaira) : *Choisir un utilisateur au lancement* (désactivé par défaut) demande quel utilisateur joue à son démarrage, comme le fait un jeu : son temps de jeu est alors celui de cet utilisateur dans *Activité* (le profil d'un parent laisse les statistiques de l'enfant telles quelles) ; la limite de temps de jeu de la console le compte toujours, quel que soit le joueur, comme pour tous les jeux. *Captures d'écran* et *Capture vidéo* (activées par défaut) laissent le bouton Capture les prendre. Chaque interrupteur demande le code PIN et refait le forwarder (le même ID de programme), et figure dans l'historique des changements ; *Détails* les liste.
- **Protéger tous les forwarders par le code PIN** et **Tout réinstaller** (l'icône et la version d'un nouveau `.nro`, la porte de ce PlayGuard, un forwarder supprimé du menu HOME remis) : en un appui chacun.
- **Verrouiller le menu homebrew** (*Menu homebrew*, en bas de l'écran) : ni l'album ni un jeu lancé en maintenant R n'ouvrent plus le menu homebrew, donc un homebrew ne se lance plus que depuis son forwarder, qui peut demander le code PIN.
  - **Étape par étape :** tant qu'il ne peut pas être verrouillé, Ⓐ liste les étapes, numérotées, la suivante en orange et à un appui (*Étape suivante*) : un code PIN, les patchs de signature, le forwarder de PlayGuard, un menu homebrew protégé par le code PIN (sphaira trouvé dans `/switch`, sinon hbmenu, créé protégé d'un coup), lancé une fois depuis le menu HOME ; la liste revient après chaque étape qui crée un forwarder.
  - Il faut deux accès vers PlayGuard depuis le menu HOME : son propre forwarder, et un forwarder d'un menu homebrew (sphaira ou hbmenu, d'après le nom du `.nro`) protégé par le code PIN, qui garde tous les homebrews, boutique comprise, à un code PIN près. Il faut aussi un code PIN sur la console et les patchs de signature dont les forwarders ont besoin. D'ici là, Ⓐ dit ce qui manque.
  - L'accès par le menu ne compte qu'une fois vu en marche : lancé une fois depuis le menu HOME, le code PIN saisi à son portail (le journal du portail le dit, lu à l'ouverture de PlayGuard et au verrouillage). Un menu protégé jamais lancé ainsi est signalé comme tel.
  - Verrouiller affiche les vérifications sous forme de liste (une coche turquoise pour ce qui est prêt, un triangle orange ou corail pour ce qui ne l'est pas) et demande de maintenir Ⓐ 2 secondes sur *Verrouiller* (ou le doigt dessus), une barre se remplissant pendant ce temps ; relâché avant, rien ne change. Vient ensuite la **fiche de secours** (écrite aussi dans `config/playguard/rescue.html`, une page à ouvrir et imprimer sur un ordinateur, dans la langue de l'interface, avec le QR code) : comment l'annuler depuis un ordinateur, ou avec le sysmodule de récupération s'il est installé, et un QR code vers l'aide ([plus bas](troubleshooting.md#menu-homebrew-verrouillé)) ; *Vérifier le menu homebrew* la propose aussi.
  - Sur emuMMC (ou sur un sysMMC avec un emuMMC configuré), il prévient que le verrou est sur la carte SD, donc lu par les deux systèmes, alors que les forwarders sont propres à chacun : l'autre système n'a aucun de ces chemins de retour.
  - Tant que c'est verrouillé, supprimer le forwarder de PlayGuard, ou le dernier menu protégé (ou lui retirer son code PIN), est refusé : déverrouillez d'abord. Supprimer l'un de plusieurs menus protégés demande confirmation, en corail, en nommant ceux qui restent.
  - Avant de verrouiller, il propose de protéger d'un coup les forwarders créés par PlayGuard qui ne le sont pas encore, et indique ceux qui lanceraient encore des homebrews sans le code PIN (un menu non protégé, ou un forwarder créé par une autre application), ceux qui écrivent sur la carte SD (un explorateur de fichiers, un installeur comme Cyberfoil ou Goldleaf, un serveur FTP : ils pourraient modifier le fichier du verrou), et si uLaunch est installé (il lance les homebrews à sa façon, que le verrou n'atteint pas).
  - Le code PIN refusé trois fois ou plus le même jour au portail d'un forwarder est signalé dans la cloche (quel forwarder, quel jour, combien de fois).
  - Quand l'écriture d'un fichier échoue, l'erreur dit pourquoi quand c'est possible : la carte SD pleine, ou rien ne peut y être écrit (son verrou, ou le bit d'archive que corrige *Tools* de hekate). Un fichier du lien distant refusé par la carte SD, ou la version d'un module qu'on vient d'installer, est signalé aussi, et noté dans le journal avec sa raison.
  - *Vérifier le menu homebrew* montre ce qu'Atmosphère lira (si l'album et un jeu lancé avec R ouvrent le menu homebrew), les accès de secours, les patchs de signature, la version d'Atmosphère du verrouillage et le sysmodule de récupération ; le rapport de diagnostic contient la même chose. Non verrouillé, il le dit d'abord et propose *Verrouiller*, avec les étapes qui restent (la fiche de secours reste) ; un sysmodule de récupération pas à jour, le PlayGuard avec lequel il a été installé et comment le remplacer (*Mettre à jour le module* quand ce build l'embarque). Sur l'emuMMC, ou sur la sysMMC avec une emuMMC configurée, il précise que l'autre système lit aussi le verrou, sans les forwarders installés ici.
  - Ce sont quelques lignes à la fin de `atmosphere/config/override_config.ini`, entre deux commentaires de PlayGuard ; le reste du fichier n'est pas touché, et l'original est gardé dans `config/playguard/override_config.ini.backup`. Atmosphère relit le fichier à chaque lancement d'un programme : pas de redémarrage. Déverrouiller retire ces lignes et réécrit les valeurs d'Atmosphère pour les clés que le reste du fichier ne fixe pas (Atmosphère garde ce qu'il a lu jusqu'au redémarrage de la console).
  - Verrouiller et déverrouiller demandent le code PIN, quel que soit le réglage *Protéger PlayGuard par le code PIN*, et figurent dans l'historique. Tant que c'est verrouillé, PlayGuard vérifie à chaque ouverture que les deux accès sont toujours là ; la cloche signale celui qui manque. Un verrou retiré du fichier en dehors de PlayGuard (un ordinateur, un homebrew) est signalé dans la cloche et l'historique ; PlayGuard ne le remet jamais de lui-même, supprimer le fichier étant la sortie de secours depuis un ordinateur. Supprimer un forwarder (Paramètres › Gestion des données, sans code PIN) ne lève jamais le verrou : cela retire seulement un accès.
  - Depuis un ordinateur : supprimez `atmosphere/config/override_config.ini` (ou remettez la sauvegarde), puis redémarrez la console.
  - Avec le sysmodule de récupération installé (facultatif, [sysmodule/README.md](../../sysmodule/README.md)), une requête `RESCUE` le lève aussi au démarrage, tout comme une mise à jour d'Atmosphère depuis le verrouillage (les patchs de signature peuvent avoir du retard, et aucun forwarder ne démarre sans eux) : PlayGuard le signale à l'ouverture suivante et propose de reverrouiller.
- **Un forwarder supprimé en dehors de PlayGuard** (dans les Paramètres) : noté une fois dans l'historique, et dans la cloche tant que ça dure, avec *Réinstaller* ou *Oublier* sur sa ligne.
- **Dans les sauvegardes des réglages** (*Historique › Sauvegardes*) : ce que PlayGuard a créé et si le menu homebrew était verrouillé. Restaurer une sauvegarde propose, après le reste, de remettre les forwarders qui ne sont plus sur le menu HOME (protégés comme avant, avec leurs heures et leur icône) ; le verrou est seulement signalé, à refaire depuis cet écran.
- **Patchs de signature :** la console ne lance un forwarder qu'avec des patchs de signature de fs et du loader (sys-patch, ou des fichiers sigpatch), chaque motif que sys-patch prévoit pour ce firmware étant appliqué. Quand ils manquent, ou que sys-patch en a laissé un de côté (un sys-patch plus ancien que le firmware), l'écran le dit au-dessus de la liste en nommant ce qui n'est pas patché, et ajouter un forwarder, créer celui de PlayGuard ou tout réinstaller préviennent d'abord que le forwarder ne démarrerait pas encore : l'ajouter quand même (il démarrera une fois les patchs en place), ou annuler. Le verrouillage du menu homebrew les attend aussi (*Console › Patchs de jeux* donne le détail). Des fichiers sigpatches laissés à côté de sys-patch sont signalés, et *Console › Patchs de jeux* les met de côté (déplacés, jamais supprimés). Chaque forwarder garde le chargeur avec lequel il a été construit, et un forwarder protégé le badge qu'il porte : ceux faits par un PlayGuard plus ancien avec un autre chargeur ou un autre badge sont proposés à refaire (la cloche, *Security › Forwarders*). Le `.nro` reste où il est ; supprimer un forwarder n'y touche jamais.
- **Temps de jeu :** lancé depuis son icône, un homebrew tourne comme un jeu : le temps de jeu le compte et le suspend comme n'importe quel jeu une fois le temps écoulé, et Activité le liste. PlayGuard reste accessible depuis le menu des homebrews.
- Chaque modification demande le code PIN quand *Protéger PlayGuard par le code PIN* le prévoit, est refusée en lecture seule et figure dans l'historique. Ce que PlayGuard a créé est gardé par système (sysMMC / emuMMC), dans `forwarders.json`.

## Historique — ce que PlayGuard a changé, et les sauvegardes

*[L'essayer dans le simulateur ›](https://guard.boreale.dev/simulator/?tab=history&utm_source=github&utm_medium=docs)*

**En haut**, combien de modifications sont enregistrées et le jour de la dernière sauvegarde, en tuiles, les mêmes qu'en haut de *Préférences* ; la dernière sauvegarde passe à l'orange quand il n'y en a aucune, ou aucune depuis 30 jours.

### Historique des modifications

- Les 500 dernières modifications faites par PlayGuard (limites, niveau de restriction, code PIN, déverrouillages, dissociation, horloge, restaurations, mise en pause ou reprise du décompte…) et ce qu'il a vu changer en dehors de lui, regroupées par jour (*Aujourd'hui*, *Hier*, puis le jour et la date), avec l'heure et depuis où ; une limite changée pour un seul jour nomme ce jour.
- Une modification **refusée** par la console apparaît aussi, en orange, avec l'erreur de la console et ce qui était demandé (jamais remise : rien n'a changé).
- *Afficher* ne garde qu'un type (temps de jeu, restrictions, sécurité et appli, vu en dehors de PlayGuard, refusé par la console) ; *Exporter ce qui est affiché* l'écrit dans `exports/` en CSV, JSON, XLSX ou PDF.
- Ⓐ sur une modification l'affiche et, pour une valeur, **remet la précédente** — avec le même déverrouillage et le même code PIN que toute modification, en signalant si elle a changé depuis.
- Chaque modification garde la version de PlayGuard qui l'a faite (une version de développement : dite telle, avec son commit et, pour la version d'une pull request, son numéro) ; une modification enregistrée par une version plus récente de PlayGuard apparaît comme *Autre modification*.

### Sauvegardes

- **Sauvegarder / restaurer les réglages** sur la carte SD : niveau de restriction, réglages personnalisés, mode VR, organisme de classification, limites quotidiennes, alarme « temps écoulé » (avec les actions avancées activées), et pour mémoire le bloc brut du minuteur — jamais le code PIN.
- La restauration liste ce que contient la sauvegarde, chaque réglage avec « maintenant → sauvegarde », et laisse cocher ce qui est réécrit (ce qui diffère est coché au départ ; ce qui est déjà identique est seulement listé). Une seule confirmation nomme ce qui sera écrit ; les limites quotidiennes passent toujours par le déverrouillage du temps de jeu. Les forwarders qui ne sont plus sur le menu HOME forment un élément de plus. Rien à changer : elle le dit simplement, sans déverrouillage ni écriture. Une alarme du coucher que la sauvegarde avait activée est listée comme non réécrite.
- Nombre de sauvegardes conservées au choix.

## Console — les jeux installés, ce que fait tourner la console

*[L'essayer dans le simulateur ›](https://guard.boreale.dev/simulator/?tab=console&utm_source=github&utm_medium=docs)*

**En haut**, ce que fait tourner la console en tuiles, sous *Système* (le firmware, Atmosphère, hekate quand il est sur la carte SD et sys-patch quand il est installé ; Ⓐ ouvre ses notes de version), puis *Jeux installés* en tuile juste dessous (elle dit combien de jeux la dernière vérification a examinés, *208 jeux, tous OK*, ou ce qui demande un coup d'œil, avec le nombre dans son coin), puis les lignes de la console, la compatibilité en premier (une coche turquoise seule quand PlayGuard a été vérifié sur ce firmware, sinon un triangle et ce qui ne va pas).

### Jeux installés

Une ligne en fin d'écran ouvre *Tous les jeux* (chaque jeu joué, tous les comptes, depuis toujours).

*Jeux installés* (une tuile de *Console*) trouve les jeux que le menu HOME ne peut pas lancer ou afficher — une icône qui charge sans fin, un « ! », un cadre en pointillés — avec ce qui ne va pas et quoi faire, sous l'icône du jeu, et le nombre de jeux installés qui ont un problème.

**Ce qu'il trouve :** nom et icône illisibles, jeu absent derrière sa mise à jour, plus rien d'installé, fichiers manquants, données corrompues repérées par la console, firmware plus récent requis par le jeu ou seulement par sa mise à jour, clés trop récentes pour le firmware, licence (ticket) manquante, console qui réclame une mise à jour retirée, carte SD illisible, lancement refusé par la console. Quand la console refuse l'une des questions de PlayGuard sur un jeu, il est présenté comme *Vérification incomplète* (un avertissement, avec pour seule proposition de vérifier de nouveau) : un appel qui échoue n'est jamais pris pour un manque, et ne mène jamais à une suppression.

**La liste a une section par solution**, chacune avec son nombre et quoi faire, les jeux au même problème regroupés (deux jeux au même nom se distinguent par leur version ou leur Title ID) :

| Section | Ce qu'elle contient |
|---|---|
| **Réparables ici** | Ce que PlayGuard répare |
| **À vérifier** | Des données dont la console doute : la vérification dit s'il faut réinstaller le jeu |
| **À réinstaller** | Fichiers manquants ou inutilisables, ou données trouvées corrompues : supprimer, puis réinstaller |
| **Firmware ou carte SD** | Le jeu va bien, la console non |

- **Vérifier les données :** le résultat de la vérification des données reste attaché au jeu tant que la même version est installée : corrompues, il passe dans *À réinstaller* en *Corrompu (vérifié)*, avec la date et le code de la console ; intactes, il quitte la liste. *Vérifier ces jeux* vérifie toute la section *À vérifier*, un jeu après l'autre dans un seul dialogue, leurs jaquettes au-dessus (*jeu 2 sur 5*), puis dit combien sont corrompus, intacts ou n'ont pas pu être vérifiés, avec la suppression des jeux corrompus à portée de main.
- **Plusieurs jeux à la fois :** Ⓨ sélectionne des jeux (une coche devant) ; dès le premier, une ligne au-dessus des sections dit combien, et A dessus sélectionne aussi une section entière, puis une seule action pour tous : vérifier leurs données, ou les supprimer (leur liste enregistrée d'abord, une seule question, un seul code PIN).
- **En supprimer plusieurs :** les jaquettes s'envolent à mesure que chaque jeu part (un « ! » corail sur celui qui reste), la barre un segment par jeu (jusqu'à 20) ; à la fin, combien ont été supprimés et ce que cela a libéré, et le dialogue se ferme tout seul. S'il en reste : leurs jaquettes cerclées de corail, et *Réessayer* pour eux.
- **Sous *À réinstaller*,** leur liste peut être enregistrée (JSON et texte, dans le dossier des exports : nom, Title ID, version, problème), et tous peuvent être supprimés d'un coup après une seule question et un seul code PIN : la liste est d'abord enregistrée, puis les jeux sont supprimés pour qu'un installeur ne les compte plus comme installés.
- **Les actions :** quand une action est la solution, c'est le premier bouton du dialogue ; les autres suivent : accepter à nouveau la version installée (quand la console réclame une mise à jour retirée), supprimer seulement la mise à jour ou un contenu additionnel, vérifier si les données sont corrompues (la vérification de la console, avec sa progression et un bouton Annuler), ou supprimer le jeu.
- Les versions sont affichées comme le jeu les affiche (*version 1.4.0*, *mise à jour n°4*) ; après une réparation, un message dit si le jeu fonctionne de nouveau. Les sauvegardes restent toujours ; chaque modification figure dans l'historique.
- **Quand il vérifie :** la dernière vérification s'affiche tout de suite ; seuls les jeux dont l'entrée a changé sont ensuite revérifiés (tous une fois par jour, après une mise à jour du firmware, ou avec Ⓧ *Vérifier à nouveau*), chacun affiché dès qu'il est vérifié. Ⓧ *Vérifier à nouveau* ouvre un dialogue : les jaquettes des jeux qui défilent, une barre et le compte ; *Annuler* s'arrête après le jeu en cours, ce qui a été vérifié reste. Sans jeu encore listé, les jaquettes défilent dans la carte pendant la vérification.
- **Tout va bien :** une carte dit combien de jeux semblent en bon état et quand ils ont été vérifiés, avec un seul *Vérifier à nouveau* (le pied d'écran ne le répète pas) et, dessous, *Tous les jeux* (ce que liste l'onglet Activité). La durée de la vérification va dans le rapport de diagnostic, pas à l'écran.
- Plusieurs jeux cassés à la fois orientent vers la carte SD ou vers un jeu installé depuis l'autre mémoire (sysMMC / emuMMC).
- Ⓡ présente les jeux en **liste** ou en **jaquettes** (icône, nom et problème ; le choix est gardé), comme *Tous les jeux*.

### Les lignes de la console

- **Firmware, Atmosphère, hekate** (quand son `bootloader/update.bin` est sur la carte SD) **et sys-patch** (quand il est installé ; sa version d'après son `config/sys-patch/log.ini`), chacun une tuile avec la version installée, qui passe à l'orange quand la dernière recherche de mises à jour en a trouvé une plus récente (gardée sur la carte SD dans `cache/sys_latest.json` : la tuile l'affiche dès l'ouverture de PlayGuard, avant toute nouvelle vérification), nommée après elle (*23.0.1 · 23.1.0 disponible*, avec le nombre de versions de retard quand il y en a plus d'une ; la tuile bordée d'orange) ; un seul indicateur par tuile, en orange, quelle qu'en soit la cause : quand le firmware le plus récent demande d'abord un Atmosphère ou un hekate plus récent, ou n'est pas encore pris en charge, les notes de version du firmware (Ⓐ) et la cloche de notifications disent pourquoi. Sur l'écran des notes de version, l'avertissement du firmware (pourquoi il demande un Atmosphère ou un hekate plus récent) ne s'affiche que sur l'onglet de la version concernée, et une version plus récente du firmware, d'Atmosphère ou de hekate a un bouton pour ouvrir **AIO Switch Updater** (télécharger ou mettre à jour) et, pour le firmware, **Daybreak** (installer), chacun seulement quand son `.nro` est sur la carte SD ; PlayGuard lui passe la main (comme pour *Boréale*) quand il a été lancé depuis le menu homebrew, sinon il dit de l'ouvrir depuis là.
- **Notes de version :** Ⓐ sur chacun les ouvre : un onglet pour la version installée, un pour chaque version plus récente (cinq au plus) et des versions plus anciennes dans les onglets restants (six en tout ; Ⓛ / Ⓡ pour passer de l'un à l'autre), ouvert sur la suivante, avec des étiquettes (une coche pour la version installée, une étincelle pour une plus récente, le firmware le plus récent pris en charge, correctifs de sécurité, contrôle parental modifié), les notes telles que publiées (en anglais), *Voir en ligne* (un QR code) et leur date de récupération. Celles d'Atmosphère, de hekate et de sys-patch viennent de leurs releases GitHub (celles de sys-patch de `impeeza/sys-patch`), celles du firmware de switchbrew ; elles sont gardées sur la carte SD pour une lecture hors ligne et récupérées à nouveau une fois par jour (Ⓧ pour le faire tout de suite).
- **Compatibilité**, puis **stockage** (emuMMC ou sysMMC, avec une icône d'information quand l'autre système a son propre contrôle parental : Ⓐ explique).
- Le **vrai numéro de série** de la console, le milieu caché, sur une seule ligne (en orange avec une icône d'avertissement en emuMMC quand Atmosphère ne le masque pas, ce que Ⓐ explique d'abord) : s'il est masqué, lu dans la sauvegarde du PRODINFO qu'Atmosphère garde dans `atmosphere/automatic_backups/` (celle de cette console, d'après son identifiant, quand la carte SD en contient plusieurs). Ⓐ sur son icône d'info l'affiche en entier et dit d'où il vient.
- **Patchs de jeux** (sys-patch ou fichiers sigpatches, avec une recommandation de sys-patch quand seuls des fichiers sont utilisés : une icône d'information, ou d'avertissement quand quelque chose est à vérifier, que Ⓐ explique).

## Boréale — le lien distant, les modules facultatifs, les autres homebrews

*[L'essayer dans le simulateur ›](https://guard.boreale.dev/simulator/?tab=boreale&utm_source=github&utm_medium=docs)*

Ce que PlayGuard partage avec les autres homebrews Boréale, dans un onglet à part : *Accès à distance*, *Modules facultatifs* et *Homebrews Boréale*.

### Accès à distance

*Accès à distance ›*, la première ligne de l'onglet *Boréale* : un lien facultatif avec un broker MQTT et Home Assistant sur votre réseau local, réglé depuis l'application et désactivé par défaut ([le guide Home Assistant](../home-assistant.fr.md)). Les réglages du broker (son adresse, l'utilisateur, la version de MQTT, le nom de la console : l'écran que partagent les autres homebrews Boréale), que faire des ordres (demander sur la console, les exécuter, les refuser), s'ils peuvent changer le temps de jeu (activé par défaut), la découverte Home Assistant, les informations de la console elle-même (modèle, versions, stockage, batterie, réseau, jeux et l'icône de chacun ; le numéro de série seulement avec *Publier le numéro de série*), des QR codes qui installent l'intégration PlayGuard depuis la Marketplace et ajoutent la console (une fois installée, sa version et sa nouvelle version), les vérifications réseau de l'agent (chercher les nouvelles versions et comparer l'horloge à un serveur de temps une fois par jour, toutes deux actives par défaut, et le serveur de temps, le même que *Minuteur › Horloge réseau* : le choisir à l'un des deux endroits change les deux), l'état en direct, *Synchroniser maintenant* et le journal (un écran à part : filtre, export).

### Modules facultatifs

La section *Modules facultatifs* de l'onglet *Boréale*, une ligne par module (son état à droite ; Ⓐ ouvre son écran) : installer, mettre à jour, lancer au démarrage ou supprimer le sysmodule de récupération (son propre écran, une liste comme celui de l'agent) et l'agent Boréale, commun à tous les homebrews Boréale : il garde la connexion au broker quand PlayGuard est fermé, reçoit les ordres et vérifie les mises à jour (son propre écran, le même que dans les autres applications Boréale : on peut aussi le démarrer et l'arrêter), depuis les copies que contient PlayGuard (sans ordinateur). Chaque changement demande le code PIN quand *Protéger PlayGuard par le code PIN* le fait. Un module que cette version de PlayGuard ne contient pas et qui n'est pas installé n'a pas de ligne, et la section disparaît quand aucun des deux n'est là.

### Les homebrews Boréale

La section *Homebrews* de l'onglet *Boréale* liste les homebrews de la famille Boréale installés sur la console, tels que chacun s'ajoute à son démarrage (`config/boreale/apps/`), PlayGuard en premier, chacun avec sa version. Ⓐ sur un autre le lance une fois PlayGuard fermé ; quand PlayGuard n'a pas été lancé depuis le menu des homebrews, un message dit de l'ouvrir de là. Un homebrew supprimé de la carte SD quitte la liste.

## Préférences

*[L'essayer dans le simulateur ›](https://guard.boreale.dev/simulator/?tab=preferences&utm_source=github&utm_medium=docs)*

- Ce qui règle PlayGuard lui-même :
  - En tuiles d'abord : langue (toutes celles de la console, ou celle de la console), thème (sombre par défaut, clair, ou celui de la console), taille du texte (automatique / normale / plus grande) et la palette.
  - **La semaine commence le** : le premier jour de la semaine, que suivent les jours du minuteur de jeu, les heures de jeu des 7 derniers jours et les alarmes de coucher par jour. Tant qu'on n'a pas choisi, c'est le jour que donne la langue (dimanche pour l'anglais, le français canadien, le japonais, le coréen, le portugais et le chinois ; lundi pour l'allemand, l'espagnol, le français, l'italien, le néerlandais et le russe) ; le changer déplace les jours, pas les limites.
  - **La palette** (une tuile, avec le thème) : les couleurs de PlayGuard (*Par défaut*), les palettes fournies avec lui (contraste élevé sombre et clair, Océan, Améthyste, Sable, une par saison et par fête, et *Au fil des saisons*, qui suit le calendrier) ou un thème à vous copié dans `config/playguard/themes/` sur la carte SD, appliquée tout de suite : un fichier, ou un dossier avec des images (un fond derrière chaque écran, un logo, l'image de l'écran de chargement, des décorations, des particules qui ne bougent que si les *Effets visuels* permettent le mouvement). Chaque ligne de la liste montre les couleurs de la palette et son motif. Comment en écrire un : [themes.md](themes.md).
  - **Même apparence que les autres homebrews Boréale** (activé par défaut) : la langue, le thème, la taille du texte et les effets visuels sont partagés avec les autres homebrews Boréale de la console (`config/boreale/prefs.conf`). Au lancement, PlayGuard reprend ceux qu'un autre homebrew a choisis, et un changement fait ici gagne les autres à leur prochain lancement. Désactivé, PlayGuard garde les siens.
  - **Ouvrir sur**, sous la barre latérale : l'onglet sur lequel PlayGuard s'ouvre (*Aujourd'hui* par défaut ; une valeur que cette version ne connaît pas retombe sur *Aujourd'hui*).
  - **Décor de saison** (activé par défaut) : du 1er au 28 décembre, une guirlande de lumières en haut, des sapins en bas, de la neige et un traîneau par-dessus les écrans, et un message les 24, 25 et 26 décembre. Désactivé, les écrans restent sobres quel que soit le jour.
  - **Démarrer sur l'écran enfant** : PlayGuard s'ouvre sur l'écran enfant (*L'écran enfant*), désactivé par défaut ; le parent y entre avec Ⓐ et le code PIN.
  - **L'intro** au lancement : l'écran de chargement (son icône à l'anneau tournant, la barre, le cadran de Cadran à droite) pendant 0,8 seconde (activée par défaut ; Ⓐ *Passer* la termine, Ⓑ *Quitter* ferme PlayGuard, les deux dans les aides ; désactivée, PlayGuard s'ouvre dès qu'il est prêt).
  - Un **rappel mensuel pour soutenir PlayGuard** (sous le décor de saison ; activé par défaut, jamais le premier mois ni juste après une mise à jour ; *Ne plus afficher* sur le rappel ou cet interrupteur le désactive pour de bon, mises à jour comprises).
- Les messages qu'il affiche : les types de notifications (voir [plus haut](#comportement-des-entrées)).
- Un réglage qui ne concerne qu'une fonction est à côté d'elle : le temps en plus dans *Temps de jeu*, la réactivation dans *Sécurité*, la vérification de l'horloge dans *Temps de jeu › Horloge réseau*. L'historique des modifications et les sauvegardes ont leur onglet, [Historique](#historique--ce-que-playguard-a-changé-et-les-sauvegardes) ; sa mise à jour, *Premiers pas* et *Aide et diagnostic* sont dans *À propos* ; le lien distant, les modules facultatifs et les autres homebrews Boréale dans *Boréale*.

## À propos

*[L'essayer dans le simulateur ›](https://guard.boreale.dev/simulator/?tab=about&utm_source=github&utm_medium=docs)*

### Version et mises à jour

- En haut, sa carte : la marque, le nom, la version.
- PlayGuard installé, sur la carte en haut de *À propos* : version (en ambre quand une plus récente est sortie ; Ⓐ sur la carte ouvre ses **notes de version**).
- **Recherche d'une mise à jour** maintenant ; *Rechercher les mises à jour chaque jour* au lancement, sous *Mises à jour* aussi.
- *Mettre à jour avec* : dans PlayGuard, qui télécharge la version, la vérifie, se remplace et redémarre, ou sphaira, le Homebrew App Store ou à la main (dans PlayGuard par défaut ; demandé à la première mise à jour seulement si le réglage est vide). Passer la main à un store demande le code PIN comme une modification (*Protéger PlayGuard par le code PIN › Avant une modification*), et toujours quand le menu homebrew est verrouillé : un store lance n'importe quel homebrew. Installé depuis le Homebrew App Store ou l'App Store de sphaira, c'est le store qui est recommandé, pour qu'il suive la version ; quand son catalogue n'a pas encore la nouvelle version (il la publie après une vérification, souvent quelques jours plus tard), PlayGuard le dit et propose de se mettre à jour lui-même. *Entrée dans le menu GitHub de sphaira* (dans *Préférences*, activé par défaut) garde PlayGuard dans le menu *GitHub* de sphaira, qui a chaque version dès sa sortie : avec elle, *Mettre à jour avec › sphaira* y renvoie, sans passer par le store.
- Tant qu'une version plus récente est connue, PlayGuard s'ouvre sur **PlayGuard X.Y.Z est disponible** (sa date et ses notes) : *Mettre à jour*, ou *Plus tard* pour 1 jour, 1 semaine ou 30 jours au plus.
- Les notes de version sont celles de PlayGuard, sur le même écran que celles d'Atmosphère et de hekate dans *Console* : depuis ses versions GitHub, un onglet par version (l'installée, les plus récentes, les plus anciennes), chacune avec ses points forts en cartes et tous ses changements, gardées sur la carte SD pour une lecture hors ligne (celles de la version installée sont aussi dans l'application, quand rien n'a encore été récupéré).
- Après une mise à jour, PlayGuard s'ouvre une fois sur **Nouveautés de la X.Y.Z** (les mêmes points forts, puis les QR codes).

### Aide et diagnostic

Sous *Aide* : *Aide et diagnostic ›*, un écran à part (et *Développeur ›* en mode développeur) :

- **Pour commencer** : *Premiers pas* et *Envoyer un rapport…* (ce qu'il fait est dit dessous).
- **Premiers pas** rouvre le guide (avec une étape *Dissocier l'application mobile* tant qu'elle est associée, une étape *Réactiver l'alarme « temps écoulé »* tant qu'elle est désactivée, une étape *Protéger PlayGuard* une fois le code PIN défini — le choix *Protéger PlayGuard par le code PIN* —, et un interrupteur pour qu'il ne s'ouvre plus au lancement). Sous *Fermer*, *Soutenir PlayGuard* affiche les QR codes de soutien.
- **Diagnostic** : **Exporter un rapport de diagnostic**, ou **l'envoyer en ligne** (*Envoyer un rapport…* ; voir [Signaler un bug](troubleshooting.md#signaler-un-bug)), et le *Compte GitHub* avec lequel il part (affiché une fois connecté ; se déconnecter le retire de la console).

### Développeur

*Développeur ›*, sous *Aide*, une fois le mode développeur activé (sept appuis sur Ⓨ sur *À propos › Version* ; l'interrupteur *Mode développeur* de l'écran le désactive). Un écran à part, en sections :

- **Développeur** : *Mode développeur*, *Mode lecture seule* et l'installation d'un autre build.
- **Système** : les versions du firmware, d'Atmosphère et de PlayGuard, comment PlayGuard a été lancé (une application par-dessus un jeu ou par son icône HOME, ou une applet) et son dossier des données.
- **Rapports** : le rapport de diagnostic, vider le cache et supprimer les fichiers journaux.
- **Mesures** : l'enregistrement du minuteur, les statistiques d'image, la lueur d'arrière-plan, le chiffrement et son test de vitesse.
- **Firmware** : l'auto-test de la console, la comparaison du bloc du temps de jeu, l'écran du firmware et les migrations rejouées. Voir [Mode développeur](troubleshooting.md#mode-développeur-examiner-un-nouveau-firmware).

### Crédits

*Crédits et licence ›* : qui l'a fait, sur quoi il s'appuie, sa licence et son code source en QR code, dans une seule fenêtre. Puis comment **soutenir PlayGuard** ([GitHub Sponsors](https://github.com/sponsors/JigSawFr), [Ko-fi](https://ko-fi.com/jigsawfr), affichés en QR codes à scanner avec un téléphone), et un petit *Made in France* 🇫🇷.

## Sûr par conception

**Écriture sûre de la limite.** Écraser la configuration du minuteur pendant son décompte déstabilise Atmosphère. PlayGuard vérifie donc l'état d'abord ; si le minuteur est actif, la confirmation indique que le contrôle parental sera déverrouillé temporairement — avec le code PIN enregistré, **inutile de vous en souvenir**. Un seul appui déverrouille, vérifie que le système confirme bien le déverrouillage, écrit, puis **reverrouille aussitôt** (ou le propose, si *Réactiver le contrôle parental après une modification* est désactivé). La couche service revérifie l'état juste avant d'écrire : aucun écran ne peut contourner cette protection.

> [!CAUTION]
> Une limite inférieure au temps déjà joué aujourd'hui suspend le jeu dès que le contrôle parental est reverrouillé. La confirmation le signale quand c'est le cas.

**Plus de plantage en 22.5.** `pctl:a`, le service privilégié du contrôle parental, n'accepte **qu'une seule session**. Les anciennes versions de l'application d'origine la gardaient ouverte : l'écran PIN du menu HOME (ou l'applet PIN) ne pouvait pas l'obtenir et Atmosphère pouvait planter. PlayGuard ouvre la session pour chaque action et la libère aussitôt ; les rafraîchissements périodiques s'arrêtent quand l'application est en arrière-plan. *(Diagnostic du [fork d'anbingxi](https://github.com/anbingxi/NX-Pctl-Manager/tree/diag/fw22-5-readonly).)*

**Rien ne tourne en arrière-plan.** La limite, le code PIN, les avertissements et la suspension sont ceux de la console ; PlayGuard ne change que leurs réglages. Le lien à distance facultatif fonctionne tant que PlayGuard est ouvert, ou en permanence une fois son agent facultatif installé, et exécute un ordre exactement comme un changement fait sur la console (même déverrouillage, reverrouillage, mode lecture seule et historique) ; il ne peut jamais supprimer le contrôle parental, délier l'appli mobile ni toucher au code PIN.

## Ce qui compte comme temps de jeu

Le minuteur est celui de la console : PlayGuard le lit, il ne décompte rien lui-même. Ce que l'on sait, et avec quelle certitude ([parental-controls.md](../parental-controls.md#time-spent-and-time-left), en anglais, donne les mesures) :

| Situation | Décompté ? | Certitude |
|---|---|---|
| Un jeu en cours | Oui | Mesuré (22.0.0) |
| **Un jeu laissé ouvert sur le menu HOME** (suspendu en arrière-plan) | **Oui** : fermez-le, ou mettez la console en veille | Rapporté par des parents ([Arqade](https://gaming.stackexchange.com/questions/398954/)) ; cohérent avec les mesures (la console décompte tant qu'une application est ouverte) |
| Mode veille | Non | Rapporté ([Arqade](https://gaming.stackexchange.com/questions/398954/)) ; pas mesuré par PlayGuard |
| **PlayGuard ouvert par-dessus un jeu** (en application) | **Oui**, comme ce jeu | Mesuré (22.0.0) : ouvrez-le avec un utilisateur parent, ou depuis l'album pour un coup d'œil |
| **PlayGuard lancé par un forwarder** (son icône du menu HOME, une application aussi) | **Oui**, sous le nom de l'icône | Déduit : une application comme une autre ; pas mesuré par PlayGuard |
| PlayGuard ouvert depuis l'album (mode applet) | Non | Déduit : ce n'est pas une application, et le temps hors des applications ne semblait pas décompté |
| Pendant un déverrouillage temporaire du contrôle parental (la pause de PlayGuard pendant votre visite aussi) | Peut-être pas | Pas mesuré : question ouverte |
| Après un changement d'horloge | La journée repart de zéro ; après un retour en arrière, le décompte s'arrête jusqu'à ce que l'horloge dépasse l'ancienne heure | Observé (22.0.0) ; *Aujourd'hui* indique quand la console ne décompte pas |
