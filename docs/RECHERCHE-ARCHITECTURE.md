# Recherche et architecture — 25 octobre 2026

Évolution 0.2.0 : moteur conservé, cadence capture séparée de la cadence de sortie, éditeurs natifs de disposition/couleur/performances. Les zones personnalisées sont validées au chargement et envoyées au shader comme les zones automatiques ; le format de lecture GPU reste 16 octets par LED. Le profil personnel contient les 86 zones exactes lues dans Hyperion. Les fonctions supplémentaires présentes et celles à développer sont recensées dans `COUVERTURE.md`.

## Décision

**C++20 pour le moteur et l'application native Windows, HLSL pour le calcul des couleurs sur GPU, Direct3D 11 / DXGI Desktop Duplication pour la première capture.**

Ce choix est une décision d'ingénierie pour ce projet Windows, pas la preuve que C++ serait universellement plus rapide que Rust. Les deux permettent des moteurs compilés sans ramasse-miettes. Le point décisif est la quantité de données déplacées et la synchronisation CPU/GPU ; réécrire une boucle mal conçue dans un autre langage ne suffit pas.

Le périmètre initial est Windows 11, écran SDR, capture d'un moniteur sur l'adaptateur auquel il est connecté. La résolution et la disposition des LED sont configurables. Le profil fourni par l'utilisateur est RX 6750 XT / 1080p / 240 Hz / SDR, contrôleur USB probablement Adalight mais non identifié.

## Comparaison des approches

| Approche | Intérêt | Décision |
|---|---|---|
| C++ + Direct3D | Accès direct aux API et exemples Microsoft ; RAII pour les ressources COM ; outils déjà disponibles | Retenu |
| Rust + API Windows | Pas de GC, protection mémoire et concurrence ; performances natives possibles | Alternative sérieuse ; aucun gain automatique justifiant ici deux langages |
| C# + Direct3D | Très bon choix possible pour une interface ; le GPU peut faire le même calcul | Non retenu pour garder un seul environnement natif minimal ; pas de conclusion générale sur sa vitesse |
| Python / capture CPU complète | Pratique pour prototypes et analyse | Non retenu pour le chemin temps réel |
| Interface navigateur embarqué | Souplesse de présentation | Non retenue pour cette première version légère |

Sources : [Rust : performance et absence de GC](https://rust-lang.org/), [C++ Core Guidelines : performance et mesures](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#S-performance). Aucun classement de langages ne remplace un profilage du pipeline complet.

## Capture

Desktop Duplication fournit une surface en mémoire GPU et les métadonnées du bureau. L'application crée le périphérique sur l'adaptateur de l'écran choisi, essentiel sur une machine avec plusieurs GPU. Le backend utilise `DuplicateOutput1` si disponible, avec BGRA8 et FP16 comme formats acceptés. Il utilise sinon `DuplicateOutput`.

[Documentation générale](https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/desktop-dup-api), [architecture GPU et métadonnées](https://learn.microsoft.com/en-ie/windows-hardware/drivers/display/desktop-duplication-api), [DuplicateOutput1 : formats et adaptateur](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_5/nf-dxgi1_5-idxgioutput5-duplicateoutput1).

Windows.Graphics.Capture est le second backend envisagé : sélection de fenêtre, autre chemin de capture, HDR FP16 et gestion explicite du redimensionnement. Il n'est pas implémenté dans cette version. [Source Microsoft, notamment HDR et traitement hors du fil UI](https://learn.microsoft.com/en-us/windows/uwp/audio-video-camera/screen-capture).

La capture DXGI peut être interrompue par un changement de bureau, résolution ou mode plein écran. Le moteur réinitialise les objets de capture et conserve la dernière couleur valide pendant la reconnexion. Les contenus protégés et le bureau sécurisé restent soumis aux restrictions Windows ; aucune tentative de contournement.

## Pipeline effectif

```text
Fil capture, cadence réglable, priorité sous la normale
  écran sélectionné -> texture DXGI
  -> copie GPU vers texture lisible par le shader
  -> un groupe HLSL par LED, 64 threads / groupe
  -> grille de 64 / 256 / 1024 échantillons par zone
  -> moyenne en lumière linéaire
  -> anneau de 3 petits buffers de lecture
  -> lecture non bloquante du résultat le plus récent
  -> cible actuelle partagée (taille bornée)

Fil sortie indépendant
  dernière cible -> lissage exponentiel selon temps écoulé
  -> gains, seuil noir, sRGB, gamma, luminosité
  -> ordre RGB, sens, décalage
  -> simulation / Adalight / DDP

Fil interface
  configuration et état, actualisation deux fois par seconde
```

Pas de lecture CPU de l'image complète. Une copie complète de texture existe **sur le GPU** : ce n'est pas un pipeline « zéro copie ». Pour 188 LED, le résultat lu vaut 3008 octets par image (16 octets par LED), contre environ 8,29 Mo pour une image BGRA 1080p complète. Cela réduit le volume lu par le CPU ; cela ne garantit pas à lui seul un gain de FPS.

La lecture utilise `D3D11_MAP_FLAG_DO_NOT_WAIT`. Si le GPU n'a pas terminé, le fil continue sans attendre ; si les trois emplacements sont occupés, la nouvelle réduction est ignorée. Les numéros de série empêchent qu'un ancien résultat écrase une image plus récente. Une soumission du pilote reste nécessaire (`Flush`), sans attente explicite de fin GPU.

[Source Microsoft sur Map non bloquant](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_map_flag).

La capture et la sortie suivent deux horloges distinctes. Une cible unique remplace les files de trames ; les limites de sortie n'accumulent donc pas les images du jeu. En USB, le plafond prudent dépend du nombre d'octets et du débit 8N1. En cas d'erreur, un seul transfert est annulé et récolté avant de libérer ses ressources ; la liaison est recréée.

## Protocoles

Adalight est implémenté à partir du format documenté par son récepteur : `Ada`, nombre de LED moins un sur deux octets big endian, XOR avec `0x55`, puis RGB. [Source Adafruit](https://github.com/adafruit/Adalight/blob/master/Arduino/LEDstream/LEDstream.pde). Le code de ce projet n'est pas une copie du firmware.

DDP utilise UDP 4048, une charge RGB24 de type `0x0B`, des fragments de 1440 octets au plus, des offsets en octets, une séquence 1–15 par paquet et PUSH sur le dernier fragment. [Documentation WLED](https://kno.wled.ge/interfaces/ddp/), [définitions du récepteur WLED](https://github.com/wled/WLED/blob/main/wled00/src/dependencies/e131/ESPAsyncE131.h), [description du format DDP conservée par ddp-rs](https://docs.rs/crate/ddp-rs/1.3.0/source/DDPSPEC.md).

Le type de connexion USB ne permet pas d'identifier le protocole. Chaque nouveau contrôleur demande de documenter son protocole, de l'implémenter dans une sortie séparée et de le tester physiquement. Une prise en charge universelle ne peut pas être honnêtement annoncée.

## Qualité et coûts

- Zones normalisées : pas de dépendance à une résolution ou une diagonale en pouces ; densité configurable par côté.
- Rotation de surface DXGI prise en compte par le shader ; vérifiée sur textures synthétiques pour les quatre orientations.
- Moyenne après conversion sRGB vers linéaire ; référence CPU indépendante sur un motif coloré.
- Lissage temporel indépendant de la cadence ; gains RGB et gamma configurables.
- HDR FP16 expérimental : 1 scRGB = 80 nits, blanc configurable, limitation du pic conservant les rapports RGB. Pas de certification de fidélité HDR.
- Échantillonnage borné, pas d'analyse exhaustive de chaque pixel : davantage d'échantillons améliore la couverture mais consomme davantage de GPU. Les petits objets peuvent passer entre les points.
- Pas de promesse « zéro perte de FPS » : le jeu et le calcul ambilight partagent un GPU. Mesurer à charge réelle reste indispensable.

## Vers une couverture comparable à Hyperion

La [configuration Hyperion](https://docs.hyperion-project.org/user/Configuration.html) comprend déjà instances LED, captures variées, services réseau, effets, calibration, sauvegardes et contrôle distant. Une version avec une seule capture et deux sorties n'est pas son équivalent complet.

Priorités après les essais de cette base :

1. Identifier et valider le contrôleur USB de l'utilisateur ; corriger le protocole si nécessaire ; mesurer stabilité et impact sur les temps d'image.
2. Assistant de disposition visuelle, profils exportables/importables, ports COM listés, icône de zone de notification, démarrage choisi par l'utilisateur et extinction explicite.
3. Mesures GPU horodatées et percentiles, diagnostics temporels, réglage automatique de cadence selon le budget mesuré.
4. Windows.Graphics.Capture, profils par écran/jeu, gestion du multi-écran simultané et de la veille plus complète.
5. Détection stable des bandes noires, calibration guidée, HDR/gamut validé et éventuellement LUT mesurée.
6. Pilotes de sortie supplémentaires selon les contrôleurs prioritaires : Art-Net/sACN, TPM2, UDP brut documenté, RGBW et périphériques propriétaires.
7. Instances multiples, API locale avec accès contrôlé, effets et entrées audio/vidéo selon le besoin.

Ces éléments sont une feuille de route, pas des fonctions présentes dans l'exécutable 0.1.
