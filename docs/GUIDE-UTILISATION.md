# Guide d'utilisation de Nullight

Ce guide est en français. Les nouveautés de chaque version sont dans [CHANGELOG.md](../CHANGELOG.md).

## Démarrer

Ouvrir `Nullight.exe` dans le dossier de la version téléchargée (ou `dist/Nullight-<version>` après une compilation locale). L'application est portable ; aucun installateur, navigateur, service ou téléchargement n'est nécessaire. Elle n'est pas signée numériquement.

1. Fermer Hyperion et les autres applications qui commandent le ruban avant d'utiliser une sortie réelle. Un seul programme doit écrire sur le port USB.
2. Choisir l'écran, puis renseigner le **nombre réel de LED sur chaque côté**. Aucune taille en pouces n'est nécessaire : les zones sont proportionnelles à la résolution de l'écran. Les écrans 16:9, ultralarges et orientés en portrait utilisent le même principe.
3. Commencer en **Simulation** : aucune donnée n'est envoyée au contrôleur. Choisir le mode « Capture écran » et démarrer pour vérifier que la capture fonctionne.
4. Pour le ruban USB, sélectionner **USB / Adalight**, le port `COM` et **le débit indiqué dans la configuration Hyperion ou dans le firmware**. Le débit n'est pas détectable de manière fiable. `115200` est une valeur de départ courante, pas une garantie de compatibilité avec votre matériel. Aucun firmware n'est modifié.
5. Utiliser les mires rouge, verte et bleue pour trouver l'ordre des canaux, puis la mire mobile pour le sens et le décalage du ruban. Les mires utilisent une intensité de référence réduite ; le réglage de luminosité s'applique aussi.
6. Revenir à « Capture écran », puis cliquer **Appliquer et démarrer**. Les réglages sont enregistrés dans `Nullight.ini`, à côté de l'exécutable. Les changements prennent effet en cliquant à nouveau sur ce bouton.

Le parcours géométrique commence en haut à gauche : haut de gauche à droite, côté droit de haut en bas, bas de droite à gauche, côté gauche de bas en haut. Le décalage désigne l'indice de zone de la première LED physique (à partir de 0). Le sens inverse parcourt les zones dans l'autre sens à partir de cette première zone. Un côté peut contenir zéro LED. Total accepté : 1 à 4096 LED RGB.

La simulation affiche les compteurs, l'état du moteur et une barre des couleurs calculées, **pas une reproduction vidéo de l'écran**. Le dessin interactif du ruban se trouve dans le panneau Disposition, avec la capture arrêtée pendant l'édition.

## Suivi en jeu et overlay

La page **Suivi en jeu** affiche en direct les FPS du jeu au premier plan, le « 1 % bas » (cadence correspondant aux 1 % d'images les plus lentes), le temps d'image, les images réellement composées sur l'écran capturé et les cadences de capture et de LED de Nullight.

- **FPS du jeu** : lus dans les événements Present de Windows (ETW), comme PresentMon. Windows réserve cette lecture aux administrateurs : le bouton **Activer les FPS du jeu** relance Nullight en administrateur et reprend l'Ambilight s'il tournait. Jeux DirectX 9 à 12 mesurés directement ; Vulkan et OpenGL mesurés par les événements du pilote graphique (l'overlay indique alors « mesure pilote »). Le jeu suivi reste le même tant qu'il affiche des images, même si une autre fenêtre passe au premier plan.
- **Overlay** : cocher **Afficher l'overlay FPS par-dessus le jeu**, puis choisir l'écran et le coin. Le panneau laisse passer les clics, ne prend pas le focus et n'apparaît ni dans les LED ni dans les captures d'écran. Il fonctionne sur n'importe quel écran, quelle que soit sa taille ou sa résolution.
- Les jeux en **plein écran exclusif** masquent toute fenêtre, overlay compris : utiliser le mode « fenêtré sans bordure ».
- Comparer avec et sans overlay : une fenêtre au premier plan peut, selon le pilote, empêcher certaines optimisations d'affichage plein écran.

## Fenêtre et zone de notification

Par défaut, la croix de la fenêtre cache Nullight dans la zone de notification, près de l'horloge : la capture et les LED continuent. Clic sur l'icône pour rouvrir ; clic droit pour démarrer, arrêter, activer l'overlay ou **quitter**. L'option se désactive dans **Suivi en jeu**. Relancer Nullight alors qu'il tourne déjà ramène simplement sa fenêtre.

## Réglages conseillés pour les premiers essais

Exemple de configuration testée : Windows 11, RX 6750 XT, écran 1920 × 1080 à 240 Hz, sans HDR :

- **60 images/s** pour commencer ; comparer avec 30 si l'impact en jeu reste perceptible. La fréquence de capture est indépendante des 240 Hz du moniteur.
- **256 échantillons par LED** : compromis initial à mesurer. 64 réduit le travail GPU ; 1024 améliore la couverture spatiale. Il s'agit d'une moyenne échantillonnée, pas de la moyenne exacte de tous les pixels de la zone.
- Profondeur 8 %, lissage 45 ms, gamma 1, gains RGB 1, luminosité 65 %.
- Marges à 0 %. Pour une vidéo avec bandes noires, régler manuellement la marge verticale ou horizontale. La détection automatique des bandes n'est pas encore disponible.

Le lissage est exprimé en constante de temps, pas en retard fixe. Avec 45 ms, une transition atteint environ 63 % de sa cible après 45 ms et 95 % après 135 ms. Mettre 0 pour comparer la latence minimale.

### Limite importante en USB

Un port série à 115200 bauds en 8N1 transmet environ 11520 octets/s. Pour 188 LED et l'en-tête Adalight de 6 octets, cela donne **environ 20,2 trames/s maximum théorique**. À ce débit, demander 60 trames/s provoquerait une accumulation ou une saturation.

Nullight limite l'envoi USB à 80 % du maximum théorique, soit environ 16,2 trames/s dans cet exemple. L'interface affiche ce plafond. Un débit supérieur ne doit être utilisé que si le firmware et le contrôleur le prennent en charge. Les limites de rafraîchissement du ruban et du firmware s'ajoutent à celle de la liaison série.

### Sorties prises en charge

| Sortie | Usage | Limites actuelles |
|---|---|---|
| Simulation | Tester sans matériel | Aucun envoi physique |
| USB Adalight | Arduino/ESP/autre firmware Adalight, trames `Ada` | RGB 8 bits, port et débit manuels ; matériel réel à valider |
| DDP UDP | WLED et récepteurs DDP compatibles | IPv4, port 4048, RGB24 ; matériel réel à valider |

Un contrôleur USB n'est pas forcément Adalight. S'il ignore les mires avec le bon port et le bon débit, récupérer son modèle et la configuration du périphérique dans Hyperion avant de conclure à un défaut de capture. RGBW natif, HID propriétaire, SPI, Philips Hue, Art-Net, sACN, TPM2 et autres protocoles ne sont pas encore implémentés. Le noyau sépare les sorties pour permettre leur ajout.

## Stabilité et diagnostics

- Les images fixes ne génèrent pas forcément de nouvelle image DXGI. Un compteur de capture à 0/s sur un bureau immobile peut être normal ; la dernière couleur continue d'être envoyée.
- Une interruption de capture conserve les couleurs et déclenche une tentative de reconnexion toutes les cinq secondes. Le compteur de reconnexions et le message permettent de distinguer un problème de capture d'une erreur de sortie. Au démarrage, un échec d'ouverture du contrôleur empêche le lancement des fils de capture et de sortie ; corriger le port puis redémarrer.
- L'envoi USB ne bloque pas le fil de capture. La cadence est plafonnée et un dépassement du délai d'écriture déclenche une reconnexion.
- **LED figées après Ctrl+Alt+Suppr, une veille ou un faux contact USB** : le pilote USB-série peut cesser de répondre (« le pilote USB ne repond plus » dans la carte Suivi). Le contrôleur garde alors sa dernière image, même logiciel fermé. Débrancher puis rebrancher le câble USB du contrôleur : Nullight réessaie toutes les 5 s et reprend seul. Si cela ne suffit pas, désactiver puis réactiver le port dans le Gestionnaire de périphériques, ou redémarrer le PC.
- La sortie utilise une seule cible actuelle ; aucune file non bornée d'images n'accumule du retard.
- Les compteurs « sortie » indiquent des trames soumises à Windows, **pas un accusé de réception des LED**. Le temps CPU de l'appel capture n'est ni le temps GPU ni la latence écran-vers-LED.
- Arrêter envoie une trame noire et attend que la file USB se vide (délai borné) avant de fermer la liaison. Une erreur d'extinction est affichée si le contrôleur est déconnecté ou si l'envoi échoue. Le programme ne coupe pas l'alimentation électrique et le récepteur doit bien interpréter le protocole. Les LED au-delà du nombre configuré ne peuvent pas être garanties éteintes.
- Le bouton **Exporter le diagnostic** écrit `diagnostic-Nullight.txt` à côté du logiciel, sans capture d'écran.

Si les sautillements persistent pendant une mire de couleur fixe, la capture d'écran n'est probablement pas l'unique cause : vérifier aussi la liaison, le firmware, le câblage et l'alimentation. Le logiciel ne mesure pas ces éléments.

## Essai comparatif en jeu

1. Même jeu, même scène reproductible, mêmes réglages et même limite de FPS. Laisser chauffer le jeu avant de mesurer.
2. Mesurer trois passages de 60 secondes : Ambilight arrêté, Hyperion seul, Nullight seul. Garder le même nombre de LED et un rafraîchissement de sortie comparable.
3. Relever FPS moyens, 1 % bas, CPU/GPU et régularité des temps d'image avec le même outil pour chaque passage. Ne pas déduire un gain d'un seul chiffre de FPS instantané.
4. Dans Nullight, tester 30 puis 60 images/s, et précision 64 puis 256. Exporter le diagnostic après le passage concerné ; les compteurs repartent de zéro au démarrage d'une session.
5. Tester écran fixe, déplacements rapides, scène noire, changement de résolution, Alt-Tab et veille/réveil. Observer le ruban physiquement et vérifier le sens/couleur avec les mires.
6. Pour le retour : port/débit, nombre de LED par côté, ordre RGB, mode d'affichage du jeu, réglages Nullight, résultat visuel, mesures avant/après et rapport diagnostic.

## Couleurs et HDR

En SDR, les valeurs sRGB échantillonnées sont converties en lumière linéaire **avant** la moyenne. Le lissage travaille aussi en linéaire. Gains RGB, seuil noir linéaire, conversion sRGB, gamma facultatif et luminosité sont appliqués ensuite. La fidélité finale dépend du spectre des LED, du mur, du diffuseur et de la calibration : une mesure GPU correcte ne garantit pas une correspondance physique parfaite.

La capture accepte aussi les surfaces FP16 avec interprétation scRGB, un blanc réglable et une compression conservant les rapports RGB des hautes lumières. **HDR expérimental**, sans calibration de gamut ou courbe perceptuelle avancée, sans validation en jeu HDR. Votre usage SDR ne dépend pas de cette option.

## Construire et tester

Prérequis : Windows, CMake 3.24+, Visual Studio 2026 avec outils C++ et SDK Windows. Pas de dépendances tierces à télécharger. Le projet peut aussi être configuré manuellement avec un autre générateur Visual Studio compatible C++20 et le SDK Windows.

```powershell
.\build.ps1
```

Les tests sont compilés en Release avec des vérifications actives, indépendantes de `assert` et de `NDEBUG`.

```powershell
.\build\Release\nullight_tests.exe
.\build\Release\nullight_gpu_tests.exe
# Optionnel : capture le bureau pendant 5 secondes, sans envoi aux LED.
.\build\Release\nullight_gpu_tests.exe --capture
```

Les tests GPU synthétiques utilisent Direct3D WARP (rendu logiciel) pour vérifier le vrai shader, pas pour estimer la vitesse de la RX 6750 XT. Le test DDP reçoit de vrais datagrammes sur `127.0.0.1:4048` ; ce port doit être libre.

Lire `RECHERCHE-ARCHITECTURE.md` pour les choix techniques et `VALIDATION.md` pour les résultats et les limites de validation.
