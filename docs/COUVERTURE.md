# Couverture fonctionnelle et suite des essais

Les captures fournies servent de référence fonctionnelle. Elles montrent Hyperion 2.0.16, un contrôleur Adalight COM4 et 86 LED. Nullight 0.2.0 reste une version de développement ; une interface présentant un bouton ne constitue pas, à elle seule, une validation matérielle.

| Domaine | Présent dans Nullight 0.2.0 | Suite à construire / valider |
|---|---|---|
| Disposition | Nombres par côté, départ, sens, aperçu numéroté, départ à la souris, coordonnées par LED, profondeur par axe, import/export `.zones`, profil exact 86 LED | Assistant de comptage matériel, matrice, trous et LED ignorées avec interface dédiée |
| Couleurs | Moyenne lumineuse ou visuelle (0.2.3), RGB/GRB et autres permutations, gains RGB, gamma global et par canal, saturation, seuil noir, luminosité, contraste naturel interzones borné (0.2.2), mires | Couleur dominante, calibration par profils et plages de LED, correction complète blanc/cyan/magenta/jaune, mesure physique de la fidélité |
| Lissage | Exponentiel en lumière linéaire, durée réglable, désactivation à 0, cadence de sortie séparée | Autres interpolations, retard volontaire, dithering temporel |
| Capture | Un moniteur DXGI, calcul GPU, cadence séparée, précision bornée, rotation, marges du cadre automatique, reconnexion | Capture de fenêtre WGC, plusieurs captures simultanées, HDR réel validé, détection automatique des bandes noires |
| Contrôleurs | Adalight série et DDP réseau, messages d'erreur Windows, liste COM, extinction à l'arrêt | Autres protocoles, RGBW natif, tests sur chaque famille de matériel |
| Profils / fichiers | Paramètres INI, zones exportables/importables, sauvegarde précédente, profil personnel préparé sans modifier Hyperion | Profils nommés multiples, import générique de toute configuration Hyperion, instances simultanées |
| Contrôle / effets | Capture écran, couleurs fixes de diagnostic, mire mobile, repères physiques, mire écran | Couleur personnalisée, effets utilisateur, entrées audio/vidéo, priorités de sources |
| Services réseau | Envoi DDP uniquement | API locale, authentification, WebSocket, FlatBuffers, Protobuf, Boblight ; aucune compatibilité serveur annoncée |
| Système | Arrêt et demande d'extinction, reprise sur erreurs de capture/sortie, diagnostic exportable | Zone de notification, démarrage choisi par l'utilisateur, veille/verrouillage plus complet, événements programmés |
| Performance | Réduction des couleurs sur GPU, petites lectures non bloquantes, files bornées, cadence capture distincte, capture suspendue si sortie perdue | Temps GPU mesuré, percentiles, comparaison FPS/1 % bas avec Hyperion, essais longs |

## Cycle d'essai

1. D'abord valider la position des couleurs sur la mire écran avec le profil 86 LED, puis l'extinction.
2. Comparer jeu seul, Hyperion seul et Nullight seul, à fréquence de capture comparable (15 images/s pour la configuration Hyperion relevée).
3. Relever les temps d'image et les FPS moyens/1 % bas avec le même outil et la même scène. Tester ensuite 30 images/s et précision 64/256.
4. Fournir le diagnostic exporté, le résultat visuel et les actions qui déclenchent un problème. Corriger puis retester la version suivante.

Les compteurs et tests automatiques ne prouvent ni la couleur physique sur le mur ni une absence d'impact en jeu. La réception réelle du ruban et les performances en jeu sont les validations attendues de l'utilisateur.
