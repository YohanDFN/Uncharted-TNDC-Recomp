# C74 — Transition Menu → Niveau (`con-1-start`) en natif

## Objectif
Relier les actions de lancement de campagne du menu titre natif (`Continuer / Jouer`, `Nouvelle partie`, `Commencer chapitre`) au chargement réel d'un `.pak` de niveau (`con-1-start`) et à la bascule de la scène Vulkan dans `uncharted2-native.exe`.

## Changements
- `src/u2_engine/ndlib/render/ngen/menu_preview.h` / `.cpp` :
  - Ajout de `target_level` à `U2NativeMenuTransitionResult`.
  - Les contrôles `0xB861A261` (`Nouvelle partie`), `0x161522F1` (`Continuer / Jouer`) et `0x131BA09B` (`Commencer chapitre`) renseignent `target_level = "con-1-start"` tout en conservant leurs `U2NativeMenuActionKind` (`DeferredNewGame` / `DeferredContinueOrPlay`) ; `0xF7A5B490` (`Charger une partie`) reste sans `target_level`.
- `src/u2_standalone/title_preview.h` :
  - `click_at(...)` retourne désormais `U2NativeMenuTransitionResult` afin que le clic souris propage `target_level` comme le clavier et la manette.
- `src/u2_standalone/engine_context.h` :
  - `handle_menu_transition(...)` (clavier, manette, souris) et le preset `BB_NATIVE_CAPTURE_PAGE=PLAY` basculent `m_temple_preview.load(m_renderer, res.target_level.c_str())` et masquent l'overlay titre (`m_title_visible = false`) en cas de succès.

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
- `scratch/run_native_test.ps1 6` : sortie `0`, `EngineTest` `920/920` assertions passées (inclut `target_level == "con-1-start"` sur `0x131BA09B`, `0xB861A261`, `0x161522F1` et vide sur `0xF7A5B490`).
- `BB_NATIVE_CAPTURE_PAGE=PLAY` + `scratch/run_native_test.ps1 4` : `menu-temple` (33 meshes) bascule proprement vers `con-1-start` (75 meshes, 102 939 triangles, 1 029 sondes SH, 1 867 mipmaps Vulkan), `[native-title] level-transition -> package=con-1-start status=loaded`, rendu temps réel ~2,7 ms/frame et fermeture propre (code `0`).
- `scratch/run_test.ps1 18` : `SelfTest` `886`, `EngineTest` `900/900`, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Les trois actions ciblent `con-1-start` par défaut (pas encore de sélection dynamique par chapitre ni de lecture de sauvegarde `/savedata0` pour `Charger une partie`).
