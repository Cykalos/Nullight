# Changelog

Chaque version est décrite en français puis en anglais.
Each version is described in French, then in English.

## 0.14.1 — 2026-11-17

### Français

**Contrôleur USB qui ne répond plus**
- Après un incident USB (par exemple Ctrl+Alt+Suppr ou une mise en veille), certains pilotes USB-série (CH340, CP210x…) refusent les réglages du port. Nullight affichait alors « Debit USB refuse par le pilote » et ne démarrait pas, même après un redémarrage du logiciel.
- Nullight fait désormais trois essais d'ouverture, en rouvrant le port et en repartant de réglages propres, ce qui suffit quand le pilote se débloque seul.
- Si le pilote reste bloqué, le ruban démarre quand même : la carte « Suivi » indique le problème avec le code d'erreur Windows et le conseil de débrancher puis rebrancher le câble USB du contrôleur. Nullight réessaie toutes les 5 s et reprend l'envoi dès que le contrôleur répond, sans clic supplémentaire.
- Un port absent, mal choisi ou déjà utilisé par un autre programme reste signalé tout de suite au démarrage.

### English

**USB controller that stops answering**
- After a USB incident (for example Ctrl+Alt+Del or sleep), some USB-serial drivers (CH340, CP210x…) reject the port settings. Nullight then showed "Debit USB refuse par le pilote" (USB rate rejected by the driver) and would not start, even after restarting the app.
- Nullight now makes three attempts, reopening the port and starting from clean settings, which is enough when the driver recovers by itself.
- If the driver stays stuck, the strip starts anyway: the status card shows the problem with the Windows error code and advises unplugging and replugging the controller's USB cable. Nullight retries every 5 s and resumes sending as soon as the controller answers, with no extra click.
- A missing port, a wrong port or a port used by another program is still reported right away at start.

## 0.14.0 — 2026-11-10

### Français

**Création libre : dessiner ses propres effets**
- Nouveau type d'effet **Création libre**, et bouton **Nouvelle création** dans l'éditeur d'effets. Un effet n'est plus limité aux modèles : on le peint soi-même.
- **Peindre** : l'aperçu devient une toile. Un clic sur le contour de LED ajoute un repère de couleur ; on le fait glisser pour le déplacer, double-clic pour changer sa couleur, clic droit pour le supprimer. Entre deux repères, les couleurs se fondent (« Dégradé doux ») ou restent nettes.
- **Étapes** : une création enchaîne jusqu'à 16 étapes peintes, chacune avec sa durée et son fondu vers la suivante. La frise « Étapes » permet d'en ajouter, d'en dupliquer, d'en supprimer et de changer leur ordre.
- **Mouvement** : « Tours/min » fait tourner tout le dessin autour de l'écran ; « Sens inverse » change le sens ; « Vitesse » accélère ou ralentit toute la séquence. La case « Lecture » joue l'effet complet ; décochée, l'aperçu montre l'étape à peindre.
- Passer un effet existant en « Création libre » reprend ses couleurs comme point de départ. Un exemple, « Aurore (création libre) », est fourni avec les effets par défaut.

**Éditeur d'effets**
- Bouton **Enregistrer**. Fermer avec des modifications non enregistrées propose de les enregistrer, de les abandonner ou de rester dans l'éditeur. L'état (« Tout est enregistré » ou non) est affiché en bas.
- « Fermer » ne change plus l'effet utilisé : le ruban reprend l'effet en cours après avoir montré ceux parcourus dans l'éditeur. Seul « Utiliser cet effet » change d'effet.
- Baisser le nombre de couleurs puis le remonter retrouve les couleurs d'avant (par exemple pour « Feu de cheminée »). Elles sont gardées dans `Nullight.effects`.
- Les couleurs sont masquées pour les types qui ne les utilisent pas (Arc-en-ciel). Vitesse et taille sont grisées pour une couleur fixe.
- Le bouton « Utiliser cet effet » ne s'affiche plus en bouton Windows blanc après un clic sur une case de couleur. Le choix du nombre de couleurs n'est plus coupé (« 3 couleu… »).
- Fenêtre agrandie (1240 × 760) avec un aperçu plus grand.

**Tableau de bord**
- L'aperçu des couleurs suit un effet lumineux à 30 images par seconde, aussi fluide que l'aperçu de l'éditeur. En capture d'écran, il reste à 10 images par seconde.

**Compatibilité**
- Les fichiers `Nullight.effects` de la 0.13.0 se chargent sans changement.

**Tests**
- Création libre : repères nets et fondus, enchaînement et fondu des étapes, boucle, rotation dans les deux sens, repères non triés refusés, enregistrement et relecture des étapes et des couleurs masquées, lecture des fichiers 0.13.0.
- Le contrôle des textes coupés couvre l'éditeur dans ses trois présentations (avec couleurs, arc-en-ciel, création libre). Les lancements manuels de l'intégration continue enregistrent une capture de chaque présentation.

### English

**Free creation: draw your own effects**
- New **Création libre** (free creation) effect type, and a **Nouvelle création** (new creation) button in the effects editor. Effects are no longer limited to templates: you paint them yourself.
- **Painting**: the preview becomes a canvas. A click on the LED outline adds a color mark; drag it to move it, double-click to change its color, right-click to delete it. Between two marks colors either blend ("Dégradé doux", smooth gradient) or stay sharp.
- **Scenes**: a creation plays up to 16 painted scenes in turn, each with its own duration and fade into the next one. The "Étapes" (scenes) strip adds, duplicates, deletes and reorders them.
- **Motion**: "Tours/min" (turns per minute) spins the whole picture around the screen; "Sens inverse" reverses it; "Vitesse" (speed) speeds up or slows down the whole sequence. The "Lecture" (play) box plays the full effect; unchecked, the preview shows the scene being painted.
- Switching an existing effect to free creation starts from its colors. An example, "Aurore (création libre)", ships with the default effects.

**Effects editor**
- **Enregistrer** (save) button. Closing with unsaved changes offers to save them, discard them or stay in the editor. The state ("Tout est enregistré", all saved, or not) is shown at the bottom.
- "Fermer" (close) no longer changes the effect in use: the strip goes back to the current effect after showing the ones browsed in the editor. Only "Utiliser cet effet" (use this effect) switches effects.
- Lowering the number of colors and raising it again brings the previous colors back (for example in "Feu de cheminée"). They are kept in `Nullight.effects`.
- Colors are hidden for types that ignore them (rainbow). Speed and size are greyed out for a fixed color.
- The "Utiliser cet effet" button no longer turns into a white Windows button after clicking a color box. The color count choice is no longer clipped ("3 couleu…").
- Larger window (1240 × 760) with a bigger preview.

**Dashboard**
- The color preview follows a lighting effect at 30 frames per second, as smooth as the editor preview. In screen capture it stays at 10 frames per second.

**Compatibility**
- `Nullight.effects` files from 0.13.0 load unchanged.

**Tests**
- Free creation: sharp and blended marks, scene sequence and fades, looping, rotation both ways, unsorted marks rejected, saving and loading scenes and hidden colors, loading 0.13.0 files.
- The clipped-text check covers the editor in its three layouts (with colors, rainbow, free creation). Manual CI runs save a picture of each layout.

## 0.13.0 — 2026-11-10

### Français

**Éclairage sans capture : couleur fixe et effets lumineux**
- Le choix **Mode** du tableau de bord propose deux nouveaux modes en plus de « Capture écran » et des mires : **Couleur fixe** et **Effet lumineux**. Le ruban fonctionne alors comme un éclairage classique, sans capturer l'écran.
- **Couleur fixe** : le bouton « Couleur… » à côté du mode ouvre le sélecteur de couleur de Windows. La couleur est appliquée tout de suite si le ruban tourne déjà dans ce mode.
- **Effet lumineux** : le bouton « Effets… » ouvre l'éditeur d'effets.
  - Liste d'effets : créer, dupliquer, renommer, supprimer.
  - 7 types : couleur unie (ou dégradé fixe), respiration, arc-en-ciel, dégradé animé, comètes, scintillement, feu.
  - Réglages : 1 à 4 couleurs, vitesse (10 à 500 %), taille (5 à 100 %, son rôle dépend du type), sens inverse.
  - Aperçu animé des LED autour d'un écran, avec la disposition réelle du ruban.
  - Quand le ruban est déjà en mode « Effet lumineux », il suit les modifications en direct. « Utiliser cet effet » passe le ruban sur l'effet choisi.
- Sept effets prêts à l'emploi : Blanc chaud, Respiration bleue, Arc-en-ciel, Coucher de soleil, Comètes néon, Ciel étoilé, Feu de cheminée.
- Les effets sont enregistrés dans `Nullight.effects`, à côté de `Nullight.ini`. Le mode, la couleur fixe et l'effet choisi sont retenus au prochain démarrage.
- En mode éclairage, le profil de LED et les gains RGB restent appliqués (un blanc choisi reste blanc sur le mur) ; le contraste naturel, la compensation du blanc et la vibrance, propres à l'image d'écran, sont ignorés.

**Tests**
- Rendu des effets : couleur fixe, mouvement, sens inverse, niveaux de respiration, plage du scintillement, chaleur du feu, enregistrement et relecture des effets.
- Moteur : une couleur fixe rouge atteint toutes les LED ; un effet en cours bouge et suit une modification en direct.
- L'éditeur d'effets est ajouté au contrôle automatique des textes coupés.

### English

**Lighting without capture: fixed color and lighting effects**
- The dashboard **Mode** choice offers two new modes besides "Capture écran" (screen capture) and the test patterns: **Couleur fixe** (fixed color) and **Effet lumineux** (lighting effect). The strip then works as a regular light, without capturing the screen.
- **Fixed color**: the "Couleur…" button next to the mode opens the Windows color picker. The color applies at once if the strip already runs in this mode.
- **Lighting effect**: the "Effets…" button opens the effects editor.
  - Effect list: create, duplicate, rename, delete.
  - 7 types: solid color (or fixed gradient), breathing, rainbow, moving gradient, comets, twinkle, fire.
  - Settings: 1 to 4 colors, speed (10–500%), size (5–100%, its role depends on the type), reverse direction.
  - Animated preview of the LEDs around a screen, using the strip's real layout.
  - When the strip already runs in "Effet lumineux" mode, it follows edits live. "Utiliser cet effet" (use this effect) switches the strip to the chosen effect.
- Seven ready-made effects: warm white, blue breathing, rainbow, sunset, neon comets, starry sky, fireplace.
- Effects are saved in `Nullight.effects`, next to `Nullight.ini`. The mode, fixed color and chosen effect are restored on the next start.
- In lighting modes the LED profile and RGB gains still apply (a chosen white stays white on the wall); natural contrast, white compensation and vibrance, which only make sense for screen content, are skipped.

**Tests**
- Effect rendering: fixed color, motion, reverse direction, breathing levels, twinkle range, fire warmth, saving and loading effects.
- Engine: a fixed red reaches every LED; a running effect moves and follows a live edit.
- The effects editor is added to the automatic clipped-text check.

## 0.12.3 — 2026-11-06

### Français

**Tableau de bord réorganisé**
- « Suivi de la capture » passe dans une carte sur le côté, sous « Ton profil », avec une information par ligne : capture, bandes noires, sortie, plafond USB, images et LED par seconde, temps de capture, reconnexions.
- Le contraste et la moyenne, déjà visibles dans « Ton profil », ne sont plus répétés dans le suivi. Les messages de sortie sont raccourcis (« trames USB envoyées ») ; la précision « réception non confirmée » est dans l'info-bulle.
- « Aperçu des couleurs » occupe maintenant toute la hauteur jusqu'aux boutons : en forme d'écran, l'écran mesure environ 505 × 284 pixels au lieu de 341 × 192.

### English

**Reorganised dashboard**
- "Suivi de la capture" (capture status) moves to a side card below "Ton profil" (your profile), one fact per line: capture, black bars, output, USB ceiling, frames and LED updates per second, capture time, reconnections.
- Contrast and averaging, already shown in "Ton profil", are no longer repeated in the status. Output messages are shorter ("trames USB envoyées", USB frames sent); the "not confirmed by the receiver" note moved to the tooltip.
- "Aperçu des couleurs" (color preview) now uses the full height down to the buttons: in screen shape, the screen is about 505 × 284 pixels instead of 341 × 192.

## 0.12.2 — 2026-11-06

### Français

**Aperçu des couleurs plus grand**
- La vue « Forme d'écran » devient un seul grand écran, environ 1,7 fois plus large qu'en 0.12.1 : dedans, chaque zone à sa place avec la couleur capturée ; autour, les LED à leur position réelle avec la couleur estimée sur le mur, comme sur le vrai montage. Les pastilles des LED sont plus grosses et plus faciles à cliquer.
- La vue « En bande » a des bandes deux fois plus hautes.
- La carte « Suivi de la capture » est plus compacte : 3 lignes en petits caractères, à côté de son titre. La carte de l'aperçu gagne la place libérée.

**Cadre de zone sur l'écran**
- Le cadre affiché après un clic sur une LED s'enlève maintenant de plusieurs façons : nouveau clic sur la même LED, clic à côté des LED dans l'aperçu, touche Échap, « Arrêter et éteindre » ou fermeture de la fenêtre.
- La disparition automatique après 4 secondes est assurée par deux mécanismes indépendants (minuterie du cadre et fenêtre principale).

**Tests**
- Un cadre temporaire disparaît bien de lui-même, par chacun des deux mécanismes.

### English

**Larger color preview**
- The "Forme d'écran" (screen shape) view becomes a single large screen, about 1.7 times wider than in 0.12.1: inside, every zone at its place in the captured color; around it, the LEDs at their real position in the color estimated on the wall, like the real setup. LED dots are bigger and easier to click.
- The "En bande" (strip) view has bars twice as tall.
- The "Suivi de la capture" (capture status) card is more compact: 3 lines in a smaller font next to its title. The preview card takes the freed space.

**On-screen zone outline**
- The outline shown after clicking an LED can now be removed several ways: clicking the same LED again, clicking beside the LEDs in the preview, the Escape key, "Arrêter et éteindre" (stop and turn off) or closing the window.
- The automatic removal after 4 seconds is handled by two independent mechanisms (the outline's timer and the main window).

**Tests**
- A timed outline disappears on its own through each of the two mechanisms.

## 0.12.1 — 2026-11-06

### Français

**Aperçu en forme d'écran agrandi**
- Les deux écrans sont environ 1,7 fois plus grands : la vue utilise maintenant toute la carte « Aperçu des couleurs ».
- « Voir le lissage » est remonté à côté du choix de vue, et le bouton d'aide devient « ? ».
- Le nom de chaque écran est écrit en son centre. La LED cliquée est indiquée dans l'écran de droite (« LED 12 · haut ») et entourée de blanc, avec sa zone dans l'écran de gauche.
- La vue en bande est inchangée.

### English

**Larger screen-shaped preview**
- Both screens are about 1.7 times larger: the view now uses the whole "Aperçu des couleurs" card.
- "Voir le lissage" (show smoothing) moved next to the view choice, and the help button became "?".
- Each screen's name is written in its centre. The clicked LED is named inside the right screen ("LED 12 · haut") and outlined in white, together with its zone in the left screen.
- The strip view is unchanged.

## 0.12.0 — 2026-11-06

### Français

**Aperçu des couleurs en forme d'écran**
- Nouveau choix dans « Aperçu des couleurs » : **En bande** (toutes les LED à la suite, comme avant) ou **Forme d'écran**.
- En forme d'écran, deux petits écrans au format réel du moniteur capturé (16:9, 21:9, 4:3, portrait…) :
  - **Sur ton écran** : chaque zone dessinée à sa place, dans la couleur capturée, bandes noires déduites ;
  - **Après réglages (LED)** : une pastille par LED, à sa position physique autour de l'écran, dans la couleur estimée sur le mur.
- Un clic sur une zone ou une pastille désigne la LED et encadre sa zone sur le vrai écran pendant 4 secondes, comme en mode bande.
- Le choix est enregistré. « Voir le lissage » fonctionne dans les deux vues.

### English

**Screen-shaped color preview**
- New choice in "Aperçu des couleurs" (color preview): **En bande** (strip: all LEDs in a row, as before) or **Forme d'écran** (screen shape).
- In screen shape, two small screens with the captured monitor's real aspect ratio (16:9, 21:9, 4:3, portrait…):
  - **Sur ton écran** (on your screen): every zone drawn at its place in the captured color, black bars removed;
  - **Après réglages (LED)** (after settings): one dot per LED at its physical position around the screen, in the color estimated on the wall.
- Clicking a zone or a dot selects the LED and outlines its zone on the real screen for 4 seconds, as in strip view.
- The choice is saved. "Voir le lissage" (show smoothing) works in both views.

## 0.11.0 — 2026-11-05

### Français

**Détection des bandes noires sur les 4 côtés**
- Nouvelle case **Capture > Détecter les bandes noires (4 côtés)**. Les bandes en haut, en bas et sur les côtés (films 21:9, vidéos 4:3, jeux avec bandes) sont repérées en continu. Toutes les zones des LED, y compris les zones personnalisées, sont alors ramenées dans l'image : les LED ne lisent plus le noir des bandes.
- Mesure sur la carte graphique : 128 lignes par côté, du bord jusqu'à 30 % de l'écran, et pour chaque ligne le point le plus clair parmi 24. Fonctionne en SDR, en HDR et avec un écran tourné. Seules de fines lignes de 3 pixels sont copiées en plus : la copie partielle de l'écran est conservée.
- Garde-fous :
  - une bande doit être symétrique (haut = bas, gauche = droite) et rester stable 1,5 s avant d'être retirée ;
  - le retour au plein écran prend 0,3 s ;
  - une scène sombre, des sous-titres ou un logo dans une bande, ou une image asymétrique (ciel nocturne) conservent le recadrage en cours ;
  - les bordures de moins de 1 % sont ignorées.
- Le suivi de la capture affiche les bandes retirées, par exemple « Bandes noires : haut/bas 13 % ». Un clic sur une case de l'aperçu encadre la zone réellement lue, bandes comprises.
- Dans l'éditeur de disposition, une image avec bandes (capture de film) est recadrée de la même façon pour la prévisualisation.
- Option désactivée par défaut. Avec la détection, laisser les marges manuelles à 0 %.

**Tests**
- Mesure des bandes en 2,39:1 et en 4:3, scène sombre, sous-titres, retour au plein écran, délais d'application.
- Relevé GPU identique au calcul CPU (écran normal et tourné), et aucune LED ne lit une bande une fois l'image recadrée.
- Chaque point de mesure est bien copié, pour les 4 rotations.

### English

**Black bar detection on all four sides**
- New **Capture > Détecter les bandes noires (4 côtés)** (detect black bars, 4 sides) checkbox. Bars at the top, bottom and sides (21:9 films, 4:3 videos, games with bars) are tracked continuously. Every LED zone, custom zones included, is then mapped into the picture: the LEDs no longer read the black of the bars.
- Measured on the graphics card: 128 lines per side, from the edge to 30% of the screen, each keeping the brightest of 24 points. Works in SDR, HDR and with a rotated screen. Only thin 3-pixel lines are copied on top: the partial screen copy is kept.
- Safeguards:
  - a bar must be symmetric (top = bottom, left = right) and stay stable for 1.5 s before it is removed;
  - going back to full screen takes 0.3 s;
  - dark scenes, subtitles or a logo inside a bar, and asymmetric images (night sky) keep the current crop;
  - borders thinner than 1% are ignored.
- The capture status shows the removed bars, e.g. "Bandes noires : haut/bas 13 %". Clicking a preview cell outlines the zone actually read, bars included.
- In the layout editor, a picture with bars (film screenshot) is cropped the same way for the preview.
- Off by default. With detection on, keep manual margins at 0%.

**Tests**
- Bar measurement for 2.39:1 and 4:3, dark scene, subtitles, return to full screen, application delays.
- GPU probe identical to the CPU calculation (normal and rotated screen), and no LED reads a bar once the picture is cropped.
- Every probe point is copied, for all four rotations.

## 0.10.2 — 2026-10-28

### Français

**Interface sans scintillement**
- Les textes mis à jour en direct (suivi de la capture, FPS, état) ne clignotent plus. Un texte identique n'est plus réécrit, et un texte modifié passe par le dessin en mémoire tampon au lieu d'être effacé puis réécrit directement à l'écran.
- L'aperçu des couleurs, redessiné 10 fois par seconde, est composé en mémoire puis copié en une seule fois.
- Le fond animé est désactivé par défaut : il redessinait toute la fenêtre 8 fois par seconde. Il reste disponible dans Aide > « Animer le fond Nebula ».

**Textes ajustés à leurs cadres**
- Les chiffres du haut du tableau de bord ne sont plus coupés (le « g » de « images/s »).
- « Ton profil » tient en 8 lignes courtes et affiche aussi la vibrance, la couleur dominante, le type de LED et les gains RGB.
- « Suivi de la capture » affiche ses 4 lignes en entier. Les messages ont retrouvé leurs accents.
- Textes agrandis dans les fenêtres Profondeur de capture et Capture et performances.

**Tests**
- Nouveau contrôle automatique : chaque texte de chaque page (barre latérale ouverte et fermée) et des 4 fenêtres de réglage est mesuré avec sa police, avec les messages les plus longs possibles. Tout dépassement fait échouer le test.

### English

**Flicker-free interface**
- Live texts (capture status, FPS, state) no longer flicker. An unchanged text is not rewritten, and a changed one goes through buffered painting instead of being erased and redrawn directly on screen.
- The color preview, repainted 10 times per second, is composed off screen and copied in one step.
- The animated background is off by default: it repainted the whole window 8 times per second. It is still available under Aide (Help) > "Animer le fond Nebula".

**Texts fitted to their boxes**
- The large figures at the top of the dashboard are no longer clipped (the "g" of "images/s").
- "Ton profil" (your profile) fits in 8 short lines and now also shows vibrance, dominant color, LED type and RGB gains.
- "Suivi de la capture" (capture status) shows its 4 lines in full. Messages have their accents back.
- Larger text boxes in the capture depth and capture/performance windows.

**Tests**
- New automatic check: every text of every page (sidebar open and closed) and of the 4 settings windows is measured with its font, using the longest possible messages. Any overflow fails the test.

## 0.10.1 — 2026-10-28

### Français

**Correction**
- La vibrance ne bleuit et ne verdit plus les gris. Elle renforçait aussi les gris très légèrement teintés (ciel couvert, brouillard) : un gris à peine bleuté voyait sa couleur augmenter d'environ 55 % et devenait bleu sur le ruban. Elle s'applique maintenant à partir des couleurs pastel (chroma OKLab de 0,02 à 0,06 en transition). Les gris restent neutres, et un ciel de coucher de soleil est renforcé comme avant.

**Tests**
- Un gris de ciel couvert (sRGB 150, 155, 165) garde sa chroma à moins de 1 % près.

### English

**Fix**
- Vibrance no longer turns greys blue or green. It also boosted slightly tinted greys (overcast sky, fog): a barely bluish grey gained about 55% chroma and turned blue on the strip. It now starts at pastel colors (OKLab chroma 0.02 to 0.06 as a transition). Greys stay neutral, and a sunset sky is boosted as before.

**Tests**
- An overcast-sky grey (sRGB 150, 155, 165) keeps its chroma within 1%.

## 0.10.0 — 2026-10-28

### Français

**Prévisualiser le rendu des LED**
- **Ta propre image dans l'éditeur de disposition.** Le bouton « Image… » charge une capture de jeu ou une photo (PNG, JPEG, BMP, GIF, TIFF) comme fond. Chaque pastille de LED prend la couleur que la LED émettrait avec tous les réglages : profil de LED, vibrance, couleur dominante, luminosité, gamma. Le calcul reproduit celui de la carte graphique : même grille de points, même moyenne, mêmes poids. « Tester les LED », case « Repérer » décochée, envoie cette image au ruban comme en capture. « Afficher le fond écran » l'affiche en plein écran.
- **Zone de la LED sur le vrai écran.** Dans l'éditeur, « Zone sur l'écran » encadre directement sur le moniteur la partie de l'image que lit la LED sélectionnée, avec son numéro. Sur le tableau de bord, cliquer une case de l'aperçu affiche ce cadre pendant 4 secondes.
- **Pastilles LED à l'écran.** Une pastille par LED le long des bords du moniteur, dans la couleur émise : celle de l'image dans l'éditeur, celle du moment pendant la capture. Les pastilles s'activent dans « Suivi en jeu » ou par le menu de l'icône près de l'horloge.
- Le cadre et les pastilles laissent passer les clics et sont **exclus de la capture** : ils ne modifient jamais les LED. Sans cette exclusion (Windows antérieur à 10 version 2004), ils ne s'affichent pas.
- Les pastilles de l'éditeur sont remplies avec la couleur prévue de chaque LED. Le contour indique la sélection (orange), la LED 1 (rouge) et la LED 2 (vert).

**Tests**
- Lecture d'une image par Windows Imaging Component, pixel par pixel.
- Le calcul des couleurs à partir d'une image donne le même résultat que le test GPU.
- Les fenêtres du cadre et des pastilles sont bien exclues de la capture et laissent passer les clics.

### English

**Previewing the LED rendering**
- **Your own picture in the layout editor.** The "Image…" button loads a game screenshot or photo (PNG, JPEG, BMP, GIF, TIFF) as the background. Each LED marker takes the color its LED would emit with every setting: LED profile, vibrance, dominant color, brightness, gamma. The calculation mirrors the graphics card's: same sample grid, same averaging, same weights. "Tester les LED" (test LEDs), with "Repérer" (locate) unchecked, sends the picture to the strip exactly like the capture. "Afficher le fond écran" (show background on screen) displays it fullscreen.
- **LED zone on the real screen.** In the editor, "Zone sur l'écran" (zone on screen) outlines, directly on the monitor, the part of the image the selected LED reads, with its number. On the dashboard, clicking a preview cell shows that outline for 4 seconds.
- **LED dots on screen.** One dot per LED along the monitor edges, in the emitted color: the picture's in the editor, the live one during capture. Toggle it on the "Suivi en jeu" (in-game tracking) page or from the notification area menu.
- The outline and the dots are click-through and **excluded from capture**: they never change the LEDs. Without exclusion (Windows older than 10 version 2004) they are not shown.
- Editor markers are filled with each LED's predicted color. Their frame marks the selection (orange), LED 1 (red) and LED 2 (green).

**Tests**
- Picture loading through Windows Imaging Component, pixel by pixel.
- The picture-based color calculation matches the GPU test reference.
- The outline and dot windows are excluded from capture and click-through.

## 0.9.0 — 2026-10-28

### Français

**Fidélité des couleurs**
- **Conversion colorimétrique vers les LED.** Les LED adressables n'ont pas les couleurs de base d'un écran : leur blanc natif est très bleuté (x ≈ 0,24–0,29 ; y ≈ 0,21–0,27, contre 0,313 / 0,329 pour le blanc D65) et leur vert plus pur. Nullight convertit maintenant chaque couleur, en lumière linéaire, avec une matrice 3 × 3 calculée à partir des couleurs mesurées des puces. Le ruban émet ainsi la même teinte que l'écran, et le blanc de l'écran devient un blanc neutre sur le mur. Trois profils : WS2812B / SK6812 standard, blanc très bleuté (mesure au colorimètre d'un panneau WS2812B), blanc peu bleuté (fiche technique WS2812B). Réglage de force de 0 à 100 %.
- **Vibrance (OKLab).** Elle rend plus colorées les couleurs pâles, comme un ciel de coucher de soleil, sans changer leur teinte, contrairement à la saturation. Elle ne touche ni aux gris ni aux couleurs déjà vives. Si une couleur très claire ne peut pas gagner en couleur à pleine luminosité, elle est légèrement assombrie plutôt que blanchie.
- **Couleur dominante (GPU).** Dans chaque zone, les pixels colorés pèsent jusqu'à 9 fois plus que les gris : un néon au bord d'une route grise garde sa couleur.
- Bouton **Rendu fidèle recommandé** dans la calibration avancée.
- L'aperçu « Après réglages » montre la couleur que le ruban doit émettre, profil de LED compris.
- Les mires et repères de test ne sont jamais convertis.

**Réglages par défaut**
- Les nouveaux réglages sont actifs dès cette version, y compris avec une ancienne configuration : profil standard, correction 100 %, vibrance 40 %, couleur dominante 30 %. Mettre le type de LED sur « Désactivé » retrouve l'ancien rendu.
- Avec la conversion, la compensation du blanc devrait être réduite : 0 à 25 % au lieu de 100 %.

**Tests**
- Pour chaque profil, le blanc de l'écran donne exactement le blanc D65 sur les LED, et les couleurs mélangées gardent leur chromaticité. Les verts et bleus purs de l'écran, au bord du gamut des LED, restent à moins de 0,02 près.
- Vibrance : la teinte est conservée, les gris restent neutres, les néons changent à moins de 2 %, aucune valeur ne sort du gamut.
- Couleur dominante : comparaison GPU/CPU sur le moteur de rendu WARP.

### English

**Color fidelity**
- **Colorimetric LED conversion.** Addressable LEDs do not share a screen's primaries: their native white is very bluish (x ≈ 0.24–0.29, y ≈ 0.21–0.27 versus 0.313 / 0.329 for D65) and their green is purer. Nullight now converts every color in linear light with a 3 × 3 matrix built from the measured chromaticities of the dies, so the strip emits the screen's hue and screen white becomes neutral white on the wall. Three profiles: standard WS2812B / SK6812, very bluish white (colorimeter measurement of a WS2812B panel), slightly bluish white (WS2812B datasheet). Strength from 0 to 100%.
- **Vibrance (OKLab).** Makes muted colors such as a sunset sky more colorful without changing their hue, unlike saturation. Greys and already vivid colors are left alone. When a very bright color cannot gain chroma at full brightness, it is dimmed slightly instead of washed out.
- **Dominant color (GPU).** Inside each zone, colorful pixels weigh up to 9 times more than grey ones, so a neon sign next to a grey road keeps its color.
- **Rendu fidèle recommandé** (recommended faithful rendering) button in the advanced calibration.
- The "Après réglages" (after settings) preview shows the color the strip must emit, LED profile included.
- Test patterns and wiring markers are never converted.

**Defaults**
- The new settings are active from this version on, including with older settings files: standard profile, 100% correction, 40% vibrance, 30% dominant color. Setting the LED type to "Désactivé" (off) restores the previous rendering.
- With the conversion on, white compensation should be lowered: 0–25% instead of 100%.

**Tests**
- For each profile, screen white produces exact D65 white on the LEDs and mixed colors keep their chromaticity. Pure screen greens and blues, at the edge of the LED gamut, stay within 0.02.
- Vibrance: hue kept, greys stay neutral, neon colors change by less than 2%, no value leaves the gamut.
- Dominant color: GPU/CPU comparison on the WARP rasterizer.

## 0.8.1 — 2026-10-27

### Français

**Corrections du compteur de FPS**
- Le jeu n'apparaît plus et ne disparaît plus en continu. Windows livrait les événements d'images par paquets d'environ une seconde, alors que le calcul ne regardait que la dernière seconde écoulée : juste avant chaque paquet, il ne trouvait plus d'images et affichait « Aucun jeu détecté ». Les événements arrivent désormais toutes les 100 ms, et les FPS sont calculés sur la dernière seconde d'images reçues.
- Le jeu suivi reste le même tant qu'il affiche des images, même quand une autre fenêtre passe au premier plan (Nullight, lanceur, navigateur). À défaut, Nullight suit l'application qui affiche le plus d'images, sauf le compositeur de Windows.
- Les jeux **Vulkan et OpenGL** sont maintenant détectés grâce aux événements du pilote graphique (Microsoft-Windows-DxgKrnl), utilisés quand un jeu ne passe pas par DirectX. L'overlay indique alors « mesure pilote ».

**Projet**
- Les erreurs et avertissements du compilateur apparaissent dans les annotations GitHub Actions.
- Le test du capteur vérifie qu'aucune mesure ne décroche pendant un rendu continu et mesure aussi la voie pilote.

### English

**FPS counter fixes**
- The game no longer keeps appearing and disappearing. Windows delivered frame events in batches of about one second, while the calculation only looked at the last elapsed second: right before each batch it found no frames and showed "Aucun jeu détecté" (no game detected). Events now arrive every 100 ms, and FPS is computed over the last second of received frames.
- The tracked game stays selected while it keeps presenting frames, even when another window gets focus (Nullight, a launcher, a browser). Otherwise Nullight follows the application presenting the most frames, excluding the Windows compositor.
- **Vulkan and OpenGL** games are now detected through graphics driver events (Microsoft-Windows-DxgKrnl), used when a game does not go through DirectX. The overlay then shows "mesure pilote" (driver measurement).

**Project**
- Compiler errors and warnings show up as GitHub Actions annotations.
- The sensor test checks that readings never drop out during continuous rendering, and also measures the driver path.

## 0.8.0 — 2026-10-27

### Français

**Suivi en jeu (nouvelle page)**
- Capteur de FPS du jeu : FPS, « 1 % bas » et temps d'image de l'application au premier plan. Les mesures viennent des événements Present que Windows publie (ETW, même source que PresentMon). Rien n'est injecté dans le jeu. Fonctionne avec DirectX 9 à 12. Vulkan et OpenGL ne sont pas toujours détectés.
- La lecture ETW demande les droits administrateur : un bouton relance Nullight en administrateur, avec reprise automatique de l'Ambilight s'il tournait.
- Sans administrateur, Nullight affiche quand même les images réellement composées sur l'écran capturé et ses propres cadences de capture et de LED.
- Overlay en jeu : petit panneau toujours au premier plan, sur l'écran et dans le coin choisis. Il laisse passer les clics, ne prend jamais le focus et est **exclu de la capture** (`WDA_EXCLUDEFROMCAPTURE`) : les LED, captures d'écran et enregistrements ne le voient pas. Il est aussi placé hors des bandes lues par les LED, au cas où l'exclusion serait indisponible. Il s'adapte à toute taille et résolution d'écran.
- Les jeux en plein écran exclusif masquent toute fenêtre : utiliser le mode fenêtré sans bordure pour voir l'overlay.

**Fenêtre**
- Fermer la fenêtre réduit Nullight dans la zone de notification (option activée par défaut). Les LED continuent. Clic sur l'icône pour rouvrir. Clic droit pour démarrer, arrêter, activer l'overlay ou quitter.
- Une seule instance : relancer Nullight ramène la fenêtre existante au lieu d'ouvrir un second programme qui se disputerait le port USB.

**Tests**
- Nouveaux tests : statistiques d'images (FPS, 1 % bas), mesure ETW sur un vrai rendu Direct3D dans un autre processus, fenêtre d'overlay (affichage, clics traversants, exclusion de capture).

### English

**In-game tracking (new page)**
- Game FPS sensor: FPS, 1% low and frame time of the foreground application. Values come from the Present events Windows publishes (ETW, the same source PresentMon uses). Nothing is injected into the game. Works with DirectX 9 to 12. Vulkan and OpenGL are not always detected.
- Reading ETW requires administrator rights: a button restarts Nullight as administrator and resumes the Ambilight if it was running.
- Without administrator rights, Nullight still shows the frames actually composed on the captured screen and its own capture and LED rates.
- In-game overlay: a small always-on-top panel on the chosen screen and corner. It is click-through, never takes focus and is **excluded from capture** (`WDA_EXCLUDEFROMCAPTURE`): LEDs, screenshots and recordings do not see it. It is also placed outside the bands read by the LEDs in case exclusion is unavailable. It adapts to any screen size and resolution.
- Exclusive fullscreen games hide every window: use borderless windowed mode to see the overlay.

**Window**
- Closing the window minimizes Nullight to the notification area (enabled by default). LEDs keep running. Click the icon to reopen; right-click to start, stop, toggle the overlay or quit.
- Single instance: launching Nullight again brings back the running window instead of starting a second program fighting for the USB port.

**Tests**
- New tests: frame statistics (FPS, 1% low), ETW measurement of a real Direct3D renderer in another process, overlay window (display, click-through, capture exclusion).

## 0.7.0 — 2026-10-27

### Français

Version centrée sur l'impact en jeu et la régularité des LED.

**Performances**
- La capture ne copie plus l'écran entier à chaque image : seules les bandes lues par les zones sont copiées (environ 27 à 28 % de l'image avec les profondeurs par défaut, quels que soient la taille, la résolution ou le format de l'écran : 1080p, 1440p, 4K, ultra-large ou portrait). Une copie complète est conservée si les zones couvrent presque tout l'écran.
- La priorité GPU de Nullight est abaissée (`SetGPUThreadPriority(-5)`) : le travail du jeu passe en premier.
- Les boucles de capture et de sortie utilisent une minuterie haute résolution au lieu de la minuterie Windows par défaut (environ 15,6 ms). La cadence des LED devient régulière.
- La limitation d'énergie de Windows 11 (EcoQoS) est désactivée pour Nullight, qui n'est plus ralenti quand le jeu est au premier plan.
- Latence réduite : le résultat GPU est lu environ 4 ms après l'envoi, au lieu d'attendre le tour de capture suivant (jusqu'à 33 ms à 30 images/s).

**Corrections**
- Le fil de sortie USB/réseau passe bien en priorité basse. L'appel `SetThreadPriority` était absent par erreur.

**Projet**
- Numéro de version défini une seule fois dans `CMakeLists.txt` et utilisé par l'interface et le diagnostic.
- `build.ps1` détecte la version et reprend automatiquement les réglages de la dernière version compilée.
- Compilation et tests automatiques sous Windows avec GitHub Actions. Publier une release GitHub y attache le build Windows et reprend ce changelog dans ses notes.
- README et changelog en français et en anglais. L'ancien README devient `docs/GUIDE-UTILISATION.md`.
- Nouveaux tests du découpage des zones copiées (4 rotations, 4 résolutions).

### English

Release focused on in-game impact and LED smoothness.

**Performance**
- Capture no longer copies the whole screen for every frame: only the bands read by the zones are copied (about 27–28% of the frame with default depths, whatever the screen size, resolution or aspect ratio: 1080p, 1440p, 4K, ultrawide or portrait). A full copy is kept when the zones cover most of the screen.
- Nullight's GPU priority is lowered (`SetGPUThreadPriority(-5)`) so the game's GPU work runs first.
- Capture and output loops use a high-resolution waitable timer instead of the default Windows timer (about 15.6 ms). The LED rate is now regular.
- Windows 11 power throttling (EcoQoS) is disabled for Nullight, so it is no longer slowed down while a game has focus.
- Lower latency: the GPU result is read about 4 ms after submission instead of on the next capture tick (up to 33 ms at 30 fps).

**Fixes**
- The USB/network output thread now really runs at below-normal priority. The `SetThreadPriority` call was missing by mistake.

**Project**
- Version number defined once in `CMakeLists.txt` and used by the UI and the diagnostic report.
- `build.ps1` detects the version and reuses the settings of the latest previous build.
- Automatic Windows build and tests with GitHub Actions. Publishing a GitHub release attaches the Windows build and sets its notes from this changelog.
- README and changelog in French and English. The former README becomes `docs/GUIDE-UTILISATION.md`.
- New tests for the copied-region planner (4 rotations, 4 resolutions).

## 0.6.3 — 2026-10-26

### Français
Première version publiée sur GitHub. L'interface suspend ses animations et aperçus quand la fenêtre passe à l'arrière-plan. Les tampons graphiques sont réutilisés au lieu d'être recréés. Les versions 0.1.0 à 0.6.2 sont détaillées dans `docs/VALIDATION.md`.

### English
First version published on GitHub. The UI pauses its animations and previews when the window goes to the background. Graphics buffers are reused instead of recreated. Versions 0.1.0 to 0.6.2 are detailed (in French) in `docs/VALIDATION.md`.

## 0.1.0 – 0.6.2 — 2026-10-25 / 2026-10-26

### Français
- 0.6.2 : compensation des mélanges blancs.
- 0.6.1 : correction de l'affichage.
- 0.6.0 : interface Nebula.
- 0.5.x : comparaison des couleurs, placement libre des LED, libellés et aide.
- 0.4.0 : réglage visuel et fluidité.
- 0.3.0 : interface et aide.
- 0.2.x : calibration du ruban, moyenne visuelle, contraste naturel, profondeur de capture.
- 0.1.x : première version, capture DXGI et calcul GPU, sorties Adalight et DDP.

### English
- 0.6.2: white-mix compensation.
- 0.6.1: display fix.
- 0.6.0: Nebula interface.
- 0.5.x: color comparison, free LED placement, labels and help.
- 0.4.0: visual tuning and smoothness.
- 0.3.0: interface and help.
- 0.2.x: strip calibration, perceptual averaging, natural contrast, capture depth.
- 0.1.x: first version, DXGI capture and GPU reduction, Adalight and DDP outputs.
