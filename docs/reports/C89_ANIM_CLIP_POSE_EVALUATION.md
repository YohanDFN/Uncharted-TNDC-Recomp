# C89 — `ANIM` (`0x41430104`) Header & Pose Channel Decoder (`yak.pak` `idle`)

## Objectif
Décoder les blobs `ANIM` (`0x41430104`) via les commandes statiques `0x0316` (tables d'indices joints + valeurs IEEE-754 `f16` Scale/Translation) et `0x0318` (quaternions 48-bit big-endian smallest-3 `15+15+15+3`), exposer `u2_cpp_PackageMgr_GetNativeAnimPreview` et évaluer la pose mondiale animée via `u2_native_EvaluateAnimPoseWorld`.

## Preuves & Format binaire (`0x41430104`)
- En-tête `0x41430104` :
  - `+0x04 u32 hierarchy_hash`, `+0x08 u32 blob_bytes`, `+0x0E u16 frame_count`, `+0x1C f32 fps`
  - `+0x30 u32 static_hdr`, `+0x36 u16 num_static`, `+0x38 u32 static_end`
- Commandes statiques à `static_hdr` :
  - `0x0316` (`param1`, `rel_off`) : table d'indices `u16` (`(entry >> 4) / 3` -> `joint_index`) suivie de `num_static * 3` `f16` Scale puis `num_static * 3` `f16` Translation.
  - `0x0318` (`param1`, `rel_off`) : table suivie de `num_static * 6` octets big-endian `(w0, w1, w2)` encodant les 3 plus petites composantes (`(w0 & ~1) - 0x8000`, `(w1 & ~1) - 0x8000`, `i16(w2) & ~7` aux échelles `1/(sqrt(2)*32768)` et `1/(sqrt(2)*65536)`) et `largest = w2 & 3`.

## Implémentation
- [`src/u2_engine/ndlib/render/ngen/geometry_preview.h`](../src/u2_engine/ndlib/render/ngen/geometry_preview.h) & [`.cpp`](../src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) : `U2NativeAnimClipPreview`, `u2_native_ReadAnimPreviewMulti`, `u2_native_EvaluateAnimPoseWorld` (partageant `compute_world_matrices_from_srt` avec `u2_native_ComputeJointWorldBindMatrices`).
- [`src/u2_engine/ndlib/io/package_manager.h`](../src/u2_engine/ndlib/io/package_manager.h) & [`.cpp`](../src/u2_engine/ndlib/io/package_manager.cpp) : décodage des entrées `ANIM` (plafonné à 32 par package) et `u2_cpp_PackageMgr_GetNativeAnimPreview`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : validation de `yak.pak` `idle` (22 joints, préservation rigide des longueurs d'os `< 2e-3`, déformation LBS non nulle `> 0.01f`) et tests négatifs.

## Validation
- `git diff --check` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` : exit `0`, fermeture propre.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest` `887` OK, `EngineTest` `831` détours DC + `981/981` assertions OK, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Les canaux dynamiques multi-frames (`0x060b`, `0x041b`, `0x041c` dans `proto.pak`) ne sont pas encore décodés ; seule la base statique `0x0316`/`0x0318` est lue.
