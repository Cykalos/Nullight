# Nullight — Ambilight pour Windows

Version **0.6.3 de test**, créée pour un usage en jeu sous Windows 11. Le but est de construire progressivement une alternative complète à Hyperion, en mesurant d'abord la qualité et le coût du moteur de capture. Cette version n'atteint pas encore la couverture fonctionnelle d'Hyperion.

## Réduction du travail de l'interface — 0.6.3

Ouvrir **`dist/Nullight-0.6.3/Nullight.exe`** après avoir quitté l'ancienne version. Cette correction cible les actualisations visuelles : lorsque Nullight passe à l'arrière-plan, même encore visible, ses minuteries d'animation, d'aperçu et de suivi sont arrêtées. Elles reprennent lorsque la fenêtre redevient active. La capture et la sortie LED conservent leurs propres threads et cadences.

L'interface réutilise ses tampons et contextes graphiques au lieu de les recréer à chaque repeinture. Au premier plan, le décor est limité à environ 8 images/s ; l'aperçu à 10 actualisations/s et seulement lorsqu'une nouvelle image est disponible (ou que la transition est demandée). Ces limites ne changent pas les FPS de capture ni la fréquence des LED. La précision, les zones et la compensation du blanc sont conservées.

Huit suites de tests passent, dont l'absence de nouvelles allocations graphiques lors de 50 repeintures, la stabilité du nombre de ressources graphiques et un test qui vérifie que le moteur simulé continue pendant la pause de l'interface. La pointe de CPU signalée n'a pas été reproduite pendant les relevés en lecture seule ; le gain réel sur une série reste à mesurer sur le binaire livré.

## Compensation des mélanges blancs — 0.6.2

Ouvrir **`dist/Nullight-0.6.2/Nullight.exe`** après avoir quitté l'ancienne version. Chaque LED reçoit déjà trois valeurs indépendantes ; cette correction porte sur leur calcul.

La configuration Hyperion locale utilise une compensation de luminosité de 100. L'étude de la version 2.0.16 montre une atténuation distincte des composantes primaires, secondaires et blanches, absente du précédent traitement Nullight. Le nouveau paramètre **Couleurs > Calibration avancée > Compensation du blanc (%)** interpole les sommets du cube RGB après le gamma : à 100 %, un blanc pur est réduit au tiers et une secondaire pure à la moitié, avant la luminosité globale ; les primaires pures restent identiques. Le gris reste neutre. Ce n'est pas une baisse du canal bleu.

La livraison d'essai reprend les paramètres actuels de la 0.6.1 et ajoute **100 % de compensation du blanc**. Les anciennes configurations sans ce paramètre gardent 0 % à leur chargement. Pour un A/B : même image fixe, passer seulement la compensation entre 0 et 100 %, appliquer et démarrer. 0 retrouve le traitement précédent. Les mires et repères de diagnostic ignorent cette compensation.

Ce traitement cible une différence confirmée ; il ne reproduit pas toute la chaîne d'Hyperion, notamment sa transformation de saturation perceptuelle et son échantillonnage. L'interpolation flottante évite les étapes intermédiaires de quantification d'Hyperion ; quelques unités peuvent différer. La qualité sur le ruban reste à confirmer par l'utilisateur.

Sept suites de tests passent. Les tests ajoutent un cube de référence indépendant, les primaires/secondaires/blanc, une rampe grise monotone, des valeurs distinctes par LED, le bypass à 0 et l'aperçu brut non modifié. La capture du coucher de soleil est rejouée par le shader réel avec et sans compensation, sans connexion aux LED.

Références étudiées : [RgbTransform.cpp](https://github.com/hyperion-project/hyperion.ng/blob/2.0.16/libsrc/utils/RgbTransform.cpp) et [MultiColorAdjustment.cpp](https://github.com/hyperion-project/hyperion.ng/blob/2.0.16/libsrc/hyperion/MultiColorAdjustment.cpp). La formule Nullight est une interpolation mathématique indépendante ; aucune dépendance Hyperion n'est ajoutée.

## Correction de l'affichage — 0.6.1

Ouvrir **`dist/Nullight-0.6.1/Nullight.exe`** après avoir quitté la 0.6.0 pour libérer le port USB. Le redimensionnement du menu latéral conserve désormais la hauteur compacte de chaque champ de sélection. Les grands rectangles observés étaient les champs eux-mêmes agrandis à la hauteur prévue autrefois pour une liste ouverte.

Les textes, boutons et champs de sélection sont dessinés dans un tampon avant leur affichage. La composition des fenêtres est également activée pour synchroniser le décor et ses contrôles. Le titre de l'aperçu ne chevauche plus le bouton d'aide. Le thème, les noms des paramètres et le moteur Ambilight sont conservés.

Sept suites passent, dont un test sur les vraies pages masquées : 20 combinaisons page/menu, absence de chevauchement et de débordement, hauteur des listes fermées et état fermé après repli. Le test de rendu vérifie également la présence du texte à chaque repeinture. Les rendus hors écran ont été inspectés ; le clignotement en utilisation réelle reste à confirmer par l'utilisateur.

## Interface Nebula — 0.6.0

Ouvrir **`dist/Nullight-0.6.0/Nullight.exe`** après avoir fermé l'ancienne version. Le fond cyan/violet est désormais animé. Les cartes et les fonds des textes sont translucides ; la séparation verticale et les rectangles noirs sont retirés. Les menus déroulants sont dessinés dans le style de Nullight, dans les pages et dans les éditeurs. Le port COM reste saisissable.

Le menu de gauche se replie en icônes pour libérer de la place. Passe la souris dessus pour afficher les noms ; éloigne-la pour le replier. Les noms des paramètres, la calibration et les zones existantes sont conservés.

Le fond se fige lorsque Nullight est à l'arrière-plan ou réduit. **Aide > Animer le fond Nebula** permet aussi de le désactiver ; ce choix est enregistré. L'animation ne change pas les cadences de capture et de sortie. Six suites de tests passent, dont un test d'interface cachée. La navigation visible et le comportement en jeu restent à tester par l'utilisateur.

## Libellés rétablis et cadres d'aide — 0.5.1

Ouvrir **`dist/Nullight-0.5.1/Nullight.exe`**. Les anciens noms des paramètres sont rétablis dans Capture, Capture et performances, Profondeur et Disposition. Les explications sont améliorées dans les cadres d'aide : rôle du réglage, exemple de valeur et conséquence pratique. Les exemples ajoutés à côté des champs sont retirés pour garder ces explications dans les cadres prévus.

Cette correction conserve les fonctions, le placement libre, la comparaison d'aperçu et les réglages de la version précédente. Compilation et cinq suites CTest vérifiées sans pilotage du bureau ni ouverture de l'interface pour cette correction.

## Comparaison fiable et placement libre — 0.5.0

Ouvrir **`dist/Nullight-0.5.0/Nullight.exe`** après avoir quitté l'ancienne version pour libérer COM4. La livraison reprend les réglages enregistrés de la version utilisée sur le Bureau : gamma 1,8, luminosité 60 %, contraste 40 %, lissage 40 ms, 86 LED. Aucun retour automatique au gamma 2,2 n'est appliqué.

L'ancienne comparaison mélangeait la capture récente et la lumière encore lissée depuis l'image précédente. Par défaut, les deux lignes comparent maintenant **la même capture** avant/après calibration, avec le contraste de cette capture. **Voir le lissage** montre volontairement les transitions réelles : la ligne du bas peut alors garder brièvement une ancienne couleur. Cette option change uniquement l'aperçu. Une différence de clarté due au gamma, à la luminosité, au contraste ou au seuil noir reste normale ; l'estimation ne mesure pas la lumière physique du ruban.

Les flèches indiquent **l'ordre spatial des cases**, pas le sens du câble : haut de gauche à droite, droite de haut en bas, bas de droite à gauche, gauche de bas en haut. Les cases sont regroupées par côté le plus proche des positions dessinées et triées ainsi. Un clic donne le numéro physique du ruban.

Dans Disposition, **glisser directement un numéro** le place librement, au bord ou à l'intérieur de l'image. Sa zone de capture conserve sa taille et suit le déplacement, en restant dans l'image. **Dessiner la zone** ou les limites chiffrées permettent ensuite de lire une autre partie de l'image sans déplacer le numéro. Le champ de sélection et Aller retrouvent une LED même en cas de superposition. Enregistrer conserve les positions physiques dans `Nullight.positions` et les zones dans `Nullight.zones` ; Annuler abandonne les changements. Le format existant des fichiers de zones reste compatible.

Les quantités à gauche servent au cadre automatique ; les positions libres ont priorité tant que ces quantités ne changent pas. Modifier une quantité ou Régénérer le cadre retire les placements libres et recrée les zones. Les libellés de Capture et performances indiquent maintenant concrètement analyses d'écran, envois au ruban, points lus par LED et douceur des transitions, avec des exemples visibles.

## Réglage visuel et fluidité — 0.4.0

Ouvrir **`dist/Nullight-0.4.0/Nullight.exe`** ou extraire l'archive complète. Quitter la version précédente et Hyperion avant d'utiliser le contrôleur USB. La livraison reprend les paramètres enregistrés de la version actuellement utilisée sur le Bureau, dont la luminosité 60 %, le gamma 2,2 et les 86 zones ; le dossier précédent reste intact.

L'aperçu est maintenant séparé en quatre groupes nommés Haut, Droite, Bas, Gauche. **Sur ton écran** montre les couleurs moyennes avant réglages ; **Après réglages** montre une estimation après calibration et lissage. Cliquer une case indique son numéro physique ; **À quoi ça sert ?** explique la lecture. L'aperçu peut s'actualiser jusqu'à 15 fois/s au lieu de 2, sans augmenter les captures ni les envois LED. Sa petite zone est repeinte directement ; les fenêtres réduites gardent l'actualisation visuelle suspendue.

Dans **Installation → Configurer la disposition**, choisir une LED par son numéro ou avec les boutons précédente/suivante. **Afficher / masquer le fond écran** place une mire sur le moniteur source, derrière l'éditeur. Trois fonds sont proposés. **Dessiner la zone à la souris** permet de définir le rectangle de capture par glissement ; les limites en pourcentage restent éditables. Le cadre jaune montre la zone exacte, les numéros restant à l'extérieur de l'image.

**Tester les LED** ouvre la sortie dans un fil séparé : avec **Repérer** coché, seule la LED choisie devient blanche ; décoché, le ruban reçoit les couleurs calculées à partir du fond d'exemple. Ce test utilise le fond simulé, pas une capture du jeu ou de l'éditeur. Il échantillonne chaque zone en 9 × 9 points, conserve l'ordre et la calibration et plafonne la luminosité à 35 %. Les modifications sont envoyées sans rouvrir la connexion. L'arrêt et la fermeture envoient le noir ; réduire le nombre de LED éteint aussi l'ancienne fin du ruban. Un refus du port est affiché sans relancer de capture.

Les modifications de disposition restent provisoires jusqu'à **Enregistrer la disposition**. Annuler ferme le fond, arrête le test et conserve les fichiers précédents. Les autres éditeurs disposent maintenant d'un panneau explicatif. Dans Capture et performances, **Réactif en jeu** choisit 30 captures/s, 60 sorties/s, 256 points, lissage 25 ms ; **Transitions douces** garde les mêmes cadences et choisit 90 ms. Les limites USB restent respectées ; aucun préréglage n'est appliqué automatiquement.

Le [guide des réglages](docs/GUIDE-REGLAGES.md) explique le parcours et les limites. Les cinq suites de tests passent, dont la sortie de calibration DDP reçue localement et l'extinction après réduction de quantité. Cela ne prouve pas un gain de FPS en jeu ni la fidélité du ruban physique.

## Interface et aide — 0.3.0

Ouvrir **`dist/Nullight-0.3.0/Nullight.exe`**, après avoir quitté l'ancienne version et Hyperion pour libérer COM4. Le dossier contient une copie de la configuration précédente ; le dossier 0.2.0 reste intact. Les réglages présents dans le nouveau dossier ne sont pas remplacés lors des compilations suivantes.

L'interface reprend la direction visuelle du thème Nebula fourni : fond sombre, accents cyan et violet, cartes arrondies. Elle reste native Windows, sans moteur Web : le décor animé est calculé sur une petite image, puis agrandi, et mis en pause hors du premier plan. Les cinq pages regroupent tableau de bord, installation, couleurs, capture et aide. Les champs de la fenêtre principale disposent d'une explication contextuelle au survol ou à la sélection ; les éditeurs avancés ont des bulles d'aide. Le [guide complet des réglages](docs/GUIDE-REGLAGES.md) accompagne la livraison.

La version préparée conserve les réglages actuels : **86 LED, COM4 à 115200, gamma 2,2, luminosité 50 %, profondeurs 2 % sur les deux axes, moyenne visuelle**, zones personnalisées et décalage 67. Le moteur de capture et la chaîne de calibration sont conservés. L'aperçu et le suivi visuel cessent de s'actualiser quand la fenêtre est réduite ; le moteur continue. Le schéma agrandit uniquement son épaisseur d'affichage lorsque les zones sont fines, pour que les numéros restent lisibles.

Les quatre suites automatisées couvrant le moteur passent. Une vérification visuelle sur cet écran Windows et un essai en simulation accompagnent cette version ; ils ne prouvent pas un gain de FPS en jeu ou une calibration physique du ruban. La parité complète avec Hyperion n'est pas annoncée.

## Calibration du ruban et aperçus — 0.2.4

Pour le contrôleur Adalight de cette installation, **Gamma de sortie = 2,2** donne un meilleur rendu que 1 selon le retour utilisateur sur le fond rouge/rose du bureau. Le profil Hyperion local utilise aussi gamma 2,2 sur les trois canaux. À cette étape, la luminosité était à 65 %, avec moyenne visuelle et contraste naturel désactivé. La livraison 0.3.0 reprend les valeurs plus récentes du fichier utilisateur. Les valeurs de gamma ne constituent pas une mesure universelle de tous les rubans.

Deux lignes remplacent l'ancien aperçu unique :

- **Image** : couleurs calculées dans les zones, avant contraste, lissage et calibration de sortie. La luminosité de sortie ne réduit pas cet aperçu.
- **LED estimées** : simulation indicative des commandes LED après calibration, en supposant une lumière proportionnelle au PWM. Elle convertit cette estimation pour l'affichage sur un écran ; l'ancien aperçu affichait directement les octets de commande comme des couleurs sRGB, ce qui ne représentait pas le rendu lumineux du ruban.

Les deux lignes suivent le même ordre de zones : haut, droite, bas, gauche. L'estimation ne mesure ni les LED, ni le contrôleur, ni le mur et ne remplace pas une calibration physique. Pour comparer, laisser le même contenu affiché avec la fenêtre Nullight réduite ou éloignée des bords : la capture porte sur l'écran réellement visible, y compris les autres fenêtres.

L'exécutable `dist/Nullight-0.2.0/Nullight-0.2.4.exe` conserve les paramètres du même dossier. Le profil préparé pour les 86 LED utilise désormais gamma 2,2 lors d'une nouvelle installation ; les INI existants restent prioritaires.

## Moyenne visuelle des couleurs — 0.2.3

Ouvrir **Capture, couleurs et performances**, puis choisir **Moyenne visuelle (ombres préservées)** dans Calcul des couleurs. Appliquer, puis redémarrer depuis la fenêtre principale. Pour la première comparaison, mettre le **contraste naturel à 0** dans Calibration couleur avancée, en gardant luminosité, gamma, profondeur et scène identiques. La nouvelle version conserve l'ancien mode tant que le nouveau n'est pas choisi.

- **Moyenne lumineuse** : ancienne méthode, conversion de chaque point sRGB en lumière linéaire avant la moyenne. Les pixels très lumineux ont davantage de poids dans une zone contenant aussi des ombres.
- **Moyenne visuelle** : moyenne des valeurs sRGB des mêmes points, puis conversion du résultat en linéaire pour le pipeline commun. Elle donne généralement des valeurs plus sombres dans les zones mixtes ; elle ne change pas une zone uniforme. C'est un choix de rendu, pas une détection automatique de l'objet principal ni une couleur dominante.

La méthode est calculée sur GPU avec le même nombre de points, les mêmes zones et la même petite lecture par LED. Elle n'ajoute aucune capture d'image complète vers le CPU. Le contraste naturel et la calibration restent disponibles après le calcul. Le ciel clair situé au bord supérieur continue légitimement de produire des LED claires à cet endroit.

Le correctif se trouve dans `dist/Nullight-0.2.0/Nullight-0.2.3.exe`. Les paramètres de placement, profondeur, port et calibration existants ne sont pas modifiés automatiquement.

## Contraste naturel — 0.2.2

Pour mieux distinguer les teintes sombres réparties entre plusieurs LED, ouvrir **Calibration couleur avancée**, cliquer sur **Naturel : 40 %**, puis **Appliquer** et **Appliquer et démarrer** dans la fenêtre principale. La force est ajustable de 0 à 100 % : **0 désactive le traitement** et permet la comparaison. Le réglage est désactivé par défaut afin de conserver les rendus existants tant que vous ne l'activez pas. Il est enregistré avec les autres paramètres, et son activation apparaît dans l'état de capture.

Le traitement calcule la luminance de chaque zone en lumière linéaire et une référence géométrique des zones visibles. Il diminue légèrement les zones plus sombres que cette référence et rehausse les plus claires. Il ne normalise pas toute l'image vers une luminosité cible ; une scène uniforme reste inchangée. Les trois canaux d'une zone sont multipliés par le même facteur pour conserver leur proportion avant la calibration RGB. Les hautes lumières sont protégées contre l'écrêtage.

La force 100 % plafonne le gain de lumière linéaire entre 0,7 et 1,3. À 40 %, il reste entre 0,88 et 1,12. Cette force n'est pas la luminosité des LED. La référence s'adapte avec une constante de temps de 250 ms ; les couleurs ne sont pas mises en attente, et le lissage de sortie habituel s'applique ensuite. Les mires LED de calibration restent hors de ce traitement.

Le seuil noir existant n'est pas modifié. En mode naturel, une zone dont tous les canaux sont sous ce seuil reste éteinte ; les petits canaux d'une zone visible sont conservés pour éviter de changer sa teinte, notamment dans les bleus de nuit. Si les détails sont déjà éliminés par la profondeur de capture, la moyenne ou le seuil noir, ce traitement ne les reconstruit pas. Le gain perceptuel sur le ruban reste à valider dans le jeu. Comparer la même scène immobile à 0 et 40 %, sans changer la luminosité, le gamma ou la profondeur entre les deux.

Ouvrir `dist/Nullight-0.2.0/Nullight-0.2.2.exe` : le dossier partagé conserve votre placement, votre profondeur et votre port USB.

## Profondeur de capture — 0.2.1

Le bouton **Profondeur de capture** dans la fenêtre principale ouvre deux réglages : haut/bas et gauche/droite. Plus le pourcentage est faible, plus la zone de couleur reste près du bord. Le préréglage **Bords fins : 2 %** correspond à environ 22 pixels sur 1080 pixels de hauteur et 38 pixels sur 1920 pixels de largeur. Appliquer, puis cliquer sur **Appliquer et démarrer** dans la fenêtre principale. Essayer 1 % si la zone est encore trop large, ou augmenter si elle est trop sensible aux petits éléments.

Les zones importées sont ajustées sans recréer le cadre : nombre, ordre, départ et position le long du bord sont conservés. Les changements de profondeur dans le panneau Disposition utilisent désormais aussi cette méthode ; seuls les changements de quantité ou la régénération explicite recréent le cadre. Pour les zones personnalisées, le réglage correspond à une distance normalisée depuis leur bord d'ancrage ; une zone décalée du bord conserve cet ancrage.

Le correctif est livré sous `dist/Nullight-0.2.0/Nullight-0.2.1.exe`, dans le même dossier que la version précédente afin de conserver les réglages existants. Il ne change pas leur profondeur tant que vous ne l'appliquez pas.

## Nouveau dans la version 0.2.0

La livraison dans `dist/Nullight-0.2.0` est préconfigurée à partir des zones réellement enregistrées dans votre Hyperion : **27 LED en haut, 17 à droite, 25 en bas, 17 à gauche**, total 86 ; Adalight sur COM4 à 115200 bauds ; ordre RGB repris de votre configuration Nullight. Les fichiers Hyperion ont été lus sans modification. La capture du profil est fixée initialement à 15 images/s, comme votre capture Hyperion ; les paramètres de couleur et de lissage Nullight sont conservés, pas copiés aveuglément d'Hyperion.

Trois panneaux sont accessibles depuis la fenêtre principale :

- **Disposition des LED** : aperçu numéroté, nombre par côté, côté et position de départ, sens vu de face, choix du départ à la souris, profondeurs séparées haut/bas et gauche/droite. Un clic sur une zone permet d'en modifier les quatre limites. Le bouton « Profil Hyperion 86 LED » recharge les zones exactes enregistrées. Import/export de zones au format texte `.zones`.
- **Calibration couleur avancée** : saturation et gamma distincts rouge, vert et bleu. Les gains RGB, luminosité, seuil noir et gamma global restent dans la fenêtre principale. Les gamma de canal multiplient le gamma global ; 1 est neutre.
- **Capture, lissage et performances** : cadence capture séparée de la cadence de sortie, précision et lissage. Le plafond de la liaison USB reste appliqué. Une capture à 15 images/s peut alimenter un lissage de sortie plus fréquent sans relire l'écran à chaque envoi.

**Convention unique : écran vu de face.** Une première LED en bas à gauche suivie d'une LED située à sa droite correspond ici au côté Bas, position proche de 0 %, sens Antihoraire. Le profil exact place le centre de la première zone à 2 % du bas. Le décalage interne 68 n'est pas le numéro de position Hyperion 69 : les conventions d'indexation diffèrent.

Les zones du profil sont personnalisées. Les anciens champs géométriques de la fenêtre principale sont donc désactivés pour éviter une modification contradictoire ; passer par le panneau Disposition. Modifier les quantités ou profondeurs puis actualiser recrée le cadre et remplace les zones personnalisées ; « Régénérer le cadre » le fait explicitement. Les coordonnées personnalisées priment sur les marges globales.

Ouvrir un panneau arrête la capture et demande l'extinction. « Appliquer » enregistre les réglages, puis il faut cliquer « Appliquer et démarrer » dans la fenêtre principale pour reprendre. Annuler ne change pas les réglages mais laisse la capture arrêtée. Des sauvegardes `Nullight.ini.bak` et `Nullight.zones.bak` conservent l'état précédent lors des sauvegardes suivantes.

Pour le premier essai : fermer les anciennes versions et Hyperion, lancer le nouvel exécutable, démarrer la capture puis utiliser **Mire écran**. Le profil est déjà chargé : pas besoin de compter les LED ni de changer l'ordre RGB tant que les trois mires de couleur restent correctes. Vérifier rouge en haut à gauche, vert en haut à droite, bleu en bas à gauche, jaune en bas à droite, puis tester Arrêter et éteindre. Exporter le diagnostic de la session pour le retour.

Garder l'exécutable avec son fichier INI, le fichier `.zones` et les dossiers `profiles`/`docs`. Lire `docs/COUVERTURE.md` pour la couverture actuelle des fonctions montrées dans vos captures Hyperion.

Calibration 0.1.3 : les modes **Repérer LED 1 (blanche)** et **Sens : LED 1 rouge, LED 2 verte** permettent d'identifier le début physique du ruban et son sens. Choisir le mode puis Appliquer et démarrer. Ces deux modes ignorent volontairement le décalage et l'inversion des zones ; l'ordre des canaux couleur est conservé. Ils ne détectent ni le nombre de LED ni leur emplacement automatiquement. Si plusieurs LED devaient rester allumées, vérifier le nombre configuré et le protocole avant d'interpréter le repère.

Correctif 0.1.2 : **Arrêter et éteindre les LED** envoie du noir avant de fermer la connexion (y compris à la fermeture du logiciel). Une barre montre les couleurs calculées sur les bords de l'écran, avant permutation RGB. Le bouton **Mire écran** affiche quatre quadrants : rouge en haut à gauche, vert en haut à droite, bleu en bas à gauche, jaune en bas à droite. Démarrer en mode Capture écran avant de l'ouvrir ; Échap ou clic ferme la mire. Si les mires LED rouge/verte/bleue sont correctes, conserver l'ordre RGB actuel et utiliser cette mire pour vérifier capture et disposition.

Correctif 0.1.1 : ports COM disponibles dans une liste, message Windows précis si l'ouverture échoue, aucune capture lancée si le contrôleur est inaccessible, capture plafonnée selon la cadence série utilisable, pause de capture lors d'une déconnexion et compilation du shader une seule fois par processus. Le binaire versionné est `dist/Nullight-0.1.1.exe` ; les réglages existants sont conservés et doivent être vérifiés, notamment le port COM.

## Démarrer

Ouvrir `Nullight-0.2.0.exe` dans le dossier `dist/Nullight-0.2.0`. L'application est portable ; aucun installateur, navigateur, service ou téléchargement n'est nécessaire. Elle n'est pas signée numériquement.

1. Fermer Hyperion et les autres applications qui commandent le ruban avant d'utiliser une sortie réelle. Un seul programme doit écrire sur le port USB.
2. Choisir l'écran, puis renseigner le **nombre réel de LED sur chaque côté**. Aucune taille en pouces n'est nécessaire : les zones sont proportionnelles à la résolution de l'écran. Les écrans 16:9, ultralarges et orientés en portrait utilisent le même principe.
3. Commencer en **Simulation** : aucune donnée n'est envoyée au contrôleur. Choisir le mode « Capture écran » et démarrer pour vérifier que la capture fonctionne.
4. Pour le ruban USB, sélectionner **USB / Adalight**, le port `COM` et **le débit indiqué dans la configuration Hyperion ou dans le firmware**. Le débit n'est pas détectable de manière fiable. `115200` est une valeur de départ courante, pas une garantie de compatibilité avec votre matériel. Aucun firmware n'est modifié.
5. Utiliser les mires rouge, verte et bleue pour trouver l'ordre des canaux, puis la mire mobile pour le sens et le décalage du ruban. Les mires utilisent une intensité de référence réduite ; le réglage de luminosité s'applique aussi.
6. Revenir à « Capture écran », puis cliquer **Appliquer et démarrer**. Les réglages sont enregistrés dans `Nullight.ini`, à côté de l'exécutable. Les changements prennent effet en cliquant à nouveau sur ce bouton.

Le parcours géométrique commence en haut à gauche : haut de gauche à droite, côté droit de haut en bas, bas de droite à gauche, côté gauche de bas en haut. Le décalage désigne l'indice de zone de la première LED physique (à partir de 0). Le sens inverse parcourt les zones dans l'autre sens à partir de cette première zone. Un côté peut contenir zéro LED. Total accepté : 1 à 4096 LED RGB.

La simulation affiche les compteurs, l'état du moteur et une barre des couleurs calculées, **pas une reproduction vidéo de l'écran**. Le dessin interactif du ruban se trouve dans le panneau Disposition, avec la capture arrêtée pendant l'édition.

## Réglages conseillés pour les premiers essais

Pour la configuration indiquée : Windows 11, RX 6750 XT, écran 1920 × 1080 à 240 Hz, sans HDR :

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

Lire `docs/RECHERCHE-ARCHITECTURE.md` pour les choix techniques et `docs/VALIDATION.md` pour les résultats et les limites de validation.
