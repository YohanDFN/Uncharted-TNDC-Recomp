# C97 — Rendu posé et assertions de Nathan Drake (`costume-hero-heist.pak`)

## Objectif
Valider le décodage `MeshDesc + 0x60` (`global_skin_indices` + `skin_weights`), le skinning LBS CPU et le rendu Vulkan posé en `ANIM 'idle'` (`proto.pak`) de `costume-hero-heist.pak`.

## Modifications
- `src/u2_engine/u2_engine_tests.cpp` :
  - Assertion fonctionnelle C97 vérifiant `costume-hero-heist.pak` (`16` sous-maillages, `19 893` sommets, `global_skin_indices` et `u2_native_SkinMeshLBS` valides).

## Validation
- Capture Vulkan réelle : `docs/preuves_avancement/2026-11-21/c97-drake-posed.png` (`16/16` sous-maillages skinnés, `19 893` sommets, `28 055` triangles, `6` textures).
- `git diff --check`, `scratch/build_msys2.ps1`, `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 18` (`SelfTest 887 OK`, `EngineTest 831 DC + 986/986 OK`).

## Limite
La tête de Nathan Drake réside dans un `.pak` séparé.
