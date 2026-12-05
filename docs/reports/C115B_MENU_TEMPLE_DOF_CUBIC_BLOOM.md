# C115b — Profondeur de champ PS4 (`0x4c610459` / `0x435d0016` / `0xb1032a3f` → `0x3371ae8d`) et Bloom cubique B-spline

- **Date** : 2026-11-28
- **Branche** : `dev-native` (sur `c978f37`)
- **Portée** : portage exact de la chaîne de profondeur de champ (DoF) `480×270` et du filtre bloom cubique B-spline 4 taps de `PS 0x3371ae8d` avec les constantes capturées de `docs/C36_FOG_TONEMAP_TRACE.md`.

## Preuves PS4 utilisées

- **Trace `scratch/frame_1795861706.txt`** : passes `#45` (`0x4c610459` CoC), `#46` (`0x435d0016` downsample prémultiplié `480×270 RGBA16F`), `#47` (`0xb1032a3f` flou `480×270`), `#48` (`0x3371ae8d` composition DoF + bloom cubique + tone-mapping).
- **Constantes exactes `ssbo_1[94..105]` (`docs/C36_FOG_TONEMAP_TRACE.md`)** :
  - Linéarisation : `z = -0.240011528 / (d - 1.00004804)`
  - Flou proche : `min(1.0, -0.47668764 * z + 1.95337522)`
  - Flou lointain : `min(0.550000012, 0.0500000007 * z - 0.5)`
  - Composition `0x3371ae8d` : `r = 1 / max(0.01, dof.a)`, `col = col * (1 - coc * dof.a * r) + dof.rgb * (coc * r)`
  - Bloom cubique B-spline 4 taps (`w0..w3`) avant `C23 = 2.5, C27 = 1.20000005`.

## Modifications minimales

- [`src/u2_standalone/shaders/dof.frag`](../src/u2_standalone/shaders/dof.frag) (compilé en `shaders/dof_frag.inc`) : mode 0 downsample prémultiplié `480×270` (`0x4c610459` + `0x435d0016`) et mode 1 flou tent 9 taps préservant `.rgba` (`0xb1032a3f`).
- [`src/u2_standalone/shaders/post.frag`](../src/u2_standalone/shaders/post.frag) (recompilé dans `shaders/post_frag.inc` et `post_frag.inc`) : ajout des bindings `g_tDofBlur` (`2`) et `g_tDepth` (`3`), composition DoF `0x3371ae8d` et `sampleBloomCubic` 4 taps (mode `C4` `sun_scale <= 0` inchangé).
- [`src/u2_standalone/vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) : cibles `dof_a` / `dof_b` (`480×270 RGBA16F`), framebuffers, pipeline `dof_pipeline`, transitions de layout profondeur autour de DoF + `post_pass`, nettoyage dans `~Renderer()`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : assertion `C115b` vérifiant qu'une arête contrastée à `z = 25 m` est adoucie par le DoF alors qu'au plan net (`z = 6 m`, `CoC = 0`) elle reste nette.

## Validation

- `git diff --check` + `scratch/build_msys2.ps1` : **OK**.
- `scratch/run_native_test.ps1 5` : **1167/1167** assertions C++23 réussies, code de sortie **0**, `~2,1–2,4 ms` GPU/frame.
- `scratch/run_test.ps1 10` : **SelfTest 887**, **EngineTest 831 DC + 1144/1144**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- **Preuve visuelle réelle** : [`c115b-menu-root.png`](preuves_avancement/2026-11-28/c115b-menu-root.png) (`1920×1080`, galerie autonome [`preuves_avancement.html#c115b-menu-root`](preuves_avancement/2026-11-28/preuves_avancement.html#c115b-menu-root)). Les rosettes du plafond, les lianes et drapeaux du fond ainsi que les feuilles les plus proches reçoivent le flou cinématique PS4 tandis que la statue et la dague restent nettes.

## Limites & suite

- Prochain chantier de la série des 5 points : **`C115c`** (éclairage et translucidité PS4 `8bfd9667.glsl` sur les drapeaux/lianes du fond et correction des pics jaune-blanc sur les feuilles au premier plan).
