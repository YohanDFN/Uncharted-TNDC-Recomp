# C121c — Retrait du spéculaire cubemap non-PS4 (`envSpec`) sur les bannières `617ebf88`

## Audit délégué (`scratch/c121c_audit_result.md`) & preuves PS4
L'audit lecture seule des quatre shaders PS4 capturés sur `menu-temple` (`8bfd9667.glsl` drapeaux `Submesh26`, `617ebf88.glsl` bannières `temple-cloth-banner-single`, `a3abc74e.glsl` feuilles `title-vine-d`, `6d84e189.glsl` `Submesh0`) croisé avec `scratch/c120b_capture/flip-880-diagclean/opaque-draws.log` et le sondage `#14 CS 0x43b8ee5e` (`out/test-runs/hybrid-anb9i9ac/runtime.log`) a établi :
- Sur `menu-temple`, la passe `#14 CS 0x43b8ee5e` (volume de réflexion `0x11458f0000`) est **inactive** (`data[16]_vol_cnt = 0`, `0 / 2 073 600` pixels non nuls) et le poids du lobe SH spéculaire indirect vaut **`0.0`** dans les 4 shaders (`fd[94]=0`, `fd[134]=0`, `fd[126]=0`). Donc **`I = 0`** sur tous les draws capturés.
- Le commentaire `temple.frag:238` est confirmé exact : sur la branche active (`fd[101]/fd[140]/fd[137]/fd[136] = 1`), le lobe solaire direct applique `0.5` sans `specTint`, tandis que `specTint` ne multiplie que l'indirect `I`.
- Les 16 sous-meshes de bannières `temple-cloth-banner-single` (`617ebf88`, matériaux `tmp-ruffle` / `tmp-ruffle-brite`) n'ont pas de radiosity bakée (`hasBaked = false`) : la branche `temple.frag:224` (`if (!hasBaked && envCube.params.z > 0.5)`) leur injectait donc un reflet cubemap `interior_01` absent sur PS4.

## Modifications
- [`src/u2_engine/ndlib/render/ngen/material_preview.h`](../src/u2_engine/ndlib/render/ngen/material_preview.h) et [`material_preview.cpp`](../src/u2_engine/ndlib/render/ngen/material_preview.cpp) : ajout du champ `disable_env_spec` dans `U2NativeMaterialScalars`, activé sur les matériaux de bannières vérifiés (`tmp-ruffle` / `temple-cloth-banner-single`).
- [`src/u2_standalone/vulkan_temple_renderer.h`](../src/u2_standalone/vulkan_temple_renderer.h), [`temple_preview.h`](../src/u2_standalone/temple_preview.h) et [`vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) : transport de `disable_env_spec` dans le canal libre `blend_params[15]` (`blendUbo.blendColor.w`).
- [`src/u2_standalone/shaders/temple.frag`](../src/u2_standalone/shaders/temple.frag) : condition `blendUbo.blendColor.w < 0.5` ajoutée à la branche `envSpec` (ligne 224).
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : +1 assertion fonctionnelle vérifiant `disable_env_spec = true` sur `temple-cloth-banner-single` / `tmp-ruffle` et `false` sur roche/feuille.

## Résultats et validation
- **Build natif** (`.\scratch\build_msys2.ps1 -Target Native`) : **0 avertissement** sous `-Wall -Wextra -Werror`.
- **Khronos ADR-007** (`out/test-runs/native-dgeloezg/runtime.log`, `BB_ADR007_TONEMAP=1`, `BB_NATIVE_STATIC_SCENE=1`, `VK_LAYER_KHRONOS_validation`) : **0 VUID / 0 erreur**, **1245/1245 PASS**, sortie `0`.
- **Natif standard** (`out/test-runs/native-qt43dhsx/runtime.log`) : **1240/1240 PASS**, sortie `0`.
- **Comparaison visuelle vs `bb-probe` (`reference-titre-hybride-2026-11-11.png` 1080p)** ([`c121c-banner-no-envspec.png`](preuves_avancement/2026-12-05/c121c-banner-no-envspec.png)) :
  - **Pixels modifiés vs C120e** : `157 769 / 2 073 600` (bannières + halo bloom), `max_abs_diff = 78`, `mean_diff = 4,08`.
  - **MAE sur les pixels modifiés uniquement** : `20,411` (`C120e`) → **`18,270`** (`C121c`, **`-2,141`**).
  - **`Upper_Left_Wall`** : `14,399` → **`13,879`** (**`-0,520`**).
  - **`Ceiling_Godrays`** : `18,032` → **`17,709`** (**`-0,323`**).
  - **`Statue_Center`** : `16,660` → **`16,591`** (**`-0,069`**).
  - **MAE plein écran** : `15,776` → **`15,613`** (**`-0,163`**).

## Limites et suite
- Le lobe solaire direct (`Hsun` interpolé depuis le VS, `Lraw` non normalisé, fondu d'ombre `sat(4 - 0.2*d)` sur `8bfd9667` / `617ebf88` vs `8 - 0.2*d` dans `temple.frag`) et la modulation couleur sommet `w + c*(1-w)` sur `617ebf88` restent à évaluer séparément.
- Prochaines pistes : déphasage par instance des 8 bannières `temple-cloth-banner-single`, ou Palier 3 ADR-007 (`#21`).
