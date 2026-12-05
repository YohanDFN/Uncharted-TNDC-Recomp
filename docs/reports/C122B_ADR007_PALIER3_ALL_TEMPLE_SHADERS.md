# C122b — ADR-007 Palier 3 (Phase 2) : 8 shaders PS4 `#21` recompilés actifs sur 33 sous-meshes (`menu-temple`)

## Objectif & périmètre
Étendre le **Palier 3 ADR-007** ([`C122a`](C122A_ADR007_PALIER3_GBUFFER_55AF766B.md)) à l'ensemble des shaders bakés de `menu-temple.pak` et aux shaders d'acteurs SH (`temple-cloth-banner-single.pak`, `title-vine-d.pak`), soit **8 shaders PS4 `#21` recompilés actifs sur 33 des 35 draws opaques** (+ 6 shaders PS4 post/brouillard = **14 shaders GPU PS4 recompilés actifs simultanément** dans `uncharted2-native.exe`) :
- **6 shaders bakés (`menu-temple.pak`, 13 sous-meshes = 100 % du temple statique)** : `0x55af766b` (`Submesh10/14/4/12/1/27/2`), `0xf1ef5c58` (`Submesh21`, `g_cDiffuse2`), `0x56f7ad4c` (`Submesh25/35`, `g_cBlendColor`), `0x6d84e189` (`Submesh0`, 11 images + `g_cBlendColor`), `0x8bfd9667` (`Submesh26` drapeaux de prière, `front_face_ena = 0x1302`, translucidité + vent `61c3eb5b`), `0xc215c20d` (`Submesh36`).
- **2 shaders d'acteurs SH (`20` sous-meshes)** : `0x617ebf88` (`16` draws `temple-cloth-banner-single`, modulation couleur sommet `pow(vc, 2.2)` + teinte `c = (0.004077, 0.005004, 0.000354)`), `0xa3abc74e` (`4` draws feuilles `title-vine-d`).

## Modifications
- [`src/u2_standalone/ps4_shader_bridge.h`](../src/u2_standalone/ps4_shader_bridge.h) et [`ps4_shader_bridge.cpp`](../src/u2_standalone/ps4_shader_bridge.cpp) :
  - `u2_native_BuildPs4BakedOpaqueDesc` unifié pour les 6 shaders bakés (`7` / `10` / `11` images, `1` / `2` samplers, scalaires matériaux data-driven `TempleMaterial`, `0x1302` avec `front_face_ena` pour `0x8bfd9667`).
  - `u2_native_BuildPs4ActorShDesc` pour `0x617ebf88` et `0xa3abc74e`, encodant la matrice SH 4×4 symétrique Ramamoorthi-Hanrahan (`10` `vec4` dans `ptr_A[22..61]`) directement depuis nos 9 bandes SH `sh[0..8]`.
- [`src/u2_standalone/shaders/ps4_opaque_55af766b.vert`](../src/u2_standalone/shaders/ps4_opaque_55af766b.vert) : ajout du vent GPU `61c3eb5b` synchronisé avec le Z-prepass pour `Submesh26`.
- [`src/u2_standalone/shaders/ps4_actor_a3abc74e.vert`](../src/u2_standalone/shaders/ps4_actor_a3abc74e.vert), [`ps4_actor_617ebf88.vert`](../src/u2_standalone/shaders/ps4_actor_617ebf88.vert) et [`gpu/CMakeLists.txt`](../gpu/CMakeLists.txt) : vertex shaders dédiés aux 2 shaders d'acteurs SH.
- [`src/u2_standalone/vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) :
  - Gestion multi-pipelines (`3` signatures descripteur `(7,1)`, `(10,2)`, `(11,2)`, `8` pipelines `#21`, SSBO SRT par draw avec mise à jour dynamique `sunRGB` / `cameraPos`).
  - Passage en **`depthWriteEnable = VK_FALSE` + `depthCompareOp = VK_COMPARE_OP_EQUAL`** (état hardware PS4 `#21` exact, assurant le cutout alpha exact de `0x8bfd9667` et `0xa3abc74e` depuis le Z-prepass `#8` sans `discard`).
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : +2 assertions vérifiant l'extraction et la recompilation SPIR-V des 5 shaders bakés supplémentaires et des 2 shaders d'acteurs SH (`0x617ebf88`, `0xa3abc74e`).

## Résultats et validation
- **Build natif** (`.\scratch\build_msys2.ps1 -Target Native`) : **0 avertissement** sous `-Wall -Wextra -Werror`.
- **Khronos ADR-007** (`out/test-runs/native-hol6wm5r/runtime.log`, `BB_ADR007_TONEMAP=1`, `BB_NATIVE_STATIC_SCENE=1`, `VK_LAYER_KHRONOS_validation`) : **`8 pipelines on 33 submeshes`**, `gpu-ms = 0,67 ms`, **0 VUID / 0 erreur**, **1248/1248 PASS**, sortie `0`.
- **Natif standard** (`out/test-runs/native-ux5lpd5o/runtime.log`) : **1240/1240 PASS**, sortie `0`.
- **Comparaison visuelle vs `bb-probe` (`reference-titre-hybride-2026-11-11.png` 1080p)** ([`c122b-palier3-8shaders.png`](preuves_avancement/2026-12-05/c122b-palier3-8shaders.png)) :
  - **Pixels modifiés vs C122a** : `778 401 / 2 073 600` (`max_abs_diff = 194`, `mean_diff = 5,90`).
  - **MAE sur pixels modifiés uniquement** : `16,167` (`C122a`) → **`15,750`** (`C122b`, **`-0,418`**).
  - **`Statue_Center`** : `16,561` → **`15,857`** (**`-0,704`**).
  - **`Ceiling_Godrays`** : `17,709` → **`17,256`** (**`-0,453`**).
  - **`Upper_Left_Wall`** : `13,824` → **`13,583`** (**`-0,241`**).
  - **MAE plein écran** : `15,588` → **`15,432`** (**`-0,157`**, nouveau record plein écran).

## Limites et suite
- Seuls les 2 draws `pigeon-fma` (`0x3df591b2`, table d'éclairage plume/rim dédiée `ptr_A[0..69]`) restent sur `temple.frag` dans `menu-temple`.
- Prochaines pistes : migrer `0x3df591b2` (pigeons) pour atteindre 100 % (9/9 shaders `#21`), ou déphasage par instance des 8 bannières `temple-cloth-banner-single`.
