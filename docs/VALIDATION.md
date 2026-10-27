# Validation de Nullight

## Version 0.6.3 — 26 octobre 2026

- Signalement : environ 3,2 % CPU sur la capture utilisateur, Nullight visible à l'arrière-plan. Deux relevés en lecture seule du processus 0.6.2 ont donné des valeurs plus faibles (environ 0,43 %, puis 0,08 % sur 12 processeurs logiques, fenêtres de 3 et 5 secondes). La pointe n'est donc pas reproduite ; ces relevés ne prouvent pas l'origine de la totalité de sa consommation.
- Coûts évitables trouvés : aperçu et suivi encore actualisés en arrière-plan ; allocations répétées de bitmaps/DC pour les contrôles et le dessin principal. Les minuteries visuelles sont désormais arrêtées en arrière-plan/minimisation et recréées à l'activation. Chaque gestionnaire de minuterie vérifie aussi l'état avant de travailler.
- Les surfaces parent, tampons des contrôles et tampon principal sont conservés entre les peintures, redimensionnés seulement si nécessaire et libérés à la destruction. Les éditeurs utilisent le même cache. Les contrôles invisibles ne sont plus invalidés par l'animation.
- Limites visuelles : environ 8 Hz pour le fond, 10 Hz pour l'aperçu ; l'aperçu standard n'est invalidé qu'après une nouvelle image. Les cadences, le calcul des couleurs, la précision GPU, les zones et la compensation du blanc sont inchangés. Les threads capture/sortie/interface sont nommés pour de futurs relevés.
- Test ajouté : fenêtre masquée, moteur en simulation, pause des minuteries, 300 notifications de minuterie sans allocation graphique, puis progression des compteurs de production de couleurs et d'envoi. Ce test ne mesure pas une capture de série réelle.
- Test graphique ajouté : 50 repeintures après préchauffage sans nouvelle allocation de tampon ; nombre de ressources GDI stable. Les références de texte, transparence, placement et couleur continuent de passer.
- Huit suites CTest réussies ; compilation Release x64 sans avertissement. Aucune prise de contrôle du bureau ni ouverture visible d'une version d'essai. Pas de chiffre de gain CPU/FPS revendiqué pour la version livrée ; validation vidéo à faire par l'utilisateur.

## Version 0.6.2 — 26 octobre 2026

- Lecture seule de la configuration Hyperion locale : instance 0, saturation 1,2, gamma RGB 2,2, luminosité 100, compensation de luminosité 100, mapping multicolor_mean. Comparaison du code public tag 2.0.16 : facteurs distincts pour les composantes primaires, secondaires et blanches. L'ancien encodeur Nullight n'avait qu'un facteur global.
- Ajout d'une compensation scalaire 0..1 avec interpolation flottante des sommets du cube RGB après gamma, avant luminosité et ordre des canaux. Valeur par défaut 0 pour préserver les anciennes configurations. La nouvelle livraison active explicitement 1 (100 %) comme unique nouveau paramètre. Ce n'est pas une émulation complète d'Hyperion : la saturation perceptuelle, les quantifications intermédiaires et l'échantillonnage restent différents.
- Tests de références : 4096 points RGB face à un calcul entier indépendant (tolérance 6 codes, couvrant les quantifications intermédiaires), blanc 85/85/85 à pleine compensation et luminosité, primaires 255, secondaire jaune 128/128/0, 256 niveaux neutres monotones, valeurs par LED distinctes, rejet des valeurs invalides et NaN, aperçu brut inchangé, bypass exact à 0 sur les références existantes.
- Les mires et le test de disposition désactivent la nouvelle compensation. L'aperçu utilise cette même règle pour les mires. Sauvegarde, chargement, résumé et diagnostic exposent le paramètre.
- Rejeu réel du shader sur la capture du coucher de soleil : 86 zones × 2 moyennes, erreur GPU/CPU maximale 0,00000488758 avec et sans compensation. Exemple d'envoi zone 20 : avant 152/145/88, après 64/59/30 avec les paramètres rapprochés d'Hyperion. Ces valeurs illustrent le changement, sans constituer une mesure des LED réelles.
- Sept suites CTest réussies ; compilation Release x64. Aucun contrôle du bureau ni envoi à un ruban. La fidélité et l'effet sur les FPS en jeu restent à confirmer chez l'utilisateur.

## Version 0.6.1 — 26 octobre 2026

- Cause reproduite dans la disposition : les rectangles mémorisés des sélecteurs conservaient la hauteur de liste native (180 à 270 pixels), alors que les contrôles personnalisés étaient initialement créés sur 32 pixels. Le repli du menu réappliquait ces grandes hauteurs aux contrôles fermés. La hauteur est désormais normalisée dans la disposition et protégée dans WM_WINDOWPOSCHANGING. La liste popup conserve son dimensionnement indépendant.
- Le titre de l'aperçu chevauchait le bouton À quoi ça sert : sa largeur est réduite. Le nouveau test vérifie les intersections de tous les contrôles visibles du contenu, dans les cinq pages, menu ouvert et fermé, sur quatre passes.
- Textes, boutons, cases et sélecteurs sont dessinés hors écran puis copiés en une opération. Le dessin GDI+ se termine avant le texte GDI. Les fenêtres principale et des éditeurs utilisent la composition de leurs descendants. L'animation et le moteur conservent leurs horloges.
- Tests cachés : redimensionnements répétés sans agrandissement du sélecteur ni popup ouverte, texte visible sur plusieurs fonds animés, 20 combinaisons page/menu sans chevauchement, rendu des pages hors écran. Les rendus générés ont été inspectés sans ouverture du logiciel ni contrôle du bureau.
- Sept suites CTest validées sur le binaire Release x64. La disparition du clignotement sur le bureau et la manipulation réelle des listes restent à confirmer par l'utilisateur. Aucun benchmark des FPS en jeu n'est déduit de ces vérifications.

## Version 0.6.0 — 26 octobre 2026

- Compilation Release x64 sans avertissement ; six suites CTest réussies. Aucune prise de contrôle du bureau, aucune fenêtre de logiciel affichée pendant les vérifications.
- Nouveau test caché : contrat des listes de sélection (ajout, texte, sélection, limites, remise à zéro), port COM saisissable, touches directionnelles, dessin hors écran, correspondance des fonds parent/enfant, transparence des cartes et animation arrêtée sur fenêtre cachée.
- Fond : image procédurale 240 × 160 agrandie, cadence visuelle limitée à environ 12 Hz, animation suspendue lorsque la fenêtre est réduite ou hors du premier plan. Option persistante dans Aide. Le moteur de capture et la calibration ne changent pas.
- Mesure indicative hors écran du fond seul : environ 1,8 ms par image à 800 × 500 sur cet environnement (moyenne de 30 images). Ce chiffre exclut les contrôles, le rendu complet et le jeu ; il ne prouve pas l'absence d'impact sur les FPS.
- Inspection du code : repli du menu et recalcul horizontal du contenu, conservation des noms des paramètres et contrôles COM éditables. Pas d'essai visuel interactif du survol et des listes ouvertes : validation à faire par l'utilisateur sur le binaire livré.

## Version 0.5.1 — 26 octobre 2026

- Correction limitée aux libellés, aux textes d'aide et aux documents de livraison. Les noms habituels de Capture, Capture et performances, Profondeur et des quantités LED sont rétablis ; les exemples inline ajoutés récemment sont retirés.
- Les cadres d'aide affichent des textes courts : rôle, exemple et conséquence d'un changement. Les introductions sont adaptées à la page ou à l'éditeur. Le moteur, les réglages sauvegardés et les fonctionnalités ne sont pas modifiés.
- Compilation Release x64 et cinq suites CTest validées. Aucun outil de contrôle du bureau utilisé, aucune interface de Nullight ouverte pour cette correction. Pas de nouvelle vérification visuelle interactive.

## Version 0.5.0 — 26 octobre 2026

- Cinq suites CTest réussies sur le binaire de livraison : noyau, démarrage USB invalide sans capture, arrêt noir, GPU/UDP et calibration interactive. Compilation Release x64 sans avertissement sur le passage final.
- Cause identifiée dans le code de l'ancien aperçu : la ligne brute était publiée par la capture, la ligne corrigée provenait du lissage de sortie et pouvait encore contenir l'image précédente. Le nouveau Snapshot publie atomiquement le brut et la cible traitée de la même capture ; la comparaison par défaut utilise cette paire. L'option Voir le lissage conserve séparément la vue en transition. L'éclairage et son lissage ne sont pas modifiés par cette option.
- Tests nouveaux : même image noire sans teinte résiduelle, différence de luminosité avec gamma sans introduction d'un canal absent, distinction explicite d'une ancienne couleur lissée, non-mutation de la configuration par le calcul d'aperçu.
- Placement libre : déplacement d'une LED physique avec conservation de la taille de sa zone, déplacement de cette seule zone, conservation des autres LED, placement valide au coin, rejet sans mutation hors limites, regroupement spatial contenant toutes les LED, lecture/écriture des positions physiques.
- Vérification dans une copie distincte en simulation : capture démarrée ; option Voir le lissage cochée et légende En transition visible ; déplacement de la LED 1 depuis le bas vers l'intérieur de la partie supérieure droite ; numéro et limites mis à jour ; enregistrement puis relecture de Nullight.positions (86 positions) et de l'INI (freePositions=1). Gamma 1,8, contraste 40 % et sortie simulée conservés dans cette copie.
- Capture et performances : libellés et exemples visibles clarifiés ; les quatre nombres ne désignent pas les FPS du jeu. Les quantités de disposition sont présentées comme base du cadre automatique ; les placements libres ont priorité. Les anciens INI/zones sans positions restent compatibles.
- La copie livrée reprend les fichiers de la version ouverte sur le Bureau, et non les déplacements de l'essai : 86 LED, COM4 à 115200, gamma 1,8, luminosité 60 %, contraste 40 %, lissage 40 ms, capture 30 et sortie demandée 60. Aucun fichier de l'ancienne version n'est modifié.

L'aperçu reste un modèle de lumière proportionnelle au PWM, pas une mesure des LED ou du mur. Les différences dues au gamma, à la luminosité, au contraste et au seuil noir restent attendues. Les nouveaux placements et le rendu physique USB sont à vérifier par l'utilisateur ; aucune comparaison des FPS en jeu n'est déduite des tests.

## Version 0.4.0 — 26 octobre 2026

- Compilation Release x64 réussie sans avertissement. Cinq suites CTest : noyau, absence USB sans capture, arrêt noir, GPU/UDP, et nouveau test de calibration interactive.
- Tests nouveaux : correspondance bijective entre zone canonique et LED physique pour tous les décalages et les deux sens d'un petit ruban ; repère blanc limité à la seule LED demandée ; couleurs de référence des quadrants ; luminosité plafonnée à 35 % et respect d'une valeur utilisateur plus faible ; édition d'une zone physique sans modification des autres ; rejet d'une zone invalide sans mutation.
- Test réseau local du nouveau worker : paquets DDP reçus, sélection physique et couleur du fond conformes, mise à jour sans rouvrir la sortie, ancienne fin du ruban mise au noir après réduction de quantité, noir à l'arrêt. Port USB inexistant : erreur asynchrone remontée sans capture d'écran.
- Vérification dans une copie en simulation : capture démarrée, environ 30 nouvelles images/s et 60 sorties simulées/s dans le suivi pendant l'observation ; clic dans l'aperçu donnant le côté et la LED physique ; ouverture de l'éditeur ; fond quadrants plein écran avec l'éditeur devant ; dessin par glissement et nouvelles limites visibles ; lancement du test sans matériel ; annulation puis comparaison binaire du fichier de zones, inchangé.
- Le contrôle visuel a entraîné plusieurs corrections : coordonnées réelles à l'intérieur de l'image, numéros à l'extérieur ; sélecteurs physiques fixes pendant l'édition d'une zone ; aide de l'éditeur défilable ; boutons explicites pour choisir les trois fonds. L'actualisation du petit aperçu est portée de 2 à environ 15 Hz, séparément du moteur. Aucune cadence de capture utilisateur n'est modifiée automatiquement.
- Les fenêtres avancées reçoivent un panneau d'aide visible et deux préréglages de lissage dans les performances. Les gamma, couleurs et paramètres de connexion existants restent prioritaires.
- Configuration livrée copiée de l'application réellement ouverte à `C:/Users/kfouc/Desktop/Nullight-0.3.0` : luminosité 60 %, gamma 2,2, COM4 à 115200, 86 LED, offset 67, profondeurs 2 %. Aucun fichier de ce dossier n'a été modifié par la préparation.

Les essais en simulation et sur réseau local ne valident ni l'effet physique de la nouvelle calibration sur le ruban USB, ni la réception matérielle DDP, ni un gain de FPS en jeu. Le fond de réglage est simulé et échantillonné en 9 × 9 points par zone ; ce n'est pas un test de capture réelle du jeu. Pas de validation sur d'autres échelles Windows ou en utilisation prolongée.

## Version 0.3.0 — 25 octobre 2026

- Compilation Release x64 MSVC réussie, sans avertissement sur la dernière compilation. Interface native Win32/GDI+, sans moteur Web ajouté.
- Quatre suites CTest réussies : noyau couleur/géométrie/protocoles, port inexistant sans capture, arrêt avec sortie noire en simulation, GPU et réception UDP locale.
- Inspection visuelle des cinq pages et des quatre éditeurs : disposition, calibration, profondeur, performances. Contrôle du panneau d'aide sur le débit USB ; association des bulles d'aide aux champs avancés vérifiée dans le code. Les bulles de chaque champ n'ont pas toutes été observées individuellement.
- Texte du résumé rétabli dans sa carte ; valeurs numériques simplifiées ; schéma épaissi et coins réservés pour rendre les repères lisibles, sans modifier les coordonnées envoyées au moteur.
- Démarrage et arrêt vérifiés dans une copie séparée configurée en simulation. Capture effective DXGI sur le bureau, environ 30 images nouvelles/s et 60 sorties simulées/s pendant l'observation, zéro reconnexion affichée. Après arrêt, aperçu LED noir.
- Validation de l'éditeur de performances sans modification puis relecture de l'INI : gamma 2,2, luminosité 50 %, profondeurs 2 %, offset 67, capture 30, sortie 60, précision 256, lissage 45, moyenne visuelle et contraste 0 conservés. COM4 conservé ; seule la copie de test utilisait la simulation.
- Mesure ponctuelle, fenêtre visible en simulation, 86 LED : **0,4531 seconde CPU en 10,03 secondes**, sur 12 processeurs logiques, soit environ **0,38 % de la capacité CPU totale** en moyenne ; mémoire privée relevée **42,2 Mio**. Cela inclut le processus de test et son moteur, pas uniquement le décor. Une première tentative de mesure dans le contexte restreint ne voyait pas ce processus : ses valeurs nulles ont été écartées. La mesure valide a été faite dans le contexte autorisé.
- Décor statique mis en cache, aucune animation en boucle. Le code suspend l'actualisation de l'interface lorsque la fenêtre est réduite, sans arrêter le moteur. Aucun essai prolongé ni benchmark comparatif des FPS en jeu n'est déduit de ce contrôle.
- Livraison séparée dans `dist/Nullight-0.3.0`, configuration copiée de `dist/Nullight-0.2.0` ; le dossier précédent et le thème Nebula fourni restent inchangés.

Les LED physiques, la fidélité sur le mur, la réception DDP matérielle, les autres échelles Windows et le gain réel en jeu restent à valider. Cette refonte conserve le moteur couleur ; elle ne prétend pas apporter la couverture complète d'Hyperion.

## Version 0.2.4 — 25 octobre 2026

- Capture bureau 1919 × 1079 rejouée dans le shader pour les 86 zones et les deux méthodes : accord avec la référence CPU, erreur maximale linéaire 4,18 × 10^-6. Le fond rouge/rose est bien capturé comme tel.
- Exemple d'une zone : couleur source approximative (194,71,82). À luminosité 65 %, gamma 1 produit (126,46,53) en commandes RGB ; gamma 2,2 produit (91,10,14). Ces valeurs de commande ne sont pas des mesures physiques de lumière.
- Vérification de la configuration Hyperion locale, en lecture seule : gamma 2,2 pour rouge/vert/bleu. Le gamma global de Nullight était resté à 1. Réglage 2,2 appliqué dans l'interface active, à luminosité inchangée 65 %, moyenne visuelle et contraste nul conservés. **Retour utilisateur : le fond rouge/rose est mieux restitué par les LED.** La validation ne porte pas encore sur toutes les scènes du jeu.
- Correction d'aperçu : une ligne Image distincte montre la capture avant traitements de sortie ; une ligne LED estimées présente un modèle PWM linéaire reconverti en sRGB pour le moniteur. Cette estimation est explicitement non mesurée. Les octets envoyés au matériel ne sont pas modifiés par le calcul de l'aperçu. Le dessin utilise deux petites lignes de pixels, sans lire l'écran complet vers le CPU.
- Quatre suites CTest réussies. Tests supplémentaires : valeurs de commande sur le fond rouge aux deux gamma, estimation moins délavée dans le modèle, extrémités noir/blanc et absence de mutation du flux de sortie. Compilation Release x64 réussie.
- Comparaison matérielle plus complète, quantification des couleurs et scènes très sombres restent à valider. Un gamma plus élevé peut réduire les niveaux distincts disponibles près du noir sur une sortie RGB 8 bits ; aucun dithering n'est annoncé.

## Version 0.2.3 — 25 octobre 2026

- Analyse de la capture fournie (1919 × 1079), avec les 86 zones et 256 points par zone de la configuration utilisateur courante. Profondeur 1 % et décalage 67 observés dans cette configuration ; aucun de ces choix utilisateur modifié.
- Sur la zone canonique 9, l'ancienne moyenne lumineuse reconvertie en sRGB donne environ (138,146,159), contre (120,118,124) pour la moyenne des pixels sRGB. Zone 81 : (113,112,109), contre (83,84,69). Valeurs avant luminosité/calibration, contraste naturel désactivé pour isoler le calcul. Ces résultats confirment un écart de rendu des zones mixtes ; ils ne démontrent pas une erreur de coordonnées ou de canaux de capture.
- Ajout de l'option GPU Moyenne visuelle. Les deux méthodes renvoient des couleurs linéaires au même pipeline pour éviter une double conversion de gamma. L'ancien mode reste le défaut de compatibilité.
- Quatre suites CTest réussies. Références GPU/CPU étendues à 576 comparaisons : deux méthodes × trois précisions × quatre rotations × 24 zones. Références uniformes BGRA rouge/vert/bleu/couleur mixte/blanc testées dans les deux méthodes. Cas moitié noire/moitié blanche : sortie linéaire attendue 0,5 dans l'ancien mode et environ 0,214 dans le mode visuel ; encodage final proche de 188 et 128 respectivement à luminosité 100 % et gamma 1. FP16 uniforme aussi vérifié pour les deux méthodes.
- Relecture de la capture utilisateur dans le vrai shader sous WARP, comparaison indépendante de chaque zone sur CPU : **86 zones × deux méthodes réussies**, erreur maximale absolue en linéaire **3,04 × 10^-6**. Aucun envoi matériel. L'outil optionnel `nullight_frame_replay` accepte un fichier image, un INI Nullight et un chemin CSV ; il exporte les résultats par LED physique et zone source. Le CSV de cette session est conservé dans le dossier build, sans recopier l'image dans la livraison.
- Interface inspectée en simulation, sélection du mode visuel et sauvegarde de la clé `averaging=1` vérifiées. Deux boutons radio rendent la comparaison explicite. Placement, profondeur et calibration conservés.
- La qualité perçue sur le ruban, la réponse réelle à la luminosité/gamma et l'impact FPS restent à vérifier par l'utilisateur. Les couleurs envoyées en PWM ne mesurent pas directement la lumière émise par le ruban ou réfléchie par le mur.

## Version 0.2.2 — 25 octobre 2026

- Ajout d'un contraste naturel réglable 0–100 %, préréglage modéré 40 %, désactivé par défaut. Traitement des couleurs calculées sur GPU, une seule fois par nouvelle image, avant le lissage de sortie. Les mires LED sont exclues.
- Quatre suites CTest réussies ; noyau : 16019 vérifications cumulées. Nouveaux cas : plusieurs verts sombres, contraste interzones accru, ordre des luminances conservé, gain borné, ratios RGB préservés, blanc lumineux protégé, vrai noir conservé, scène uniforme inchangée même après changement de scène, référence indépendante de la cadence, absence de traitement à force nulle, force 40 % moins forte que 100 %, valeurs invalides/non finies, teintes bleues sombres et faibles composantes colorées non effacées par le seuil de luminance.
- Correction associée au mode actif : le seuil noir s'applique à l'ensemble d'une zone via son canal maximal ; cela préserve une zone bleue visible même si sa luminance pondérée est faible. Le mode désactivé conserve l'ancien chemin d'encodage pour la comparaison.
- Coût CPU ponctuel du traitement supplémentaire avec recopie de 86 zones : environ 2,05 microsecondes par image sur 20000 itérations Release. Hors capture, pilote, interface, liaison et jeu : ce n'est pas une mesure d'impact sur les FPS.
- Panneau inspecté visuellement en simulation, préréglage à 40 % appliqué, clé INI relue à 0,4. Le profil 86 LED, le décalage, le sens et la profondeur existante sont conservés. La capture avec ce réglage est testée en simulation ; aucun envoi physique au ruban pendant ces vérifications.
- Fidélité et perception sur le mur dans le jeu, scintillement en usage prolongé et impact FPS à valider par l'utilisateur. Le mode n'est pas annoncé comme une calibration photométrique du matériel.

## Version 0.2.1 — 25 octobre 2026

- Ajout d'un panneau de profondeur accessible directement, haut/bas et gauche/droite séparés, préréglages 2 % et 5 %.
- Correction : le changement de profondeur des zones importées préserve les positions le long du cadre, les bords d'ancrage, l'ordre, le nombre de LED, le décalage et le sens. La modification dans l'éditeur de disposition utilise la même fonction.
- Tests ajoutés sur les 86 zones importées, dimensions par axe, conservation des positions et du départ physique, modification répétée, zone volontairement décalée et rejet d'une profondeur invalide sans mutation du profil. Les quatre suites CTest passent.
- Panneau inspecté visuellement en simulation ; préréglage 2 % appliqué, sauvegarde INI et fichier de zones relus indépendamment : 86 zones à 2 %, décalage 68 et sens inverse conservés. Aucun envoi physique pendant cet essai.
- L'amélioration visuelle des couleurs sur le ruban reste à confirmer par l'utilisateur.

## Version 0.2.0 — 25 octobre 2026

- Configuration Hyperion lue dans la base locale en lecture seule, uniquement les paramètres utiles et les zones : 27/17/25/17, total 86, Adalight COM4 à 115200, zones de départ en bas à gauche allant vers la droite. Aucun fichier Hyperion modifié. Le profil livré contient les coordonnées de zones et une configuration Nullight ; aucun identifiant ou jeton Hyperion.
- Quatre suites CTest réussies. Le noyau compte 15371 vérifications dont l'exploration de tous les 86 départs et des deux sens : permutation bijective, aucune zone oubliée ou dupliquée. Vérification indépendante des extrémités de chaque côté, première LED bas-gauche et deuxième à droite, import des 86 zones exactes, relecture après export, refus des zones invalides et saturation/gamma par canal.
- Tests GPU, BGRA, FP16 synthétique, anneau borné, DDP local, démarrage USB invalide et arrêt noir existants toujours réussis. Compilation Release x64 réussie.
- Éditeur inspecté visuellement en simulation : profil 86 LED chargé, champs et aperçu vérifiés, application et sauvegarde contrôlées. Redémarrage de la copie de test : zones et paramètres relus correctement. Calibration couleur et panneau performances ouverts et inspectés ; annulation et application vérifiées.
- Bug trouvé pendant le contrôle visuel : les zones des coins recouvraient le repère rouge. Les LED 1 et 2 sont maintenant peintes en dernier ; rouge et vert vérifiés visibles. Les fenêtres de réglages sont positionnées dans la zone de travail du moniteur.
- Capture réelle en simulation des 86 zones importées à 30 images/s : observation 30,1 nouvelles images/s et 60,2 sorties simulées/s, zéro reconnexion sur l'observation. Sur une fenêtre de cinq secondes après initialisation : 625 ms CPU sur 5,05 s, soit environ 12,4 % d'un cœur en moyenne. Une mesure au démarrage était plus élevée (796,875 ms sur 5,04 s). Ces mesures ponctuelles incluent le pilote et l'interface ; elles ne sont pas comparées à Hyperion et ne prouvent aucun gain de FPS.
- Profil d'essai livré initialement à 15 images/s de capture pour reprendre la cadence de la configuration Hyperion montrée. Observation en simulation : 15,7 images nouvelles/s, 58,8 sorties simulées/s, zéro reconnexion ; mesure CPU ponctuelle 656,25 ms sur 5,04 s (environ 13 % d'un cœur), donc aucun gain CPU démontré par rapport à l'observation à 30 images/s. La cadence de sortie et la limite série sont indépendantes. La fidélité physique, l'extinction matérielle, les pics CPU en jeu et le gain FPS restent à confirmer par l'utilisateur.

## Calibration 0.1.3 — 25 octobre 2026

Deux modes ajoutés : première LED physique blanche fixe, ou première rouge et deuxième verte. Le décalage et le sens des zones écran ne s'appliquent pas à ces mires de câblage. Aucun réglage utilisateur n'est modifié automatiquement. Compilation Release réussie et quatre suites existantes toujours réussies. Le positionnement réel et le nombre de LED restent à déterminer avec l'utilisateur ; les couleurs déplacées sur le ruban ne sont pas présentées comme une erreur de capture démontrée.

## Correctif 0.1.2 — 25 octobre 2026

- Retour utilisateur : les trois mires LED rouge/verte/bleue correspondent aux couleurs demandées. L'ordre de canaux choisi par l'utilisateur est conservé sans modification automatique ; aucune permutation n'est présentée comme correctif du blanc. GBR était enregistré au début du diagnostic, puis RGB était affiché lors de la vérification finale de l'interface : garder le réglage qui valide les trois mires.
- Arrêt explicite : le fil de sortie envoie une trame RGB noire avant de libérer le contrôleur ; en USB, la file du pilote est attendue avec délai maximal d'une seconde et une courte marge finale. La fermeture de la fenêtre demande aussi cette extinction. Un changement de réglages conserve la dernière couleur pendant le redémarrage.
- Ajout d'une barre des couleurs calculées et d'une mire écran quatre quadrants pour isoler capture et disposition. Le nombre réel de LED par côté reste inconnu ; les valeurs actuelles 60/34/60/34 sont des valeurs configurées, pas des mesures du ruban.
- Quatre suites CTest réussies : noyau, démarrage USB invalide, arrêt/extinction en simulation, GPU et DDP. Ajout de références BGRA (format DXGI) rouge, verte, bleue, couleur mixte et blanche : 188 zones contrôlées par couleur. La réception du paquet DDP noir est vérifiée après des trames colorées.
- Ces tests confirment le calcul et les trames, pas la fidélité physique du ruban USB. L'effet de l'extinction sur le contrôleur et la correspondance sur la mire écran restent à valider par l'utilisateur.

## Correctif 0.1.1 — 25 octobre 2026

- Défaut reproduit sur la configuration enregistrée : COM3 choisi, COM4 présent dans Windows. L'ouverture de COM3 renvoie l'erreur Windows 2 (port absent), pas une preuve qu'Hyperion occupe le port. Aucun envoi à COM4 n'a été effectué.
- Nouveau message observé dans l'interface : COM3 absent, COM4 détecté, erreur Windows 2. Sélecteur COM modifiable inspecté dans l'interface.
- Compilation Release sans avertissement sur le dernier passage ; trois suites CTest réussies, dont `missing_usb_starts_no_capture`. Ce test tente d'ouvrir un port inexistant et vérifie qu'aucun fil de moteur ne démarre et qu'aucune image n'est capturée. Tests existants noyau et GPU/DDP toujours réussis ; vérifications des erreurs série absente et refusée ajoutées.
- Mesure du processus après l'échec COM3 reproduit : **31,25 ms de CPU sur 5,05 secondes**, soit environ 0,62 % d'un cœur en moyenne. Mesure ponctuelle du repos après erreur, pas du fonctionnement Ambilight ni d'un percentile des pics.
- Correctifs de charge : initialisation de sortie avant toute capture ; aucune capture au démarrage si le port est indisponible ; pause lors des erreurs de sortie ; reconnexion à 5 s au lieu de 1 s ; cadence capture adaptée au plafond série ; shader compilé une seule fois par processus.
- Les pics CPU observés par l'utilisateur en fonctionnement, le bon débit du firmware et la compatibilité physique du contrôleur restent à valider. La mesure précédente ne prouve pas leur résolution complète.

## Validation initiale 0.1.0

Date : 25 octobre 2026. Compilation x64 Release, MSVC 19.51, SDK Windows 10.0.28000.0, C++20. Le runtime C++ est lié statiquement. Aucune bibliothèque tierce embarquée.

## Résultats obtenus

| Vérification | Résultat |
|---|---|
| Configuration et compilation CMake | Réussies, exécutable Windows produit |
| Suite noyau | 389 vérifications réussies |
| Shader HLSL exécuté sous Direct3D WARP | 288 comparaisons de couleurs LED réussies avec une référence CPU |
| Précision et orientations | 64, 256 et 1024 échantillons ; rotations 0°, 90°, 180° et 270° sur textures synthétiques |
| Anneau GPU | Trois soumissions acceptées, quatrième ignorée lorsque l'anneau est plein ; lecture asynchrone obtenue |
| FP16 | Blanc scRGB synthétique conforme à la référence 80 / blanc configuré |
| DDP réel en boucle locale | Datagrammes reçus ; fragments, offsets, séquences, format RGB24 et données conformes |
| Capture réelle du bureau | Réussie sur AMD Radeon RX 6750 XT après repli DXGI |
| Interface Windows | Ouverte et inspectée visuellement ; champs et contrôles accessibles ; démarrage et arrêt en simulation vérifiés |
| Simulation dans l'interface | Observation à environ 60 nouvelles images/s, environ 58 sorties simulées/s, appel capture CPU affiché à 0,2 ms, zéro reconnexion sur l'observation |

La suite noyau couvre : géométrie et marges, conversions sRGB avec références connues et aller-retour sur 256 valeurs, stabilité du lissage selon la cadence, gains et luminosité, sens et décalage, ordres de canaux, seuil noir, données non finies, limites et valeurs invalides, paquet Adalight de référence et checksum multi-octets, DDP et reconstruction à plusieurs tailles jusqu'à 4096 LED, plafond série 8N1.

## Mesures ponctuelles

- Pipeline **CPU seulement** : lissage + conversion couleur + construction DDP pour 188 LED, 20000 itérations Release, environ **13,6 µs/trame** sur le passage relevé. Ce résultat exclut capture, GPU, liaison physique et interface ; il ne constitue pas une mesure de l'impact en jeu.
- Capture réelle pendant cinq secondes, 188 LED, précision 256 : **162 résultats de couleurs nouveaux**, somme des temps CPU des appels capture **46,90 ms**, appel le plus long **9,66 ms**. Le bureau n'est pas forcément renouvelé à chaque interrogation. Le maximum peut inclure une première allocation ; aucun percentile stable n'est déduit de cet essai court.
- Ces chiffres sont des observations ponctuelles. Le temps CPU d'un appel ne mesure pas le coût GPU, la latence écran-vers-LED, ni les FPS du jeu.

## Problèmes rencontrés et corrections

- L'arrondi de la pleine échelle sRGB pouvait donner 127 au lieu de 128 à 50 % de luminosité. L'extrémité sRGB 1 est désormais exacte et la vérification passe.
- Le type DDP a été aligné sur RGB24 `0x0B`, avec séquence par paquet et PUSH uniquement sur le dernier fragment, en vérifiant la documentation et les définitions du récepteur WLED.
- `DuplicateOutput1` a renvoyé `DXGI_ERROR_UNSUPPORTED` sur la session testée. Le backend réessaie maintenant avec `DuplicateOutput` pour les cas non pris en charge ou paramètres refusés. La capture effective a ensuite réussi sur la RX 6750 XT. Un repli peut convertir la capture en BGRA8 ; il ne garantit donc pas une conservation HDR.
- Le contexte d'exécution restreint bloquait la compilation et la réception UDP locale. Compilation et tests réseau ont été relancés dans le contexte autorisé ; les suites ont ensuite réussi. Aucune modification de pare-feu ou de paramètres de sécurité n'a été faite.

## Non validé

- Port COM, firmware, débit et compatibilité Adalight du ruban de l'utilisateur : contrôleur pas encore identifié, aucun port matériel commandé pendant ces tests.
- Réception physique DDP sur un contrôleur WLED ou autre matériel.
- FPS moyens, 1 % bas et régularité d'image dans un jeu ; comparaison avec Hyperion.
- Latence réelle jusqu'aux LED, scintillements électriques, alimentation, firmware et liaison du ruban.
- HDR réel et fidélité physique des couleurs ; écran portrait réel ; écrans multiples simultanés.
- Veille/réveil, reconnexion USB et changements de mode d'affichage en usage prolongé.
- Validation de l'interface par l'utilisateur et comportement sur différents réglages de mise à l'échelle Windows.

La livraison est une base de test fonctionnelle. Elle n'est pas annoncée comme plus rapide qu'Hyperion avant une comparaison équitable, ni comme compatible avec tous les contrôleurs.
