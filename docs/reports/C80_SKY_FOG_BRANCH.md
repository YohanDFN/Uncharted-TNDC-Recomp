# C80 — Branche ciel `d >= 1.0` du shader `0x84adaaea`

## Objectif
Implémenter la branche fond/ciel (`d >= 1.0`) du shader PS4 `0x84adaaea` (`docs/C36_FOG_TONEMAP_TRACE.md`) dans le pipeline Vulkan natif pour remplacer le fond noir des zones ouvertes (`con-1-start`, `museum-courtyard-1`).

## Changements
- `src/u2_standalone/vulkan_temple_renderer.cpp` :
  - Ajout de `has_sky = !lights.probes.empty()` sur `VulkanTempleSession::Impl` (actif sur les niveaux éclairés par `LIGHT_TABLE_1`, désactivé sur les tests synthétiques sans sondes SH comme `FXAA`).
  - Effacement du tampon HDR avec `alpha = 0.0` lorsque `has_sky` est actif, et passage de `camera_position[1]` dans `PostPush::params.w`.
- `src/u2_standalone/shaders/temple.frag` :
  - Garantit `outputColor.a >= 0.01` pour tout pixel de géométrie rendue.
- `src/u2_standalone/shaders/post.frag` :
  - Évalue la branche ciel `0x84adaaea` (`h1000`, `R`, `S`, `P`, `T`, `vec3(0.32941, 0.30980, 0.24706) * P * T`) lorsque `pc.params.x > 0.0 && base.a <= 0.0`.

## Validation & Preuves visuelles
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`uncharted2-native.exe` + shaders `.inc` recompilés).
- `scratch/run_native_test.ps1 6` : sortie `0`, `EngineTest` `924/924` assertions passées.
- `scratch/run_test.ps1 18` : `SelfTest` `886`, `EngineTest` `904/904`, `STOPPED_AFTER_TIMEOUT`.
- Captures réelles inspectées : `docs/preuves_avancement/2026-11-19/c80-con1-sky.png` et `c80-museum-sky.png`, embarquées dans `docs/preuves_avancement/2026-11-19/preuves_avancement.html`.

## Limites
- Les constantes verticales proviennent de la capture `menu-temple` (`F[10]`, `F[48..59]`) sans table de ciel dynamique par niveau.
