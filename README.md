# Nullight

**Français** · [English](#english)

Nullight est un logiciel Ambilight pour Windows : il capture l'image de l'écran et pilote un ruban de LED placé derrière le moniteur. Il est conçu pour le jeu, avec un objectif principal : **ne pas provoquer de saccades** pendant que le jeu tourne.

> Version de test. Le moteur est fonctionnel, mais Nullight ne couvre pas encore toutes les fonctions d'Hyperion.

## Fonctionnement

- **Capture** : DXGI Desktop Duplication (Direct3D 11), sans GDI ni navigateur intégré.
- **Calcul des couleurs sur le GPU** : un compute shader HLSL calcule la couleur de chaque zone. Seuls quelques kilo-octets reviennent vers le processeur.
- **Copie partielle** : seules les bandes de l'écran lues par les zones sont copiées (environ 25 à 30 % de l'image pour un cadre classique). Le calcul part de la résolution réelle de l'écran capturé : il s'adapte à toute taille, résolution, orientation et format.
- **Sans attente du GPU** : trois tampons tournants, lecture non bloquante et priorité GPU abaissée. Quand le jeu occupe la carte graphique, c'est une image LED qui est sautée, jamais une image du jeu.
- **Cadence précise** : minuterie haute résolution et désactivation de la limitation d'énergie de Windows 11 (EcoQoS) pour un rythme LED régulier.
- **Sorties** : USB Adalight (Arduino, ESP32…) et DDP en UDP (WLED).
- **Fidélité des couleurs** : conversion colorimétrique vers les couleurs réelles des LED (blanc D65 sur le mur), vibrance OKLab qui ravive les couleurs pâles sans changer leur teinte, couleur dominante par zone.
- **Couleurs** : moyenne en lumière linéaire ou visuelle, gamma par canal, gains RGB, saturation, contraste naturel, compensation du blanc, lissage temporel, HDR expérimental.
- **Disposition** : nombre de LED par côté, décalage, sens, zones et positions libres, mires de calibration.
- **Suivi en jeu** : FPS du jeu (DirectX, Vulkan, OpenGL), 1 % bas et temps d'image (ETW, comme PresentMon), affichés dans le logiciel et dans un overlay invisible pour les LED et les captures d'écran.
- **Bandes noires** : détection continue en haut, en bas et sur les côtés (films 21:9, vidéos 4:3), les LED lisent seulement l'image.
- **Aperçu en forme d'écran** : zones capturées et LED autour de l'écran, au format réel du moniteur, en plus de la vue en bande.
- **Prévisualisation** : ta propre image dans l'éditeur avec la couleur prévue de chaque LED, zone lue par une LED encadrée sur l'écran, pastilles LED le long des bords (invisibles pour la capture).
- **Éclairage sans capture** : couleur fixe, effets prêts à régler (respiration, arc-en-ciel, dégradé, comètes, scintillement, feu) ou créations libres peintes LED par LED, en plusieurs étapes avec fondus et rotation.
- **Zone de notification** : fermer la fenêtre garde Nullight actif près de l'horloge.

## Prérequis

- Windows 10 ou 11 (64 bits), carte graphique compatible Direct3D 11.
- Un contrôleur LED compatible **Adalight** (USB) ou **WLED/DDP** (réseau).
- Fermer Hyperion ou tout autre logiciel qui utilise le même port USB.
- Optionnel : droits administrateur pour lire les FPS du jeu.

## Démarrage rapide

1. Télécharger la dernière version dans l'onglet **Releases**, puis extraire le zip.
2. Lancer `Nullight.exe` (aucune installation).
3. Renseigner le nombre de LED de chaque côté, le port COM et le débit de votre firmware.
4. Vérifier l'ordre des couleurs et le sens du ruban avec les mires, puis **Appliquer et démarrer**.

Le guide complet (en français) est dans [docs/GUIDE-UTILISATION.md](docs/GUIDE-UTILISATION.md), et les réglages couleur dans [docs/GUIDE-REGLAGES.md](docs/GUIDE-REGLAGES.md).

## Compiler

Prérequis : CMake 3.24+, Visual Studio 2022 ou plus récent avec les outils C++ et le SDK Windows. Aucune dépendance externe.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

`build.ps1` fait la même chose et prépare un dossier `dist/Nullight-<version>`. Chaque push est aussi compilé et testé par GitHub Actions.

## Documentation

| Fichier | Contenu |
|---|---|
| [CHANGELOG.md](CHANGELOG.md) | Nouveautés de chaque version |
| [docs/GUIDE-UTILISATION.md](docs/GUIDE-UTILISATION.md) | Mise en route, diagnostics, essais en jeu (FR) |
| [docs/GUIDE-REGLAGES.md](docs/GUIDE-REGLAGES.md) | Réglages couleur et disposition (FR) |
| [docs/RECHERCHE-ARCHITECTURE.md](docs/RECHERCHE-ARCHITECTURE.md) | Choix techniques (FR) |
| [docs/VALIDATION.md](docs/VALIDATION.md) | Résultats de tests par version (FR) |

---

<a id="english"></a>

# Nullight (English)

[Français](#nullight) · **English**

Nullight is an Ambilight application for Windows: it captures the screen image and drives an LED strip mounted behind the monitor. It is built for gaming, with one main goal: **no stutter** while a game is running.

> Test release. The engine works, but Nullight does not yet cover every Hyperion feature.

## How it works

- **Capture**: DXGI Desktop Duplication (Direct3D 11), no GDI and no embedded browser.
- **GPU color reduction**: an HLSL compute shader computes each zone's color. Only a few kilobytes travel back to the CPU.
- **Partial copy**: only the screen bands read by the zones are copied (about 25–30% of the frame for a regular border layout). The plan is computed from the captured screen's actual resolution, so it adapts to any size, resolution, orientation and aspect ratio.
- **Never waits for the GPU**: three rotating buffers, non-blocking readback and a lowered GPU priority. When the game keeps the graphics card busy, an LED frame is skipped, never a game frame.
- **Precise pacing**: high-resolution waitable timer, and Windows 11 power throttling (EcoQoS) is turned off for a steady LED rate.
- **Outputs**: USB Adalight (Arduino, ESP32…) and DDP over UDP (WLED).
- **Color fidelity**: colorimetric conversion to the LEDs' real primaries (D65 white on the wall), OKLab vibrance that revives muted colors without shifting their hue, per-zone dominant color.
- **Colors**: linear-light or perceptual averaging, per-channel gamma, RGB gains, saturation, natural contrast, white compensation, temporal smoothing, experimental HDR.
- **Layout**: LEDs per side, offset, direction, free zones and positions, calibration patterns.
- **In-game tracking**: game FPS (DirectX, Vulkan, OpenGL), 1% low and frame time (ETW, like PresentMon), shown in the app and in an overlay that LEDs and screenshots never see.
- **Black bars**: continuous detection at the top, bottom and sides (21:9 films, 4:3 videos); the LEDs read the picture only.
- **Screen-shaped preview**: captured zones and LEDs around the screen, with the monitor's real aspect ratio, besides the strip view.
- **Preview**: your own picture in the editor with each LED's predicted color, the zone an LED reads outlined on screen, LED dots along the edges (invisible to capture).
- **Lighting without capture**: fixed color, ready-to-tune effects (breathing, rainbow, gradient, comets, twinkle, fire) or free creations painted LED by LED, in several scenes with fades and rotation.
- **Notification area**: closing the window keeps Nullight running next to the clock.

## Requirements

- Windows 10 or 11 (64-bit), Direct3D 11 graphics card.
- An LED controller running **Adalight** (USB) or **WLED/DDP** (network).
- Close Hyperion or any other software using the same USB port.
- Optional: administrator rights to read game FPS.

## Quick start

1. Download the latest version from the **Releases** tab and extract the zip.
2. Run `Nullight.exe` (no installation).
3. Enter the number of LEDs on each side, the COM port and your firmware's baud rate.
4. Check color order and strip direction with the test patterns, then click **Appliquer et démarrer** (Apply and start).

The user interface and the detailed guides are currently in French only.

## Building

Requirements: CMake 3.24+, Visual Studio 2022 or newer with C++ tools and the Windows SDK. No third-party dependencies.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

`build.ps1` does the same and prepares a `dist/Nullight-<version>` folder. Every push is also built and tested by GitHub Actions.

## Documentation

See [CHANGELOG.md](CHANGELOG.md) for release notes (French and English). The guides in `docs/` are in French.
