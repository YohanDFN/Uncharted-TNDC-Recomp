# C76 — Couplage de `museum-courtyard-1` à `U2NativeDcMuseumTaskScene`

## Objectif
Relier le chargement du niveau `museum-courtyard-1` dans `src/u2_standalone/engine_context.h` (au démarrage ou depuis `PAGE_CHAPTERS`) à l'instance `U2NativeDcMuseumTaskScene` complète (`C70`–`C73`), en remplaçant l'ancien `scene_replay` isolé.

## Changements
- `src/u2_standalone/engine_context.h` :
  - `init_museum_scene_if_needed()` initialise `U2NativeDcMuseumTaskScene` via `u2_native_InitDcMuseumTaskSceneFromStart` (`tasks.bin` + `ss-museum.bin`) dès que `active_level == "museum-courtyard-1"`, et enregistre `0x9eb59025` dans `spawned_zones` (niveau réellement chargé dans `m_temple_preview`).
  - Sans `BB_NATIVE_DC_REPLAY=museum-wait`, la porte initiale `0x167d4e25` reste fidèlement en attente de `player`/`flynn` (`spawned_objects` vide).
  - En mode `BB_NATIVE_DC_REPLAY=museum-wait`, le harnais injecte `player` (`0xcde4b742`) et `flynn` (`0xc85d3d2f`), exécute `0x167d4e25 -> 0x3ed2be7a -> waiting/main` via `u2_native_StepDcMuseumInitialGate` + `u2_native_RunDcMuseumTaskTrigger`, et reprend `waiting_main` dans la boucle temps réel jusqu'à complétion.
  - Le retour à `menu-temple` (`F3`/`Backspace`) réinitialise proprement `museum_scene`.

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
- `scratch/run_native_test.ps1 6` : sortie `0`, `EngineTest` `922/922` assertions passées.
- `BB_NATIVE_LEVEL=museum-courtyard-1` + `BB_NATIVE_DC_REPLAY=museum-wait` + `scratch/run_native_test.ps1 3` : `museum-courtyard-1` (565 meshes, 247 093 triangles, 985 sondes SH, 19 992 mipmaps Vulkan), `[U2 Native DC Museum] initialized state=0x167d4e25 zone=0x9eb59025 prereqs=1`, `[U2 Native DC Replay] museum 0x167d4e25 -> 0x3ed2be7a -> waiting/main suspended at tick=0`, reprise `[U2 Native DC Replay] resumed at tick=157 result=1` et sortie `0`.
- `scratch/run_test.ps1 18` : `SelfTest` `886`, `EngineTest` `902/902`, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Le viewer `museum-courtyard-1` ne spawnant pas encore d'entités dynamiques `player`/`flynn`, `spawned_objects` reste vide hors mode `BB_NATIVE_DC_REPLAY=museum-wait`.
