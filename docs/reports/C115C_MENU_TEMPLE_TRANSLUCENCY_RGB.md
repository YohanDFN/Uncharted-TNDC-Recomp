# C115c — Translucidité RGB PS4 (`8bfd9667.glsl` : `D * (1 + b * C * T)`) sur `menu-temple`

- **Date** : 2026-11-28
- **Branche** : `dev-native` (sur `4d69a83`)
- **Portée** : préservation du vecteur RGB `g_cTranslucencyColor_fTranslucencyScale` (`C * T`) et portage de la loi de transmission solaire `D * (1 + backFace * C * T)` de `scratch/c40_shaders/8bfd9667.glsl` (lignes 422–478), audité et implémenté via Codex (`scratch/c115c_audit_result.md`).

## Preuves établies (audit Codex)

1. **`menu-temple.Submesh26` (`tmp-hanging-vine`, PS4 `0x8bfd9667`)** : porte `g_cTranslucencyColor_fTranslucencyScale = (0.75, 0.75, 0.75, 1.0)`. Dans `8bfd9667.glsl`, la transmission multiplie le terme direct solaire `D` composante par composante : `D * (1 + b * C * T)` (`b = !gl_FrontFacing`), sans annuler `D` sur face arrière ni affecter le spéculaire.
2. **`title-vine-d` (`simple-actor-7105`, `objects/vines/fma-willow-leaf:default`)** et **`temple-cloth-banner-single`** : ne portent **aucun** paramètre `g_cTranslucencyColor_fTranslucencyScale` dans leurs PAK. Aucun override arbitraire n'a été ajouté ; les pics clairs sur `title-vine-d` relèvent du spéculaire et de l'exposition (`C115e`).

## Modifications minimales

- [`src/u2_engine/ndlib/render/ngen/material_preview.h`](../src/u2_engine/ndlib/render/ngen/material_preview.h) / [`.cpp`](../src/u2_engine/ndlib/render/ngen/material_preview.cpp) : ajout de `translucency_rgb` (`{r*scale, g*scale, b*scale}`, scalaire `translucency` conservé) avec rejet propre des valeurs négatives ou non finies.
- [`src/u2_standalone/temple_preview.h`](../src/u2_standalone/temple_preview.h), [`vulkan_temple_renderer.h`](../src/u2_standalone/vulkan_temple_renderer.h) / [`.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) : propagation de `translucency_rgb` dans `TempleMaterial` et extension de `BlendUniform` (`binding = 8`) de 16 → 32 octets (`static_assert(sizeof == 32)`), push constants maintenus à 128 octets.
- [`src/u2_standalone/shaders/temple.frag`](../src/u2_standalone/shaders/temple.frag) (recompilé dans `shaders/temple_frag.inc` et `temple_frag.inc`) : `BlendUniform.translucencyRgb` et loi solaire `D * (1 + backFace * C * T)` sur faces arrière translucides, en préservant `C4` (`pc.cameraPos.w <= 0`) et le spéculaire.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : 15 nouvelles assertions `C115c` (extraction RGB non neutre `(0.6,0.9,0.3,0.5) → (0.3,0.45,0.15)`, rejet de valeurs négatives/NaN, et test Vulkan HDR face avant inchangée vs face arrière translucide).

## Validation

- `git diff --check` + `scratch/build_msys2.ps1` : **OK**.
- `scratch/run_native_test.ps1 5` : **1182/1182** assertions C++23 réussies, code de sortie **0**, `~2,2–2,6 ms` GPU/frame.
- `scratch/run_test.ps1 10` : **SelfTest 887**, **EngineTest 831 DC + 1157/1157**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- **Preuve visuelle réelle** : [`c115c-menu-root.png`](preuves_avancement/2026-11-28/c115c-menu-root.png) (`1920×1080`, galerie autonome [`preuves_avancement.html#c115c-menu-root`](preuves_avancement/2026-11-28/preuves_avancement.html#c115c-menu-root)).

## Limites & suite

- Les pics spéculaires sur `title-vine-d` (sans translucidité) et l'exposition (`1.71` vs `1.0369`) restent à traiter en `C115e` ; les shaders runtime exacts de `temple-cloth-banner-single` (`0x01d1c2bd`) et `title-vine-d` (`0x19f9e21d`) n'ont pas été forcés sans preuve.
- Prochain chantier : **`C115d`** (intensité des godrays en bas du faisceau + particules de poussière `menu-light-dust`).
