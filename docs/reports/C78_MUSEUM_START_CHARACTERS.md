# C78 — Instanciation de Drake et Flynn dans `museum-courtyard-1`

## Objectif
Décoder les spawners de départ (`continue-player-*-start-1` et `continue-flynn-*-start-1`) dans `<package>-ingame10.pak`, placer les modèles `costume-hero-heist` (Drake) et `costume-hero-flynn-heist` (Flynn) dans la scène Vulkan, et alimenter authentiquement `spawned_objects` dans `U2NativeDcMuseumTaskScene`.

## Changements
- `src/u2_engine/ndlib/io/package_manager.h` / `.cpp` :
  - Ajout de `u2_native_LoadLevelStartCharacters(package_name, out)` qui lit `SPAWNER_GROUP` et `LEVEL_OFFSET_1` dans `<package>-ingame10.pak`, repère `continue-player-*-start-1` et `continue-flynn-*-start-1`, charge les `.pak` 3 pages `costume-hero-heist` et `costume-hero-flynn-heist` depuis `actor27/ps4/`, puis applique `u2_native_PlaceActorGeometry`.
- `src/u2_standalone/temple_preview.h` :
  - Intégration de `u2_native_LoadLevelStartCharacters` pour les niveaux hors `menu-temple`, et exposition de `spawned_player()` / `spawned_flynn()`.
- `src/u2_standalone/engine_context.h` :
  - `init_museum_scene_if_needed()` alimente `scene->spawned_objects` à partir de `m_temple_preview.spawned_player()` (`0xcde4b742`) et `m_temple_preview.spawned_flynn()` (`0xc85d3d2f`), déclenchant naturellement `0x167d4e25 -> 0x3ed2be7a`.
- `src/u2_engine/u2_engine_tests.cpp` :
  - Validation de `u2_native_LoadLevelStartCharacters("museum-courtyard-1", &museum_chars)` (2 placements, 33 meshes, 149 textures).

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
- `scratch/run_native_test.ps1 6` : sortie `0`, `EngineTest` `924/924` assertions passées.
- `BB_NATIVE_LEVEL=museum-courtyard-1` + `BB_NATIVE_DC_REPLAY=museum-wait` + `scratch/run_native_test.ps1 3` : `598` meshes Vulkan (565 décor/props + 33 Drake/Flynn), `303 648` triangles, `[U2 Native DC Museum] initialized state=0x3ed2be7a zone=0x9eb59025 player=1 flynn=1 prereqs=1`, reprise `waiting/main` à `tick=154 result=1`, sortie `0`.
- `scratch/run_test.ps1 18` : `SelfTest` `886`, `EngineTest` `904/904`, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Drake et Flynn sont rendus en bind-pose aux coordonnées de départ `continue-*-courtyard-1-start-1` (sans animation squelettique ni contrôle joueur temps réel).
