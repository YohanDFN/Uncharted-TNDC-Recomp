# C75 — Sélection multi-niveaux par chapitre et retour au menu

## Objectif
Permettre de choisir entre plusieurs niveaux déjà validés en natif depuis `PAGE_CHAPTERS` et de revenir proprement au menu titre (`menu-temple`) depuis un niveau chargé.

## Changements
- `src/u2_engine/ndlib/render/ngen/menu_preview.cpp` :
  - `combo_choices` expose les 5 niveaux validés (`con-1-start`, `con-2-mid`, `museum-courtyard-1`, `gompa-entrance`, `dig-01-approach`) sur le combo de sélection de chapitre de `PAGE_CHAPTERS` (`0xBE2C8B4B`, hors `MENU_DIFFICULTY`).
  - `press_select()` sur `0x131BA09B` (`Commencer chapitre`) lit l'index courant du combo chapitre et renseigne `result.target_level`.
- `src/u2_standalone/engine_context.h` :
  - Suivi de `active_level` dans `run_loop`.
  - Retour propre vers `menu-temple` via `F3` (ou `Backspace` lorsque l'overlay titre est masqué dans un niveau), avec réinitialisation du menu racine et réactivation de l'overlay titre.

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
- `scratch/run_native_test.ps1 6` : sortie `0`, `EngineTest` `922/922` assertions passées (inclut sélection `con-2-mid` et `museum-courtyard-1` via `PAGE_CHAPTERS`).
- `scratch/run_test.ps1 18` : `SelfTest` `886`, `EngineTest` `902/902`, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Les 5 chapitres exposés correspondent aux `.pak` déjà audités en natif ; la liste complète des chapitres du jeu et le chargement `/savedata0` (`0xF7A5B490`) restent à brancher.
