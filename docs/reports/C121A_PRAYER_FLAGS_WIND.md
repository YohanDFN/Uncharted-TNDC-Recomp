# C121a — Vent GPU PS4 `61c3eb5b` sur les drapeaux de prière (`Submesh26`) et retrait du faux `sway`

## Preuves PS4 (`61c3eb5b.glsl`, `751f2547.glsl`, `3797ed97.glsl`)
L'audit des 3 vertex shaders PS4 de la passe `#21` (`scratch/c120b_capture/flip-880-diagclean/opaque-draws.log`) montre :
- **`Submesh26` (`61c3eb5b / 8bfd9667`, drapeaux de prière en guirlande)** : seul mesh avec un **vent GPU à 4 ondes sinusoïdales** piloté par l'attribut sommet `attr4` (`0x0A080004u`, `PAK@0x10bde0`, nul sur les attaches de corde) et les constantes `fd[48..61]` (`t`, `amp=0.20`, `normalBias=3.0`, `speed=8.0`, `windDir=(-7,1,10)/√150`, `wavelength=2.0`, `gustFreq=0.02`, `gustPow=6.0`, `floor=0.20`, `push=3.0`).
- **`title-vine-d` (`751f2547 / a3abc74e`, feuilles au premier plan)** et **`temple-cloth-banner-single` (`3797ed97 / 617ebf88`, 8 bannières)** : aucun vent GPU dans leurs vertex shaders (lecture directe d'un vertex buffer pré-skinné stride 28 B) ; toute leur animation vient du skinning squelettique `ANIM` déjà actif en `C118e`.

## Modifications
- [`src/u2_standalone/vulkan_temple_renderer.h`](../src/u2_standalone/vulkan_temple_renderer.h) (`prepare_temple_geometry`) : empaquetage de `mesh.vertex_colors[i][0..2]` (`attr4.xyz`) dans les 3 slots libres `v.sh[6..8][3]` (aucun changement de taille ni de layout de `TempleVertex` ; reste à `0` sur les meshes sans `attr4`).
- [`src/u2_standalone/shaders/temple.vert`](../src/u2_standalone/shaders/temple.vert) : remplacement du faux balancement générique (`0.035` m) par la loi exacte `61c3eb5b` appliquée uniquement lorsque `w² = dot(sh[6..8].w, sh[6..8].w)` est dans `(0, 3)`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : +2 assertions vérifiant `sh[6..8].w == 0` sans `vertex_colors` et l'empaquetage exact de `attr4.xyz` avec `vertex_colors`.

## Validation
- **Build natif** (`.\scratch\build_msys2.ps1 -Target Native`) : `temple_vert.inc` regénéré, 0 avertissement sous `-Wall -Wextra -Werror`.
- **Khronos ADR-007** (`out/test-runs/native-1wz2f4ic/runtime.log`, `BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `BB_NATIVE_CAPTURE_TIME=12.38`) : **0 VUID / 0 erreur**, **1244/1244 PASS**, sortie 0.
- **Natif standard** (`out/test-runs/native-mnhb41_l/runtime.log`) : **1239/1239 PASS**, sortie 0.
- **Preuve visuelle** (`docs/preuves_avancement/2026-12-05/c121a-prayer-flags-wind-t1238.png`, `t = 12,38 s`) : guirlandes de drapeaux ondulant sans décollement aux attaches, feuilles `title-vine-d` animées purement par squelette, pigeon en vol dans les godrays (`62 301` pixels `> 10` sur échantillon 1/4 vs `t = 0`).

## Limites et suite
- Les 8 bannières `temple-cloth-banner-single` jouent encore sans déphasage par instance ; **`C119`** (VSync 60 fps `libSceVideoOut`, suppression de `SDL_Delay(16)`) en priorité suivante.
