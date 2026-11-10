# Guide des réglages — Nullight

Ouvrir **Nullight.exe** dans le dossier complet. Quitter l'ancienne version de Nullight et Hyperion avant d'utiliser COM4 : un port série ne peut pas être ouvert par deux logiciels à la fois. Cette version conserve une copie des réglages de la version précédente, sans modifier son dossier.

Les cinq pages sont accessibles à gauche. Survoler un champ ou le sélectionner au clavier affiche son explication dans le panneau de droite. Dans les éditeurs avancés, survoler un paramètre affiche une bulle d'aide. **Appliquer et démarrer** enregistre les réglages et lance l'éclairage. Ouvrir un éditeur avancé arrête la capture ; après validation ou annulation, redémarrer depuis la fenêtre principale.

## Placer chaque LED librement et comprendre l'aperçu

**Glisse le numéro de la LED** à sa position réelle dans l'éditeur. Tu peux le mettre sur n'importe quel bord, dans un coin ou à l'intérieur de l'image. Le rectangle lu par cette LED conserve sa taille et suit le numéro. Les autres LED restent à leur place. Pour déplacer le rectangle seul, utilise **Dessiner la zone à la souris** ou ses quatre limites. Si des numéros se chevauchent, saisis celui souhaité et clique **Aller**.

Les positions sont enregistrées dans `Nullight.positions`, en ordre physique du câble ; les zones restent dans `Nullight.zones`. Garder tous les fichiers du dossier. Annuler ne les modifie pas. Les quantités à gauche servent à régénérer le cadre automatique : les changer ou Régénérer le cadre remplace les placements libres et les zones. Les positions libres ne modifient pas le numéro réel câblé dans le contrôleur.

Par défaut, **Sur ton écran / Après réglages comparent la même image**. L'écart restant vient des réglages de luminosité, gamma, contraste, saturation et seuil noir. **Voir le lissage** montre aussi les transitions : la ligne du bas peut alors conserver brièvement une ancienne teinte. Cela ne change pas les LED ; cette case agit uniquement sur l'aperçu. Le bas reste une estimation et non une mesure du ruban.

Les flèches décrivent l'ordre des cases : **haut gauche→droite ; droite haut→bas ; bas droite→gauche ; gauche bas→haut**. Elles n'indiquent pas le sens du câble. Les positions libres sont regroupées selon le côté le plus proche et triées dans cet ordre. Un clic donne le numéro physique correspondant.

Les noms habituels sont conservés : **Capture écran (images/s)** indique le nombre de lectures de l'image ; **Sortie LED (trames/s)** indique les envois demandés au contrôleur ; **Précision (64/256/1024)** indique le nombre de points lus par zone ; **Lissage** indique la progressivité des transitions. Chaque champ affiche son rôle et un exemple dans le cadre d'aide. Ces valeurs ne sont pas les FPS du jeu. Les marges servent au cadre automatique ; avec des zones personnalisées, régler les rectangles dans Disposition. Le blanc HDR n'a aucun effet sur une capture sans HDR.

## Régler le ruban avec une image d'exemple

1. Quitter l'ancienne version pour libérer COM4, puis ouvrir **Installation → Configurer la disposition**.
2. Choisir un numéro dans le cadre, ou utiliser **LED précédente / suivante**. Les numéros suivent le câblage physique ; le cadre est vu de face.
3. Cliquer **Afficher / masquer le fond écran**. L'image d'exemple apparaît sur le moniteur source derrière l'éditeur. Trois boutons proposent quatre couleurs, un dégradé de teintes ou un dégradé de gris.
4. Laisser **Repérer** coché, puis cliquer **Tester les LED** : seule la LED sélectionnée devient blanche, pour la retrouver derrière l'écran. Sa luminosité reste plafonnée à 35 %, ou moins si ton réglage est inférieur.
5. Cliquer **Dessiner la zone à la souris** et glisser en diagonale **dans l'image de l'éditeur**. Le rectangle jaune représente exactement la partie de l'écran associée à cette LED. Le contour blanc apparaît aussi sur le fond plein écran. Le numéro repère la LED ; le rectangle repère la zone lue. Le numéro peut maintenant être déplacé librement.
6. Les quatre limites Gauche/Haut/Droite/Bas se mettent à jour. On peut aussi les saisir puis cliquer **Utiliser les valeurs saisies**. Par exemple, Gauche 0 / Droite 10 / Haut 90 / Bas 100 choisit un rectangle dans le coin en bas à gauche.
7. Décocher **Repérer** pour afficher les couleurs du fond sur toutes les LED. Les changements de zone sont alors pris en compte pendant le test, sans rouvrir le port USB.
8. **Enregistrer la disposition** conserve le résultat. **Annuler** abandonne les changements. Les deux ferment le fond et arrêtent le test en envoyant le noir si la connexion reste accessible. Redémarrer ensuite l'Ambilight depuis la fenêtre principale.

Le test utilise **le fond simulé**, et non le contenu du jeu ou la fenêtre de réglage. Il vérifie le placement et le parcours du ruban ; il ne valide pas à lui seul la capture réelle. Les gamma, gains, saturation et ordre RGB sont conservés ; le contraste naturel est écarté du test. Chaque zone du fond est échantillonnée en 9 × 9 points. Le contrôleur reçoit au plus 20 trames/s pendant ce réglage, avec le plafond série habituel. Les envois ont leur propre fil de travail pour que la souris et la fenêtre restent réactives.

## Comprendre les deux lignes de couleur

**Sur ton écran** représente la couleur moyenne relevée dans chaque zone, avant les réglages de sortie. **Après réglages** estime la lumière après calibration sur la même image. Le lissage n’est inclus que si Voir le lissage est coché. Une différence entre ces deux lignes est donc attendue ; la deuxième ne mesure pas le ruban ni le mur.

Les groupes Haut →, Droite ↓, Bas ←, Gauche ↑ suivent les côtés de l'écran dans le sens des flèches. Une case correspond à une zone de LED. Cliquer une case donne son **numéro physique** pour la retrouver dans l'éditeur. **À quoi ça sert ?** ouvre cette explication dans le logiciel. L'aperçu s'actualise jusqu'à 15 fois par seconde, indépendamment de la capture et de la sortie.

## Choisir une réaction rapide ou douce

Dans **Capture → Cadences, précision et lissage**, le préréglage **Réactif en jeu** choisit un lissage de 25 ms. **Transitions douces** choisit 90 ms : les changements sont plus progressifs mais prennent davantage de temps. Les deux demandent 30 captures/s, 60 sorties/s et 256 points par LED ; le plafond USB peut réduire la fréquence réelle. Ils ne modifient ni les couleurs ni la disposition. Les réglages actuels restent inchangés tant que tu ne choisis pas un préréglage et ne l'appliques pas.

## Installation

| Paramètre | Rôle et conseils |
|---|---|
| Connexion | Simulation sans matériel ; USB/Adalight pour un firmware compatible ; WLED/DDP pour un récepteur réseau compatible. Ces trois sorties sont implémentées. |
| Port USB | Port COM détecté ou saisi manuellement. COM4 dans l'installation actuelle. Actualiser relit les ports et moniteurs disponibles. |
| Débit USB | Doit correspondre au firmware : 115200 dans l'installation actuelle. Plage acceptée : 9600 à 4 000 000 bauds. Augmenter sans modifier le firmware ne rend pas la liaison plus rapide. |
| Adresse IPv4 | Récepteur DDP sur UDP 4048. Sans effet en USB ou en simulation. |
| Ordre des couleurs | Permutation RGB attendue par le contrôleur. Vérifier les mires rouge, verte et bleue ; RGB fonctionne sur le ruban actuel. |
| Nombre de LED par côté | Quantités physiques, avec un total entre 1 et 4096. Le profil actuel comprend 27 en haut, 17 à droite, 25 en bas, 17 à gauche. |
| Côté de la première LED | Départ physique, toujours avec l'écran vu de face. |
| Position sur ce côté | 0 à 100 %. Origine à gauche pour haut/bas et en haut pour gauche/droite. « Placer LED 1 » permet de choisir une zone au clic. |
| Sens | Horaire ou antihoraire, vu de face. LED 1 rouge et LED 2 verte servent de repères. Un départ bas-gauche vers la droite correspond à antihoraire. |
| Limites gauche/haut/droite/bas | Coordonnées en pourcentage de la zone associée à la LED sélectionnée. Gauche doit précéder droite ; haut doit précéder bas. « Modifier cette zone » actualise l'éditeur, puis « Appliquer la disposition » enregistre. |

**Actualiser le cadre** utilise les valeurs saisies. Changer le nombre de LED ou choisir **Régénérer le cadre** remplace les zones individuelles par un cadre automatique. Changer uniquement la profondeur conserve leur placement. **Importer le profil Hyperion** recharge le profil fourni de 86 LED ; ce bouton reste explicitement nommé car il importe cette configuration particulière. Importer/exporter des zones utilise le format texte `.zones`, dans l'ordre physique du ruban. L'épaisseur du schéma est agrandie si nécessaire pour lire les numéros : les coordonnées de capture ne changent pas.

## Couleurs

| Paramètre | Rôle et valeurs |
|---|---|
| Luminosité | Puissance globale, 0 à 100 %. La copie préparée reprend la valeur actuelle de 60 %. |
| Gamma de sortie | Réponse lumineuse, 0,1 à 4. Plus grand assombrit les tons intermédiaires. 2,2 a amélioré le rendu du ruban selon le retour utilisateur ; ce n'est pas une calibration universelle. |
| Gains rouge, vert, bleu | Équilibrage de chaque canal, 0 à 3 ; 1 neutre. Ne corrige pas un ordre RGB incorrect. |
| Seuil noir linéaire | 0 à 10 % de lumière linéaire. Élimine les valeurs très faibles ; trop élevé efface les détails nocturnes. Valeur actuelle : 0,3 %. |
| Saturation | 0 à 3 ; 1 neutre, 0 gris. Augmenter accentue les teintes mais peut les dénaturer. |
| Gamma par canal | 0,1 à 4, multiplié par le gamma global. Laisser 1 au départ. |
| Contraste naturel | 0 à 100 % ; 0 désactivé. Renforce modérément les différences entre zones. À 100 %, le gain de lumière linéaire reste entre 0,7 et 1,3 ; à 40 %, entre 0,88 et 1,12. Ne remplace pas le gamma. |

Commencer avec les gains, la saturation et les gamma de canal à 1, et le contraste à 0. Comparer la même scène immobile, un réglage à la fois. Une couleur sombre ne doit pas être éclaircie artificiellement pour occuper toute l'intensité disponible.

## Capture

| Paramètre | Rôle et valeurs |
|---|---|
| Écran source | Moniteur à capturer ; résolution détectée. La capture inclut les fenêtres réellement visibles, dont Nullight si sa fenêtre recouvre les bords. |
| Profondeur haut/bas | Distance lue vers le centre depuis ces bords : 0,5 à 50 %. À 1080 pixels de haut, 2 % représente environ 22 pixels. |
| Profondeur gauche/droite | Même principe sur la largeur : 0,5 à 50 %. À 1920 pixels, 2 % représente environ 38 pixels. Les deux profondeurs actuelles sont à 2 %. |
| Cadence de capture | 1 à 144 images/s demandées. Commencer à 15 ou 30 pour jouer. Une image fixe peut ne produire aucune nouvelle image. |
| Cadence de sortie | 1 à 144 trames/s demandées. La liaison USB impose un plafond prudent calculé selon le débit et le nombre de LED. Capture et sortie ont des horloges séparées. |
| Précision | 64, 256 ou 1024 points par LED. Plus de points augmente la couverture et le travail GPU. Commencer à 256 ; comparer 64 pour diminuer le coût. |
| Lissage | 0 à 1000 ms ; 0 désactive. Constante de temps, sans file d'images : à 45 ms, environ 95 % d'une transition est atteint après 135 ms. |
| Calcul des couleurs | Moyenne visuelle : moyenne des valeurs affichées, préserve davantage les ombres mélangées aux pixels clairs. Moyenne lumineuse : moyenne en lumière linéaire, donnant plus de poids aux pixels clairs. Les deux sont calculées sur GPU, avec le même échantillonnage. |
| Marges | Recadrage symétrique, 0 à 40 % par axe. Désactivées avec des zones personnalisées, qui disposent de leurs propres limites. Pas de détection automatique des bandes noires dans cette version. |
| Blanc HDR | 80 à 1000 nits ; conversion expérimentale. Aucun effet sur une capture SDR ; conserver 203 pour cette installation sans HDR. |

## Tableau de bord et tests

- **Sur ton écran** : moyenne des zones avant calibration, contraste et lissage.
- **Après réglages** : estimation sur la même capture après calibration ; le lissage est ajouté uniquement si Voir le lissage est coché. Ce n'est pas une mesure du ruban, du mur ou de la réception du contrôleur.
- Les deux bandes suivent le parcours spatial **haut → droite → bas → gauche**, indépendamment de l’ordre physique du câblage.
- **Mode** : capture écran, couleur fixe, effet lumineux, mires RGB/blanche, LED mobile ou repères physiques. Les mires ne subissent pas le contraste naturel ; les repères physiques ignorent le décalage des zones.
- **Mire écran** : après démarrage en capture écran, affiche quatre quadrants colorés sur le moniteur source. Échap ou clic ferme la mire.
- **Arrêter et éteindre** : tente d'envoyer une trame noire avant de fermer la connexion ; vérifier physiquement l'extinction.
- **Diagnostic** : configuration et compteurs dans un fichier texte à côté du logiciel. Aucun envoi en ligne. Les FPS du jeu et la lumière physique ne sont pas mesurés.

Le fond Nebula est animé tant que Nullight est visible au premier plan. Il se fige à l'arrière-plan ou lorsque la fenêtre est réduite. Aide > Animer le fond Nebula permet de le désactiver, avec mémorisation du choix. L'aperçu et le suivi visuel cessent aussi d'être actualisés lorsque la fenêtre est réduite ; le moteur continue. Comparer les FPS en jeu avec Nullight réduit. Aucun moteur Web ni vidéo n'est ajouté.

## Navigation et listes déroulantes

Le menu de gauche est replié en icônes au démarrage. Survole la colonne pour afficher les noms des pages ; elle se replie quand le pointeur la quitte. Le contenu utilise automatiquement la place libérée.

Clique une liste pour afficher ses choix. Les flèches du clavier changent la sélection ; F4 ouvre ou ferme la liste, Entrée valide et Échap ferme. Pour le port USB, tu peux également saisir directement COM4 ou un autre port.

## Couleur fixe et effets lumineux (0.13.0, 0.14.0)

Pour utiliser le ruban comme un éclairage classique, sans capture de l'écran :

1. Dans **Mode**, choisir **Couleur fixe** ou **Effet lumineux**.
2. Le bouton à droite devient **Couleur…** (sélecteur de couleur de Windows) ou **Effets…** (éditeur d'effets).
3. **Appliquer et démarrer**. Pour revenir à l'Ambilight, choisir **Capture écran** puis redémarrer.

L'éditeur d'effets :

| Réglage | Rôle |
|---|---|
| Type | Couleur unie, Respiration, Arc-en-ciel, Dégradé animé, Comètes, Scintillement, Feu, ou Création libre (voir plus bas). Le texte d'aide sous les réglages décrit le type choisi. |
| Couleurs / Nombre | 1 à 4 couleurs. Cliquer sur une case pour la changer. |
| Vitesse (%) | 100 % = vitesse normale, de 10 à 500 %. |
| Taille (%) | Son rôle dépend du type : longueur de traîne (comètes), densité (scintillement), nombre de répétitions (arc-en-ciel, dégradé), profondeur (respiration). |
| Sens inverse | Fait tourner l'effet dans l'autre sens autour de l'écran. |

Si le ruban tourne déjà en mode « Effet lumineux », il montre l'effet affiché dans l'éditeur. **Enregistrer** écrit la liste dans `Nullight.effects` (ce fichier peut être copié vers un autre PC). **Utiliser cet effet** enregistre et passe le ruban dessus. **Fermer** remet l'effet en cours et propose d'enregistrer les modifications.

### Création libre (0.14.0)

**Nouvelle création** crée un effet à peindre soi-même. Décocher **Lecture** pour peindre, la cocher pour voir le résultat.

- **Repères de couleur** : clic sur le contour de LED pour en ajouter un (il prend la couleur du repère sélectionné), glisser pour le déplacer, double-clic ou case **Couleur** pour changer sa couleur, clic droit ou **Supprimer le repère** pour l'enlever.
- **Dégradé doux** : coché, les couleurs se fondent d'un repère au suivant ; décoché, chaque repère garde sa couleur jusqu'au suivant, pour des zones nettes (par exemple une couleur par côté de l'écran).
- **Étapes** : jusqu'à 16 dessins joués à la suite, en boucle. **Durée** : temps d'affichage de l'étape. **Fondu** : passage progressif vers l'étape suivante. Les flèches changent l'ordre.
- **Tours/min** : fait tourner tout le dessin (0 = immobile). **Sens inverse** : tourne dans l'autre sens. **Vitesse** : accélère ou ralentit toute la séquence.

Exemples : une couleur par côté avec **Dégradé doux** décoché ; deux étapes de couleurs différentes avec 5 s de fondu pour une ambiance qui change lentement ; un seul repère clair sur fond sombre et 30 tours/min pour un phare tournant.

Le profil de LED et les gains RGB restent appliqués pour que les couleurs choisies soient justes sur le mur. Le contraste naturel, la compensation du blanc et la vibrance ne servent qu'à l'image d'écran : ils sont ignorés dans ces modes.

## Aperçu en forme d'écran (0.12.0)

Sur le tableau de bord, la liste à côté de « Aperçu des couleurs » propose **En bande** ou **Forme d'écran**. En forme d'écran, l'écran de gauche montre chaque zone à sa place avec la couleur capturée, celui de droite les LED autour de l'écran avec la couleur estimée sur le mur, au format réel de ton moniteur. Clique une zone ou une LED pour l'identifier et voir sa zone sur ton vrai écran.

## Bandes noires (0.11.0)

Dans Capture, coche **Détecter les bandes noires (4 côtés)**. Les bandes d'un film 21:9, d'une vidéo 4:3 ou d'un jeu sont repérées en continu sur les quatre côtés, et les LED lisent seulement l'image. Le changement s'applique tout de suite si l'Ambilight tourne.

- Une nouvelle bande doit rester stable 1,5 s avant d'être retirée. Le retour au plein écran prend 0,3 s.
- Les scènes sombres, les sous-titres ou un logo dans une bande et les images asymétriques ne changent pas le recadrage.
- Le suivi de la capture indique les bandes retirées (« haut/bas 13 % », « côtés 12 % »).
- Laisse les marges manuelles à 0 % avec cette option.

## Prévisualiser avec une image (0.10.0)

Dans Installation > Configurer la disposition des LED :

1. Clique **Image…** et choisis une capture de jeu ou une photo. Pour un résultat exact, prends une capture d'écran à la résolution de ton écran : l'image est étirée au format de l'écran, comme les zones.
2. Chaque pastille prend la couleur que sa LED émettrait avec tous tes réglages de couleur. Le contour orange marque la LED sélectionnée, le rouge la LED 1, le vert la LED 2.
3. Décoche **Repérer (LED blanche)** puis clique **Tester les LED** : le ruban affiche cette image comme pendant la capture, avec ta luminosité réelle.
4. **Afficher / masquer le fond écran** met l'image en plein écran sur le moniteur capturé.
5. **Zone sur l'écran** encadre sur le moniteur la partie de l'image lue par la LED sélectionnée. **Pastilles à l'écran** dessine une pastille par LED le long des bords, dans la couleur émise.

Sur le tableau de bord, un clic sur une case de l'aperçu encadre sa zone sur l'écran pendant 4 secondes. Dans Suivi en jeu, **Pastilles LED à l'écran** montre en direct la couleur de chaque LED pendant la capture. Le cadre et les pastilles sont invisibles pour la capture et laissent passer les clics. Ce sont des outils de réglage : coupe les pastilles pour jouer.

## Fidélité des couleurs (0.9.0)

Dans Couleurs > Calibration avancée. Le bouton **Rendu fidèle recommandé** règle : WS2812B / SK6812 standard, correction 100 %, vibrance 40 %, couleur dominante 30 %, saturation 1, compensation du blanc 0 %.

| Paramètre | Rôle et valeurs |
|---|---|
| Type de LED | Couleurs de base du ruban. Les LED adressables ont un blanc natif très bleuté et un vert plus pur que celui de l'écran. Nullight convertit chaque couleur de l'écran en ce que les puces rouge, verte et bleue doivent émettre pour donner la même teinte : le blanc de l'écran devient un blanc neutre (D65) sur le mur, avec environ 35 à 55 % du bleu. « Standard » convient à la plupart des WS2812B / SK6812. Si le blanc reste bleuté, choisir « blanc très bleuté » ; s'il jaunit, « blanc peu bleuté ». |
| Correction des LED | 0 à 100 %. Force de cette conversion ; 0 retrouve l'ancien rendu. |
| Vibrance | 0 à 100 %. Rend plus colorées les couleurs pastel (coucher de soleil) dans l'espace OKLab, sans changer leur teinte. Les couleurs déjà vives et les gris, même légèrement teintés (ciel couvert, brouillard), ne bougent pas. Un ciel très clair est légèrement assombri plutôt que blanchi. |
| Couleur dominante | 0 à 100 %. Calculé sur le GPU : dans chaque zone, un pixel coloré compte jusqu'à 9 fois plus qu'un pixel gris. Un néon au bord d'une route grise reste coloré. |

Avec la conversion activée, la compensation du blanc est rarement utile : commencer à 0 %, et monter à 25 % seulement si les blancs dominent encore. La saturation peut rester à 1, la vibrance la remplace pour les couleurs pâles. Les gains RGB s'appliquent après la conversion : ils servent aux petites retouches de teinte du blanc sur le mur.

L'aperçu « Après réglages » tient compte du type de LED : il montre la couleur que le ruban doit émettre, pas les valeurs envoyées.

## Compensation du blanc (%)

Dans Couleurs > Calibration avancée. Elle réduit le poids des mélanges blancs et secondaires après le gamma, avant la luminosité globale. À 0 %, le traitement précédent est conservé ; à 100 %, un blanc pur est envoyé au tiers et une secondaire pure à la moitié. Les primaires pures gardent leur intensité ; un gris reste neutre. Les tons proches du blanc peuvent ainsi moins masquer les teintes, sans renforcer artificiellement un seul canal.

Comparer une scène fixe en changeant uniquement ce réglage, puis appliquer et démarrer. La nouvelle livraison d'essai l'active à 100 % ; une ancienne configuration sans ce champ conserve 0 %. Un résultat trop sombre peut justifier un compromis, par exemple 50 %. Cela ne change ni les zones, ni les cadences, ni les trois gains RGB. Les mires et les repères de câblage ignorent cette compensation pour rester comparables.

## Pause de l'interface en arrière-plan

À partir de la 0.6.3, l'animation, l'aperçu et le suivi se mettent en pause quand Nullight perd le premier plan, même si sa fenêtre reste visible. Ils reprennent quand tu reviens dans le logiciel. La capture et l'envoi aux LED continuent indépendamment. Les cadences visuelles limitées à 8 images/s pour le fond et 10 pour l'aperçu ne sont pas les cadences du moteur.
