# C114 — Brouillard de fond volumétrique PS4 (`0xe743d3d2` → `0x84adaaea`) sur `menu-temple`

- **Date** : 2026-11-28
- **Branche** : `dev-native` (sur `093f31a`)
- **Portée** : remplacement du raymarch d'ombre erroné `C56` (`mix(0.35, 1.0, ...)`) par la vraie modulation volumétrique triplanaire `PS 0xe743d3d2` (`m = 6.0 * noise + 1.0`) capturée dans `bb-probe`.

## Hypothèse falsifiable et preuves capturées

Sur `C113`, le fond du temple était **2,3× à 3,0× trop sombre** face à `reference-titre-hybride-2026-11-11.png` (`(42,42,26)` vs `(127,126,85)` sous la dague ; `(47,47,29)` vs `(117,117,79)` au centre/drapeaux), tout en ayant exactement la même chromaticité dorée-olive (`F[28..30] = (2.60, 2.75, 1.50)`).

1. **Audit de `scratch/c40_shaders/e743d3d2.glsl` (draw 81, passe `#24` `480×270 RGBA16F`)** : le shader ne lit pas la shadow map. Il échantillonne une texture de bruit 2D `512×512` (`fs_img1`, `0x1150fa4000 R8G8B8A8Unorm`) en **triplanaire** (`(y,z)*(x,y)*(z,x)`) sur 10 pas le long du rayon de vue, combine avec un échantillon haute fréquence à la surface selon `w = 0.3 + 0.5 * clamp(z / V0[36], 0, 1)`, et écrit :
   $$m = V_0[43] \cdot \text{noise} + 1.0$$
2. **Capture diagnostique bornée non destructive de `bb-probe`** (`scratch/c114_e743d3d2.log`, `vk_rasterizer.cpp` restauré octet pour octet `1840B40EE4D4CEDF`) :
   - `V0[16..27]` : échelle de bruit rayon `(1/84, 1/59, 1/63)` et biais monde `(0.044752, 0.063715, 0.059669)`.
   - `V0[28..35]` : échelle de bruit surface `(0.0549450517, 0.0540540554, 0.0529100522)` et offset `(0.619643569, 0.203198329, 0.198897839)`.
   - `V0[36] = 40.0`, `V0[40..43] = (2.6, 2.75, 1.5, 6.0)` → **`V0[43] = 6.0`**, donc `m ≥ 1.0` (`~1.75` en moyenne), et **non** `0.35` comme le faisait `C56` en zone ombrée.

## Modifications minimales

- [`src/u2_standalone/shaders/temple.frag`](../src/u2_standalone/shaders/temple.frag) (recompilé dans `src/u2_standalone/temple_frag.inc` et `src/u2_standalone/shaders/temple_frag.inc`) :
  - Ajout du sampler `g_tFogNoise` (`binding = 13`).
  - Remplacement du raymarch shadow-map `C56` par le raymarch triplanaire 10 pas + bruit surface de `0xe743d3d2` avec les constantes capturées exactes (`m = 6.0 * mix(surfN, 0.1 * raySum, w) + 1.0`).
- [`src/u2_standalone/vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) :
  - Extension du descriptor layout à 14 bindings (`binding 13 = g_tFogNoise`) et du pool à `meshes.size()*11+15`, en liant la texture de bruit `512×512 R8 UNORM` (`chunk-21-tstrm-1`) déjà chargée pour `C34`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) :
  - Ajout d'une assertion fonctionnelle `C114` vérifiant que le brouillard `0x84adaaea` + `0xe743d3d2` ajoute un voile doré-olive (`G >= R > B`, gain `> 20/255`) sur une surface sombre lointaine à hauteur du temple.

## Validation et mesures

| Zone du fond | `bb-probe` (référence) | Natif `C113` | Natif `C114` |
|---|---|---|---|
| Centre / drapeaux `(0.53, 0.49)` | `(117, 117, 79)` | `(47, 47, 29)` | **`(118, 122, 79)`** |
| Fond bas `(0.56, 0.78)` | `(77, 78, 47)` | `(34, 31, 20)` | **`(87, 87, 55)`** |
| Sous la dague `(0.50, 0.56)` | `(127, 126, 85)` | `(42, 42, 26)` | **`(93, 96, 61)`** *(+ godrays `C115`)* |
| Haut (zone faisceau) `(0.45, 0.34)` | `(83, 76, 54)` | `(22, 19, 12)` | **`(35, 34, 20)`** *(faisceau `C115`)* |

- `git diff --check` + `scratch/build_msys2.ps1` : **OK**.
- `scratch/run_native_test.ps1 5` : **1165/1165** assertions C++23 réussies, code de sortie **0**.
- `scratch/run_test.ps1 10` : **SelfTest 887**, **EngineTest 831 DC + 1143/1143**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- **Preuve visuelle réelle** : [`c114-menu-root.png`](preuves_avancement/2026-11-28/c114-menu-root.png) (`1920×1080`, galerie autonome [`preuves_avancement.html#c114-menu-root`](preuves_avancement/2026-11-28/preuves_avancement.html#c114-menu-root)).

## Limites

- Le défilement temporel des offsets de bruit `V0[19,23,27]` / `V0[32..34]` reste statique (constantes capturées à un instant fixe, aucune vitesse inventée).
- Les godrays venant du plafond (`C115`) et les animations de scène feuilles/drapeaux/pigeons (`C116`) restent à porter ensuite ; l'auto-exposition adaptative `C52` reste à réévaluer une fois `C115` en place.
