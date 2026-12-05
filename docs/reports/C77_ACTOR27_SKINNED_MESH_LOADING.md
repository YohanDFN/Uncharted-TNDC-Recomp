# C77 — Résolution `actor27/ps4/` et décodage de `costume-hero-flynn-heist.pak`

## Objectif
Permettre à `PackageMgr` (`u2_cpp_PackageMgr_RequestPackage` / `u2_cpp_PackageMgr_GetNativeGeometryPreview`) de résoudre et reloger les `.pak` personnages multi-pages de `actor27/ps4/*.pak`, comme `costume-hero-flynn-heist.pak` (3 pages, 17 skinned meshes en bind-pose).

## Changements
- `src/u2_engine/ndlib/io/package_manager.cpp` :
  - `resolve_package_file()` bascule sur `/app0/u2data/build/main/actor27/ps4/<name>.pak` lorsque le `.pak` n'est pas présent dans `pak22/ps4/`.
- `src/u2_engine/u2_engine_tests.cpp` :
  - Vérification du chargement, de la relocalisation 3 pages et du décodage des 17 meshes (`GEOMETRY_1` + `TEXTURE_TABLE`) de `costume-hero-flynn-heist.pak`.

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
- `scratch/run_native_test.ps1 6` : sortie `0`, `EngineTest` `923/923` assertions passées (inclut `costume-hero-flynn-heist.pak` : 3 pages, 17 meshes).
- `scratch/run_test.ps1 18` : `SelfTest` `886`, `EngineTest` `903/903`, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Les skinned meshes sont décodés en bind-pose (`stream[0]` `0x060c0000`) sans évaluation des poids d'os ni de la hiérarchie de squelette / animation.
