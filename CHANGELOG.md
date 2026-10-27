# Changelog

Chaque version est décrite en français puis en anglais.
Each version is described in French, then in English.

## 0.7.0 — 2026-10-27

### Français

Version centrée sur l'impact en jeu et la régularité des LED.

**Performances**
- La capture ne copie plus l'écran entier à chaque image : seules les bandes lues par les zones sont copiées (environ 28 % de l'image en 2560 × 1440 pour un cadre de 86 LED). Une copie complète est conservée si les zones couvrent presque tout l'écran.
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
- Capture no longer copies the whole screen for every frame: only the bands read by the zones are copied (about 28% of a 2560 × 1440 frame for an 86-LED border). A full copy is kept when the zones cover most of the screen.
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
