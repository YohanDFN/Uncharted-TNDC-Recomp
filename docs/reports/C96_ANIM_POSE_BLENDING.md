# C96 — Interpolation SRT / NLERP de poses `ANIM` (`u2_native_EvaluateAnimPoseBlended`) et sélection `BB_NATIVE_ANIM`

## Objectif
Ajouter l'évaluation interpolée entre deux poses `ANIM` (ou bind pose ↔ clip) avec interpolation linéaire de translation/échelle et NLERP quaternionique plus court chemin, ainsi que la sélection par variables d'environnement (`BB_NATIVE_ANIM`, `BB_NATIVE_ANIM_BLEND`) dans `temple_preview.h`.

## Modifications
- `src/u2_engine/ndlib/render/ngen/geometry_preview.h` & `geometry_preview.cpp` :
  - Factorisation de l'initialisation SRT dans `init_pose_srt_from_clip`.
  - Ajout de `u2_native_EvaluateAnimPoseBlended(jh, clip_a, clip_b, alpha, out_world)`.
- `src/u2_standalone/temple_preview.h` :
  - Prise en compte de `BB_NATIVE_ANIM` (défaut `"idle"`) et `BB_NATIVE_ANIM_BLEND` (`alpha` dans `[0, 1]`).
- `src/u2_engine/u2_engine_tests.cpp` :
  - Assertions fonctionnelles C96 vérifiant l'interpolation `bind -> idle` de `proto.pak` à `alpha = 0.0`, `0.5`, `1.0`.

## Validation
- `git diff --check` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` (`menu-temple`): exit `0`.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest 887 OK`, `EngineTest 831 DC + 985/985 OK`, `STOPPED_AFTER_TIMEOUT`.
