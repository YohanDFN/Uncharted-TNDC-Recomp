# C122a — ADR-007 Palier 3 (Phase 1) : G-buffer `#8` + shader opaque PS4 recompilé `0x55af766b`

## Objectif & architecture
Démarrer le **Palier 3 ADR-007** ([`ADR.md`](../ADR.md)) sur `menu-temple` : fournir les entrées écran du G-buffer `#8` et des ombres/SSAO, puis remplacer le shader GLSL manuel `temple.frag` par le **vrai bytecode GPU GCN PS4 recompilé en SPIR-V** sur les **7 sous-meshes opaques `0x55af766b`** (`Submesh10` statue, `Submesh14` statue, `Submesh4`, `Submesh12`, `Submesh1`, `Submesh27`, `Submesh2`, cf. `scratch/c120b_capture/flip-880-diagclean/summary-pass21.log`).

## Modifications
- [`src/u2_standalone/ps4_shader_bridge.h`](../src/u2_standalone/ps4_shader_bridge.h) et [`ps4_shader_bridge.cpp`](../src/u2_standalone/ps4_shader_bridge.cpp) :
  - Support des tables SRT imbriquées en mémoire hôte (`second_table_sgpr_pair`, `second_table_dword_offset`, `table_patches`, 100 % hôte et borné).
  - Appel de `info.RefreshFlatBuf()` et exposition de `Ps4RecompiledShader::flattened_ud_buf` afin d'utiliser l'aplatissement SRT exact généré par `bbgpu` sans aucun offset deviné.
  - Ajout de `u2_native_BuildPs4Opaque55af766bDesc` (décodé depuis les 25 SMRD de `0x55af766b` dans `menu-temple.pak` `0xAB800..0xABF58` : `ps_input_ena = 0x0302` pour `persp_center` + `gl_FragCoord.xy`, `1` buffer SRT, `10` images `fs_img0..fs_img9`, `2` samplers `fs_samp0..fs_samp1`).
- [`src/u2_standalone/shaders/gbuffer.frag`](../src/u2_standalone/shaders/gbuffer.frag) et [`gpu/CMakeLists.txt`](../gpu/CMakeLists.txt) :
  - Extension du Z-prepass en MRT (`2` attachments couleur FP16 + profondeur `D32_SFLOAT`) écrivant **`gbuffer_normal`** (`0.5*N + 0.5`, passe `#8`) et **`gbuffer_diff_shadow`** (`(0, 0, 0, shadow)` 2 cascades PCF) en une seule passe.
- [`src/u2_standalone/shaders/ps4_opaque_55af766b.vert`](../src/u2_standalone/shaders/ps4_opaque_55af766b.vert) :
  - Vertex shader natif compatible avec le flux 2 bindings (`TempleDynamicVertex` + `TempleStaticVertex`) émettant `out_attr0..out_attr7` alignés sur `50411a0b.glsl:364-396` (dont le poids de blend sommet `sh[0].w - 1.0` dans `out_attr7.x`).
- [`src/u2_standalone/vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) :
  - Création de la vue `ssao_blur_view_rrrr` (`VK_COMPONENT_SWIZZLE_R` sur les 4 canaux) pour alimenter `fs_img7.w` sans passe supplémentaire.
  - Extraction + recompilation à la volée de `0x55af766b` depuis `menu-temple.pak`, pipeline Vulkan `ps4_opaque_55af766b_pipeline` (`set 0` SRT+10 images+2 samplers, `set 1` VS UBO), et dispatch sur les 7 sous-meshes `55af766b` sous `BB_ADR007_TONEMAP=1`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) :
  - +1 assertion vérifiant l'extraction et la recompilation SPIR-V de `0x55af766b` depuis `menu-temple.pak` (`1 buffer, 10 images, 2 samplers`).

## Résultats et validation
- **Build natif** (`.\scratch\build_msys2.ps1 -Target Native`) : **0 avertissement** sous `-Wall -Wextra -Werror`.
- **Khronos ADR-007** (`out/test-runs/native-rn7mpmck/runtime.log`, `BB_ADR007_TONEMAP=1`, `BB_NATIVE_STATIC_SCENE=1`, `VK_LAYER_KHRONOS_validation`) : **`0x55af766b active on 7 submeshes`**, `gpu-ms = 0,76 ms`, **0 VUID / 0 erreur**, **1246/1246 PASS**, sortie `0`.
- **Natif standard** (`out/test-runs/native-0legxwik/runtime.log`) : **1240/1240 PASS**, sortie `0`.
- **Comparaison visuelle vs `bb-probe` (`reference-titre-hybride-2026-11-11.png` 1080p)** ([`c122a-palier3-55af766b.png`](preuves_avancement/2026-12-05/c122a-palier3-55af766b.png)) :
  - **Pixels modifiés vs C121c** : `208 582 / 2 073 600` (`max_abs_diff = 111`, `mean_diff = 1,51`).
  - **MAE sur pixels modifiés uniquement** : `24,445` (`C121c`) → **`24,199`** (`C122a`, **`-0,246`**).
  - **`Behind_Dagger_Mid`** : `14,804` → **`14,582`** (**`-0,222`**).
  - **`Upper_Left_Wall`** : `13,879` → **`13,824`** (**`-0,056`**).
  - **`Statue_Center`** : `16,591` → **`16,561`** (**`-0,030`**).
  - **MAE plein écran** : `15,613` → **`15,588`** (**`-0,025`**) ; zéro régression sur `Ceiling_Godrays` et `Right_Willow`.

## Limites et suite
- Les 7 autres shaders matériaux `#21` de `menu-temple` (`617ebf88` bannières, `a3abc74e` feuilles, `8bfd9667` drapeaux, `f1ef5c58`/`6d84e189`/`56f7ad4c` blends, `3df591b2` pigeons, `c215c20d`) utilisent encore `temple.frag` ; ils peuvent désormais être migrés progressivement sur le même G-buffer `#8` et le même pont `ps4_shader_bridge` (`C122b+`).
- `fd[119]` (`blend_softness = 0.23`) et `fd[121]` (`blend_uv_scale = 1.0`) sont partagés par les 7 draws `55af766b` (un SRT par matériau permettra les scalaires individuels en `C122b`).
