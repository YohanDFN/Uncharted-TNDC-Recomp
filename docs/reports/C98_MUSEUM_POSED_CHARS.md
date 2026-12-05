# C98 — Skinning des personnages `start_chars` dans `museum-courtyard-1`

## Objectif
Appliquer le skinning CPU LBS (`u2_native_SkinMeshLBS` + `proto.pak` `ANIM 'idle'`) aux personnages `start_chars` (Nathan Drake et Harry Flynn) avant leur placement monde (`u2_native_PlaceActorGeometry`) dans `u2_native_LoadLevelStartCharacters`.

## Modifications
- `src/u2_engine/ndlib/io/package_manager.cpp` (`u2_native_LoadLevelStartCharacters`) :
  - Chargement de `proto.pak`, évaluation de `ANIM 'idle'` avec garde `skin_mats[201..] = I`, et skinning des `char_meshes` avant `u2_native_PlaceActorGeometry`.
  - Journalisation `[U2 Native Characters] ... skinned=33`.
- `src/u2_engine/u2_engine_tests.cpp` :
  - Assertion C78/C98 vérifiant `museum_chars.placements.size() == 2` et `museum_chars.meshes.size() == 33`.

## Validation
- Capture `museum-courtyard-1` (`docs/preuves_avancement/2026-11-21/c98-museum-posed-chars.png`, `spawned=2`, `meshes=33`, `skinned=33`, `textures=149`).
- `git diff --check`, `scratch/build_msys2.ps1`, `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 18` (`SelfTest 887 OK`, `EngineTest 831 DC + 986/986 OK`).

## Limite
La caméra de départ `|_cam_start_1` de `museum-courtyard-1` regarde vers la cour ; les spawners `start_chars` sont placés dans la scène mais hors du champ initial de cette caméra.
