# C73 — Porte initiale `0x167d4e25` (`0x32038`) de `ss-museum.bin`

## Hypothèse
L'état initial `0x167d4e25` de la racine `0xc3430824` dans `dc1/ps4/ss-museum.bin` (action `0x32038`) peut être décodé et exécuté en natif de bout en bout jusqu'à `0x3ed2be7a` puis `waiting` (`0xb2bef232`) et `waiting/main`, en modélisant explicitement la présence de la zone `museum-courtyard-1` et des entités `player` et `flynn` dans `U2NativeDcMuseumTaskScene`.

## Preuves `ss-museum.bin` et ELF
- `dc1/ps4/ss-museum.bin` (racine `0xc3430824` à `0x1f88`, état `0x167d4e25` à `0x60a0`, action `0x32038` : `bc=0x5bcc0`, `pool=0x5bd18`, 20 instructions) :
  - `0x4553458f` (`DcLevelsFullySpawnedP`, `0x009FE5E0`) avec `0x9eb59025` (`museum-courtyard-1`).
  - `0xa93d2926` (`DcObjectSpawnedP`, `0x00A12780`) avec `0xcde4b742` (`player`) puis `0xc85d3d2f` (`flynn`).
  - `0xc2c05f3a` (`go`) vers `0x3ed2be7a`.

## Implémentation
- `src/u2_engine/ndlib/script/dc_script_loader.h` / `.cpp` :
  - Extraction de `find_state_action_code` partagé entre `find_state_wait` et `u2_native_ParseDcMuseumInitialGate`.
  - Ajout de `U2NativeDcMuseumInitialGate`, `u2_native_ParseDcMuseumInitialGate`, `u2_native_LoadDcMuseumInitialGate`, `u2_native_InitDcMuseumTaskSceneFromStart` (état initial `0x167d4e25`, `spawned_zones` et `spawned_objects` vides au départ) et `u2_native_StepDcMuseumInitialGate` (`0x167d4e25 -> 0x3ed2be7a` uniquement si zone, `player` et `flynn` sont présents).

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
- `scratch/run_native_test.ps1 6` : sortie `0`, `EngineTest` `920/920` assertions passées (inclut lecture réelle de `0x32038` dans `ss-museum.bin`, blocage tant que `flynn` manque, puis chaîne complète `0x167d4e25 -> 0x3ed2be7a -> 0xb2bef232 -> waiting/main`).
- `scratch/run_test.ps1 18` : `SelfTest` `886`, `EngineTest` `900/900`, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Les vecteurs `spawned_zones` / `spawned_objects` restent alimentés par la scène/tests et ne sont pas encore reliés au `PackageMgr` / `ObjectMgr` temps réel du viewer Vulkan.
