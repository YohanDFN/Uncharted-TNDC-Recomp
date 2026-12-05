# C92 — Normal Skinning (`u2_native_SkinMeshLBS`) & Static `ANIM` Channel Guard

## Objectif
Étendre le skinning CPU LBS à la transformation des normales (`u2_native_SkinMeshLBS`), généraliser le décodeur `0x0316`/`0x0318` aux masques de canaux indépendants (`channel_mask`), et rejeter explicitement les clips multi-frames/dynamiques (`frame_count != 1 || dynamic_off != 0`) afin de prévenir toute pose partielle incorrecte.

## Implémentation
- [`src/u2_engine/ndlib/render/ngen/geometry_preview.h`](../src/u2_engine/ndlib/render/ngen/geometry_preview.h) & [`.cpp`](../src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) :
  - `u2_native_SkinMeshLBS` : transforme `mesh.positions` et `mesh.normals` (rotation 3x3 pondérée + normalisation, `normal[3]` préservé). `u2_native_SkinPositionsLBS` délègue vers `u2_native_SkinMeshLBS`.
  - `u2_native_ReadAnimPreviewMulti` : séparation `t_joints`/`s_joints`/`r_joints` + `channel_mask` par joint, avec garde stricte `frame_count == 1 && dynamic_off == 0`.
- [`src/u2_engine/ndlib/io/package_manager.h`](../src/u2_engine/ndlib/io/package_manager.h) & [`.cpp`](../src/u2_engine/ndlib/io/package_manager.cpp) : ajout de `u2_cpp_PackageMgr_GetFirstNativeAnimPreview`.
- [`src/u2_standalone/temple_preview.h`](../src/u2_standalone/temple_preview.h) : utilise `u2_native_SkinMeshLBS` (positions + normales) et le fallback `proto` pour les acteurs sans `JOINT_HIERARCHY` interne.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : vérification des normales unitaires skinnées sur `yak.pak` (`idle`) et `costume-hero-flynn-heist.pak` (17 maillages, 20 368 sommets).

## Validation
- `git diff --check` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` : exit `0`, fermeture propre.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest` `887` OK, `EngineTest` `831` détours DC + `982/982` assertions OK, `STOPPED_AFTER_TIMEOUT`.

## Limites
- `proto.pak` possède `dynamic_off != 0` sur ses clips (y compris ceux à 1 frame), qui attendent le décodeur des canaux dynamiques (`0x041b`/`0x041c`).
