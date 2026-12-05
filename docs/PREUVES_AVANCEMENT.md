## C124 — Prédiction inter-items `orbisanim 0x041B` (`0xD3D9B0`/`0xD46700`) et animation réelle des feuilles `title-vine-d` (2026-12-05)

Correction du décodeur `orbisanim 0x041B` dans `geometry_preview.cpp` d'après le désassemblage exact de `0x00D3D9B0` et `0x00D46700` : prise en charge des 3 sélecteurs prédictifs inter-items (`px = (d >> 6) & 3`, `py = (d >> 14) & 3`, `pz = (d >> 30) & 3`) qui additionnent une composante du vecteur précédent `prev[p - 1]` sur `frameA` et `frameB`. Sans ces sélecteurs, `title-vine-d` n'animait que les 4 `joint_5` (`10,69 mm` max) au lieu des 25 joints sur les 5 chaînes `vine_a..e_joint_1..5` (`1×..5× 1,25°`, `83,32 mm` max sur `Submesh0` mesurés sur `bb-probe` `hybrid-5hcive_x` / `hybrid-pbf9yo2o` / `hybrid-onv6y3z0`). Sur la capture réelle à `t = 2,6 s` (`BB_ADR007_TONEMAP=1`, `BB_NATIVE_CAPTURE_TIME=2.6`, `native-hmx9pczp`), la zone droite des feuilles (`x = 1300..1920`) bouge nettement vs `t = 0,0 s` (`native-f7n3joap`) : **`35,0 %` des pixels > `5`**, **`19,2 %` > `15`**, **`6,4 %` > `40`**, `max_diff = 202`, sans artefact. Validation Khronos live animée (`native-744oo8fx`, `322` frames, `gpu-ms = 0,40 ms`) : **0 VUID / 0 erreur**, **1250/1250 PASS**, sortie 0 ; natif standard (`native-0f4itcsg`) : **1242/1242 PASS**. Limites : dernier shader `#21` (`0x3df591b2`, `pigeon-fma`) et déphasage par instance des 8 bannières en suite. [Galerie autonome](preuves_avancement/2026-12-05/preuves_avancement.html#c124-vine-predictive-t26) · [PNG Vulkan/SDL](preuves_avancement/2026-12-05/c124-vine-predictive-t26.png) · [Provenance](preuves_avancement/2026-12-05/provenance.json) · [Rapport C124](C124_ORBISANIM_041B_PREDICTIVE_VINE.md).

## C123c — Vignette plein écran `#53 draw 1` (`general/menu/menu-edge/Default`) (2026-12-05)

Isolation et portage exact du voile atmosphérique vert-bleu au premier plan sur `menu-temple` : les sondes bornées `bb-probe` (`C123a` `hybrid-z500uv4g` : `#50 0x114d2c0000` 100 % neutre sur `518 400` px ; `C123b` `hybrid-07vpxv71` à `hit = 420` : `#48` LUT/overlay OFF) et l'audit Codex (`scratch/c123c_audit_result.md`) ont prouvé que l'intégralité du voile provient du 1er draw plein écran de `#53` (`vs 0xe2af2e3e / ps 0x5f970563`, `0x005D1521 → 0x005B6940`) appliquant `general/menu/menu-edge/Default` (`edge-shadow.tga` + `edge-shadow-alpha.tga`, `256×256` BC1+BC4 UNORM, RGB `(22, 33, 30)`, alpha `0,729` aux coins / `0` au centre) en blend `SRC_ALPHA / ONE_MINUS_SRC_ALPHA` avant le logo `UNCHARTED 2` lorsque `(page_flags & 0x2) == 0`. Ajout de `U2NativeMenuPageLayout::show_edge_vignette` (`menu_preview.{h,cpp}`) et du rendu plein écran `m_edge` (`SDL_FLIP_VERTICAL`, alpha `1,0`) avant `m_logo` dans `title_preview.h`. Sur le framebuffer réel `1920×1080` (`BB_ADR007_TONEMAP=1`, `BB_NATIVE_STATIC_SCENE=1`, `gpu-ms = 0,43 ms`), la **MAE des 3 zones d'ombre chute de `16,41 → 1,33` (`-15,07`)** (`WillowShadow` `13,47 → 0,91`, `BottomLeft` `18,73 → 0,95`, `StatueShadow` `17,02 → 2,15`), `MidFog` reste intact (`3,43`), les **76,0 % de pixels modifiés passent de `16,420 → 7,385` (`-9,034`)**, et la **MAE plein écran franchit la barre des 10/255 : `15,424 → 8,557` (`-6,867`, nouveau record absolu)**. Validation Khronos statique (`native-wyx3h04m`) et live animée (`native-7o5wu74o`, `309` frames, `gpu-ms = 0,39 ms`) : **0 VUID / 0 erreur**, **1249/1249 PASS**, sortie 0 ; natif standard (`native-jolcrfpa`) : **1241/1241 PASS**. Limites : états globaux `7..11` (`0x005D1A21`) non modélisés, animation des feuilles `title-vine-d` et dernier shader `#21` (`0x3df591b2`, `pigeon-fma`) en suite. [Galerie autonome](preuves_avancement/2026-12-05/preuves_avancement.html#c123c-menu-edge-vignette) · [PNG Vulkan/SDL](preuves_avancement/2026-12-05/c123c-menu-edge-vignette.png) · [Provenance](preuves_avancement/2026-12-05/provenance.json) · [Rapport C123c](C123C_MENU_EDGE_VIGNETTE.md).

## C122b — ADR-007 Palier 3 (Phase 2) : 8 shaders PS4 `#21` recompilés actifs sur 33 sous-meshes (2026-12-05)

Extension du **Palier 3 ADR-007** aux 5 shaders bakés restants de `menu-temple.pak` (`0xf1ef5c58` `Submesh21`, `0x56f7ad4c` `Submesh25/35`, `0x6d84e189` `Submesh0`, `0x8bfd9667` `Submesh26` drapeaux avec `front_face_ena` + vent `61c3eb5b`, `0xc215c20d` `Submesh36`) et aux 2 shaders d'acteurs SH (`0x617ebf88` 16 draws bannières, `0xa3abc74e` 4 draws feuilles `title-vine-d`) avec encodage de la matrice SH 4×4 symétrique Ramamoorthi-Hanrahan dans `ps4_shader_bridge.{h,cpp}` et test de profondeur `EQUAL` (`depthWrite = FALSE`) sur le Z-prepass `#8`. Au total, **14 shaders GPU PS4 recompilés** (`8` `#21` sur `33/35` draws + `6` post/brouillard) s'exécutent nativement à **`gpu-ms = 0,67 ms`**. Sur le framebuffer réel `1920×1080` (`BB_ADR007_TONEMAP=1`, `BB_NATIVE_STATIC_SCENE=1`), les bannières retrouvent leur éclairage lumineux PS4 et la MAE atteint un nouveau record face à `bb-probe` : **`778 401` pixels modifiés**, **MAE pixels modifiés `16,167 → 15,750` (`-0,418`)**, **`Statue_Center` `16,561 → 15,857` (`-0,704`)**, **`Ceiling_Godrays` `17,709 → 17,256` (`-0,453`)**, **`Upper_Left_Wall` `13,824 → 13,583` (`-0,241`)**, plein écran **`15,588 → 15,432` (`-0,157`)**. Validation Khronos (`native-hol6wm5r`) : **0 VUID / 0 erreur**, **1248/1248 PASS**, sortie 0 ; natif standard (`native-ux5lpd5o`) : **1240/1240 PASS**. Limites : seuls les 2 draws `pigeon-fma` (`0x3df591b2`) restent sur `temple.frag`. [Galerie autonome](preuves_avancement/2026-12-05/preuves_avancement.html#c122b-palier3-8shaders) · [PNG Vulkan/SDL](preuves_avancement/2026-12-05/c122b-palier3-8shaders.png) · [Provenance](preuves_avancement/2026-12-05/provenance.json) · [Rapport C122b](C122B_ADR007_PALIER3_ALL_TEMPLE_SHADERS.md).

## C122a — ADR-007 Palier 3 (Phase 1) : G-buffer `#8` + shader opaque PS4 recompilé `0x55af766b` (2026-12-05)

Mise en service du **Palier 3 ADR-007** sur `menu-temple` : extension du Z-prepass en MRT (`gbuffer.frag` : normale monde `#8` FP16 + ombre dynamique 2 cascades dans `gbuffer_diff_shadow.w`), vue SSAO swizzlée `R,R,R,R`, support SRT imbriqué + `info.RefreshFlatBuf()` dans `ps4_shader_bridge.{h,cpp}`, et exécution du **vrai shader fragment GPU GCN PS4 `0x55af766b` extrait de `menu-temple.pak` et recompilé en SPIR-V** sur les **7 sous-meshes opaques** (`Submesh10/14` statue, `Submesh1/2/4/12/27`) avec `ps4_opaque_55af766b.vert`. Sur le framebuffer réel `1920×1080` (`BB_ADR007_TONEMAP=1`, `BB_NATIVE_STATIC_SCENE=1`, `gpu-ms = 0,76 ms`), la statue et le temple sont rendus nativement par `0x55af766b` sans artéfact et améliorent chaque zone face à `bb-probe` : **`208 582` pixels modifiés**, **MAE pixels modifiés `24,445 → 24,199` (`-0,246`)**, **`Behind_Dagger_Mid` `14,804 → 14,582` (`-0,222`)**, `Upper_Left_Wall` `13,879 → 13,824`, `Statue_Center` `16,591 → 16,561`, plein écran `15,613 → 15,588` (`-0,025`). Validation Khronos (`native-rn7mpmck`) : **0 VUID / 0 erreur**, **1246/1246 PASS**, sortie 0 ; natif standard (`native-0legxwik`) : **1240/1240 PASS**. Limites : migration des 7 autres shaders `#21` (`617ebf88`, `a3abc74e`, `8bfd9667`, `f1ef5c58`, `6d84e189`, `56f7ad4c`, `3df591b2`) sur la même infrastructure en `C122b+`. [Galerie autonome](preuves_avancement/2026-12-05/preuves_avancement.html#c122a-palier3-55af766b) · [PNG Vulkan/SDL](preuves_avancement/2026-12-05/c122a-palier3-55af766b.png) · [Provenance](preuves_avancement/2026-12-05/provenance.json) · [Rapport C122a](C122A_ADR007_PALIER3_GBUFFER_55AF766B.md).

## C121c — Retrait du spéculaire cubemap non-PS4 (`envSpec`) sur les bannières `617ebf88` (2026-12-05)

Suite à l'audit délégué à Codex (`scratch/c121c_audit_result.md`) des quatre shaders PS4 (`8bfd9667`, `617ebf88`, `a3abc74e`, `6d84e189`) et au sondage `#14 CS 0x43b8ee5e` (`out/test-runs/hybrid-anb9i9ac/runtime.log` : `data[16]_vol_cnt = 0`, `0 / 2 073 600` pixels non nuls), le spéculaire indirect PS4 est prouvé nul (`I = 0`) sur `menu-temple`, alors que `temple.frag:224` injectait la cubemap viewer `interior_01` sur les 16 sous-meshes de bannières `temple-cloth-banner-single` (`617ebf88`, `!hasBaked`). Ajout du drapeau `disable_env_spec` dans `U2NativeMaterialScalars` (`material_preview.{h,cpp}`), transporté dans `blendUbo.blendColor.w` (`vulkan_temple_renderer.cpp`) et testé à `temple.frag:224`. Sur le framebuffer réel `1920×1080` (`BB_ADR007_TONEMAP=1`, `BB_NATIVE_STATIC_SCENE=1`), **`157 769` pixels** évoluent vs `C120e` (`max_abs_diff = 78`) avec une baisse nette de la MAE sur les pixels modifiés (**`20,411 → 18,270`**, **`-2,141`**), **`Upper_Left_Wall` `14,399 → 13,879` (`-0,520`)**, **`Ceiling_Godrays` `18,032 → 17,709` (`-0,323`)**, `Statue_Center` `16,660 → 16,591`, et plein écran `15,776 → 15,613` (`-0,163`). Validation Khronos (`native-dgeloezg`) : **0 VUID / 0 erreur**, **1245/1245 PASS**, sortie 0 ; natif standard (`native-qt43dhsx`) : **1240/1240 PASS**. Limites : lobe solaire direct (`Hsun` VS, `sat(4 - 0,2*d)`), modulation couleur sommet `617ebf88`, déphasage des 8 bannières et Palier 3 ADR-007 (`#21`) en suite. [Galerie autonome](preuves_avancement/2026-12-05/preuves_avancement.html#c121c-banner-no-envspec) · [PNG Vulkan/SDL](preuves_avancement/2026-12-05/c121c-banner-no-envspec.png) · [Provenance](preuves_avancement/2026-12-05/provenance.json) · [Rapport C121c](C121C_BANNER_SPECULAR_NO_ENVSPEC.md).

## C121a — Vent GPU PS4 `61c3eb5b` sur les drapeaux de prière (`Submesh26`) et retrait du faux `sway` (2026-12-05)

Portage de la loi exacte de vent GPU du vertex shader PS4 `61c3eb5b` (`Submesh26` drapeaux de prière, 4 ondes sinusoïdales + rafales directionnelles `(-7,1,10)/√150`, vitesse `8 m/s`, amplitude `0,20 m`, attaches de corde ancrées à `w = 0`) dans `shaders/temple.vert`, alimentée par `attr4.xyz` (`mesh.vertex_colors`) empaqueté dans `sh[6..8].w` par `prepare_temple_geometry` (`vulkan_temple_renderer.h`), avec retrait du faux balancement générique sur les feuilles skinnées `title-vine-d` (dont le VS PS4 `751f2547` n'a aucun vent GPU). Capture réelle `1920×1080` à `t = 12,38 s` (`BB_ADR007_TONEMAP=1`, horodatage `f880` PS4) : drapeaux en mouvement sans artéfact, feuilles animées purement par squelette, pigeon en vol dans les godrays. Validation Khronos (`native-1wz2f4ic`) : **0 VUID / 0 erreur**, **1244/1244 PASS**, sortie 0 ; natif standard (`native-mnhb41_l`) : **1239/1239 PASS**. Limites : déphasage par instance des 8 bannières et cadencement 60 fps VSync `libSceVideoOut` (`C119`) en suite. [Galerie autonome](preuves_avancement/2026-12-05/preuves_avancement.html#c121a-prayer-flags-wind-t1238) · [PNG Vulkan/SDL](preuves_avancement/2026-12-05/c121a-prayer-flags-wind-t1238.png) · [Provenance](preuves_avancement/2026-12-05/provenance.json) · [Rapport C121a](C121A_PRAYER_FLAGS_WIND.md).

## C120e — Fondu angulaire PS4 des godrays `barndoor` et `skinny-hres` (`0xD27F6F–0xD28095`) (2026-12-05)

Portage data-driven du fondu angulaire exact de `eboot.elf` (`0xD27F6F–0xD28095`, prouvé par l'audit délégué `scratch/c120e_audit_result.md` avec `0` d'erreur sur les 24 quads de `godrays_data.h`) : lecture du flag `0x40000` (`+0x40`) et des seuils `hi = 0,224952` / `lo = 0,069758` (`+0x164/+0x168`) depuis `part-menu.bin` dans `fx_preview.{h,cpp}`, et évaluation dynamique contre `camera_position` dans `vulkan_temple_renderer.cpp`. Sur le framebuffer réel `1920×1080` (`BB_ADR007_TONEMAP=1`, `t = 0`), l'atténuation du plan frontal `Barndoor 1` (`0,600 → 0,1671`, `0,1343` sur œil C33) et de `Barndoor 2` (`0,100 → 0,0491`) réduit **`Ceiling_Godrays` MAE `21,31 → 19,95` (`-1,36`)**, **`Upper_Left_Wall` `19,61 → 17,33` (`-2,28`)**, `Statue_Center` `10,19 → 9,97`, et la **MAE plein écran de `15,42 → 15,10` (`-0,32`)**. Validation Khronos (`native-8k0y0xyu`, `BB_ADR007_TONEMAP=1`) : **0 VUID / 0 erreur**, **1242/1242 PASS**, sortie 0 ; natif standard (`native-94tjj9um`) : **1237/1237 PASS**. Limites : modulation LCG/cosinus des 16 `skinny-hres` et cadencement 60 fps VSync `libSceVideoOut` (`C119`) en suite. [Galerie autonome](preuves_avancement/2026-12-05/preuves_avancement.html#c120e-godrays-fade) · [PNG Vulkan/SDL](preuves_avancement/2026-12-05/c120e-godrays-fade.png) · [Provenance](preuves_avancement/2026-12-05/provenance.json) · [Rapport C120e](C120E_GODRAYS_ANGULAR_FADE.md).

## C120d — Texture de bruit de brouillard PS4 `u2data/data/post/textured-fog-alpha.dds` (`#24 0xe743d3d2`) (2026-12-05)

Readback borné `bb-probe` de `0x1150fa4000` (`512×512 R8G8B8A8Unorm`, `10` mips, `gpu_mod=0`, `mean = 0,7894`, `E[x³] = 0,5018`) prouvant une correspondance **octet pour octet (`1 048 576 / 1 048 576`)** avec `u2data/data/post/textured-fog-alpha.dds`. Ajout du décodeur DDS 32 bits non compressé (`u2_native_DecodeUncompressedDds32` / `u2_native_LoadUncompressedDds32FromFile` dans `texture_preview.{h,cpp}`) et branchement de ses 10 niveaux de mipmap en entrée de `#24` (`0xe743d3d2`) dans `vulkan_temple_renderer.cpp`. Sur le framebuffer réel `1920×1080` (`BB_ADR007_TONEMAP=1`, `t = 0`), la brume dorée derrière la dague (`Behind_Dagger_Mid`) rejoint `bb-probe` : **`Behind_Dagger_Mid` MAE `21,70 → 9,95` (`-11,75`)**, `flags` `(71, 63, 44) → (96, 91, 62)` (réf `(137, 127, 91)`), et la **MAE plein écran recule de `17,05 → 15,42` (`-1,63`)** avec gain sur `Statue_Center`, `Right_Wall` et `Floor_Bottom`. Validation Khronos (`native-w__bqb9p`, `BB_ADR007_TONEMAP=1`) : **0 VUID / 0 erreur**, **1238/1238 PASS**, sortie 0 ; natif standard (`native-bhha8jaf`) : **1233/1233 PASS**. Limites : godrays `Barndoor 1` (`0,600` vs `0,134`, `C120e`) et cadencement 60 fps VSync `libSceVideoOut` (`C119`) en suite. [Galerie autonome](preuves_avancement/2026-12-05/preuves_avancement.html#c120d-fog-noise) · [PNG Vulkan/SDL](preuves_avancement/2026-12-05/c120d-fog-noise.png) · [Provenance](preuves_avancement/2026-12-05/provenance.json) · [Rapport C120d](C120D_FOG_PERLIN_NOISE.md).

## C120c — Portage matériau `g_cDiffuse2` (`f1ef5c58`) et `g_cBlendColor` (`6d84e189`/`56f7ad4c`) (2026-12-05)

Extraction data-driven de `g_cDiffuse2` (`Submesh21`, `(0.4766, 0.4591, 0.4212)`) et `g_cBlendColor` (`Submesh0/25/35`, `(0.2234, 0.2196, 0.2119)`) dans `material_preview.{h,cpp}` et application dans `shaders/temple.frag` (`BlendUniform` étendu à 64 octets) selon la loi exacte `f1ef5c58` / `6d84e189` / `56f7ad4c` prouvée par l'audit `C120b`. Sur le framebuffer réel `1920×1080` (`BB_ADR007_TONEMAP=1`, `t = 0`), le mur haut-gauche `wall_upper_left` (`Submesh21`) passe de `(76, 67, 59)` → **`(40, 34, 26)`** face à `bb-probe` `(28, 35, 31)`, et la **MAE plein écran recule de `18,78 → 18,08` (`-0,70`)** sans régression sur la statue. Validation Khronos (`native-59ebgnfq`, `BB_ADR007_TONEMAP=1`) : **0 VUID / 0 erreur**, **1235/1235 PASS**, sortie 0 ; natif standard (`native-3s9c0tjk`) : **1230/1230 PASS**. Limites : `Behind_Dagger_Mid` (`0x1150fa4000` bruit procédural `#24`, `C120d`), godrays `Barndoor 1` (`0,600` vs `0,134`, `C120e`) et cadencement 60 fps VSync (`C119`) en suite. [Galerie autonome](preuves_avancement/2026-12-05/preuves_avancement.html#c120c-blend-tints) · [PNG Vulkan/SDL](preuves_avancement/2026-12-05/c120c-blend-tints.png) · [Provenance](preuves_avancement/2026-12-05/provenance.json) · [Rapport C120c](C120C_MATERIAL_DIFFUSE2_BLEND_COLOR.md).

## C118e — Re-skinning temps réel des 23 `SimpleActor` (`34` sous-meshes) dans la boucle Vulkan (2026-12-01)

Branchement de l'évaluation temporelle `orbisanim` (`u2_cpp_PackageMgr_EvaluateNativeAnimAtTime`) dans `VulkanTempleSession::render_frame` via `U2NativeAnimatedActorRig` : les **23 `SimpleActor` (`34` sous-meshes)** de `menu-temple` (`14 pigeon-fma`, `8 temple-cloth-banner-single`, `1 title-vine-d`) sont re-skinnés en temps réel à chaque frame (avec cache de matrices par clip, recalcul des tangentes et mise à jour du vertex buffer host-visible pour la scène et les deux cascades d'ombres). Sur la capture réelle `1920×1080` à `t = 1,5 s` (`BB_ADR007_TONEMAP=1`, `BB_NATIVE_CAPTURE_TIME=1.5`, `native-tr346kbt`), **`105 972` pixels** évoluent (`> 3`) dont **`27 330` pixels `> 15`** (`max_diff = 214,7`) par rapport à `t = 0,0 s` (`C118c`), sans artefact ni dégradation géométrique. Validation Khronos (`native-eqnz227p`, `BB_ADR007_TONEMAP=1`) : **0 VUID / 0 erreur**, **1234/1234 PASS**, sortie 0 (`~4,8 ms` GPU) ; natif standard (`native-w9803uci`) : **1229/1229 PASS** (`~27–28 fps`). Limites : skinning CPU avant copie VB (suffisant pour `menu-temple`), Piste B (`Ceiling_Godrays` `+30`, volume `#14 43b8ee5e`, Palier 3 ADR-007 `#21`) en suite. [Galerie autonome](preuves_avancement/2026-12-01/preuves_avancement.html#c118e-realtime-anim-t15) · [PNG Vulkan/SDL](preuves_avancement/2026-12-01/c118e-realtime-anim-t15.png) · [Provenance](preuves_avancement/2026-12-01/provenance.json) · [Rapport C118e](C118E_REALTIME_ANIM_RESKINNING.md).

## C118c — Pose `ANIM` embarquée des 8 bannières `temple-cloth-banner-single` (201 f) et du saule `title-vine-d` (26 f) (2026-12-01)

Décodage et skinning LBS du clip `ANIM` embarqué (frame 0) pour les `SimpleActor` sans `spawn_anim_clip` externe dans `load_level_actors_preview_impl` : les **23/23 `SimpleActor`** de `menu-temple` sont désormais skinnés (`14 pigeon-fma` + `8 temple-cloth-banner-single` 201 frames `0x5C770DDE` + `1 title-vine-d` 26 frames `0xF7766EDF`, `skinned = 23`), donnant aux feuilles leur courbure vent naturelle et aux bannières leurs plis de tissu (`14,52 %` de l'écran mis à jour vs `C118b`, `max_diff = 240`). La **MAE 3×3 normalisée vs `bb-probe` recule de `19,54 → 19,18`** (`Grid[1,2]` `17,57 → 16,22`, `Leaves_BotRight` `17,97 → 16,96`, `Grid[1,0]` `16,64 → 16,33`). Validation Khronos (`native-itd8qzl1`, `BB_ADR007_TONEMAP=1`) : **0 VUID / 0 erreur**, **1231/1231 PASS**, sortie 0 ; natif standard (`native-ddhsfzsa`) : **1226/1226 PASS**. Limites : pose évaluée à la frame 0 (animation temps réel en boucle, sur-éclat `Ceiling_Godrays` `+30` et Palier 3 ADR-007 `#21` en suite). [Galerie autonome](preuves_avancement/2026-12-01/preuves_avancement.html#c118c-banners-willow) · [PNG Vulkan/SDL](preuves_avancement/2026-12-01/c118c-banners-willow.png) · [Provenance](preuves_avancement/2026-12-01/provenance.json) · [Rapport C118c](C118C_EMBEDDED_ANIM_BANNERS_WILLOW.md).

## C118b — Décodeur `orbisanim` multi-frames (`0x060b`..`0x0410`) et 2 pigeons `pigeon-fma` sur la statue (2026-12-01)

Portage des 6 handlers `orbisanim` multi-frames prouvés dans `eboot.elf` (`0x060B` `0xD3B900` bitstream unpack, `0x041B` `0xD3D9B0`/`0xD46700` déquantification 3D, `0x041D` `0xD3DCE0` et `0x041E` `0xD3DF20` exponential map quaternions, `0x040F` `0xD3C540` et `0x0410` `0xD3C6D0` pose out) dans `u2_native_ReadAnimPreviewMulti`, débloquant les **14 clips 816 frames d'`anim-menu.pak`** (`17/17` entrées actives, `hierarchy_hash = 0xFE7679E4`) ainsi que les clips multi-frames de `proto.pak` (`walk`, 31 frames). Activation de `u2_native_LoadLevelActorsPreview` sur `menu-temple` (`23 placements, 34 meshes, 15 textures, skinned = 14`) : les **2 pigeons `pigeon-fma`** apparaissent posés à leur emplacement exact sur la statue (`menu-page-sit` sur la main/sceptre `792 px, max_diff = 209` ; `menu-page-nose` sur le diadème `2 217 px, max_diff = 231`). Validation Khronos (`native-7offhgl2`, `BB_ADR007_TONEMAP=1`) : **0 VUID / 0 erreur**, **1230/1230 PASS**, sortie 0 ; natif standard (`native-o8csqxmi`) : **1225/1225 PASS**. Limites : pose évaluée à la frame 0 (boucle temps réel + clip 201 frames de `temple-cloth-banner-single` en `C118c`). [Galerie autonome](preuves_avancement/2026-12-01/preuves_avancement.html#c118b-pigeons) · [PNG Vulkan/SDL](preuves_avancement/2026-12-01/c118b-pigeons.png) · [Provenance](preuves_avancement/2026-12-01/provenance.json) · [Rapport C118b](C118B_ORBISANIM_MULTIFRAME_PIGEONS.md).

## C117e — Interpolation quadratique `K=5` de `LIGHT_TABLE_1` (`0xd1e630..0xd1f030`) (2026-12-01)

Remplacement de la convention viewer 4 plus proches sondes (`1/d`) dans `PreviewDepthImage::probe_coefficients` par l'algorithme exact de l'ELF PS4 (`0xd1e630..0xd1f030`, mode par défaut `r8d=0`) : sélection des `K+1 = 6` plus proches sondes, rayon `d_max = d_5`, pondération quadratique `w_i = max(0, 1 - d_i/d_max)^2`, normalisation si `sum_w >= 0.001` (+3 tests unitaires dans `u2_engine_tests.cpp`). Sur le framebuffer réel `1920×1080` (`BB_ADR007_TONEMAP=1`, `30,22 %` des pixels mis à jour vs `C117c`), les feuilles `title-vine-d` gagnent en éclat vert émeraude : bas-droite `[1380..1880, 480..950]` `GREEN 61 567 → 70 733 (+14,9 %)`, moyenne `(19,3 ; 35,0 ; 2,2) → (25,2 ; 44,1 ; 3,0)` (+26 % luminance verte), `DARK (<25) 97 094 → 84 097 (-13,4 %)` ; haut-droite `[1250..1880, 0..180]` `GREEN 35 626 → 40 052 (+12,4 %)`, moyenne `(24,4 ; 47,3 ; 3,0)`, `DARK -22,5 %`. Validation Khronos (`native-dd2nrxl6`) : **0 VUID / 0 erreur**, **1228/1228 PASS**, 6 shaders PS4 recompilés actifs, sortie 0 ; natif standard (`native-m3_o4uvb`) : **1223/1223 PASS**. Limites : mode anisotrope `r8d=1` (`K=16`, échelle Y ×2), animation vent / normales G-buffer `#8` et Palier 3 ADR-007 (`#21`) non encore portés. [Galerie autonome](preuves_avancement/2026-12-01/preuves_avancement.html#c117e-light-table-wendland-k5) · [PNG Vulkan/SDL](preuves_avancement/2026-12-01/c117e-light-table-wendland-k5.png) · [Provenance](preuves_avancement/2026-12-01/provenance.json) · [Rapport C117e](C117E_LIGHT_TABLE_WENDLAND_K5.md).

## C117c — Ombre lointaine bakée `id=8.w` (`55af766b`) et synchronisation `temple_frag.inc` (`envSpec` `a3abc74e` actif sur GPU) (2026-11-30)

Branchement de la composante `W` du flux baké `id=8` (`coefficients[4].w`) dans `temple.frag` pour l'ombre solaire lointaine >35–40 m (`mix(farShadowBaked, shadow, shadowFade)`, loi `50411a0b.glsl:379` + `55af766b.glsl:335, 375-377`) avec test GPU HDR dédié à 50 m (`u2_engine_tests.cpp`), et synchronisation de `src/u2_standalone/temple_frag.inc` (resté en version C117a) avec `src/u2_standalone/shaders/temple_frag.inc` (`84d11bba659ba386`), activant enfin sur GPU le retrait de `shSpec` + spéculaire cubemap `interior_01` (`a3abc74e`). Les feuilles de saule `title-vine-d` passent en **vert émeraude vif** : bas-droite `[1380..1880, 480..950]` **`GREEN 1 978` (C117a) → `3 013` (C117b) → `10 233` (C117c, +417 %)**, moyenne `(25,2 ; 44,0 ; 2,9)` (`G/R = 1,75`), `OLIVE 29 306 → 20 798` (-8 508) ; haut-droite `[1250..1880, 0..180]` `GREEN 4 000 → 6 228` (moyenne `(22,8 ; 44,4 ; 3,3)` vs `bb-probe` `(22,1 ; 40,6 ; 17,2)`). Validation Khronos (`native-8733usql`, `BB_ADR007_TONEMAP=1`) : **0 VUID / 0 erreur Khronos**, **1225/1225 PASS**, 6 shaders PS4 recompilés actifs, sortie 0 ; natif standard (`native-dhhxw2wr`) : **1220/1220 PASS**. Limites : pondération `1/d` de `#523` (`0,289` vs `0,455` sur la grille spatiale PS4) et pose vent / normales G-buffer `#8` non encore portées. [Galerie autonome](preuves_avancement/2026-11-30/preuves_avancement.html#c117c-baked-far-shadow-and-envspec) · [PNG Vulkan/SDL](preuves_avancement/2026-11-30/c117c-baked-far-shadow-and-envspec.png) · [Provenance](preuves_avancement/2026-11-30/provenance.json) · [Rapport C117c](C117C_BAKED_FAR_SHADOW_AND_ENVSPEC.md).

## C117b — SH uniforme par draw (`a3abc74e`) et spéculaire cubemap `interior_01` sur `title-vine-d` (2026-11-30)

Alignement du shading des `SimpleActor` sans radiosity bakée (`title-vine-d` et bannières) sur les preuves `bb-probe` (`a3abc74e #600..#611`) : évaluation d'une **SH uniforme par draw** au centre de boîte monde dans `vulkan_temple_renderer.{h,cpp}` (`prepare_temple_geometry(..., &sh_center)`, comme `fd[80..118]` de `a3abc74e` au lieu d'un échantillonnage par sommet qui perdait la sonde `#523` dans le bas des feuilles) et remplacement du repli `shSpec` de `temple.frag` (+ `temple_frag.inc`) par la loi cubemap `5 * envCube * (1 - (1 - min(1, sh))^2) * ssao^3` (`fd[136]=1, fd[134]=0`). Sur les feuilles de saule bas-droite (`[1380..1880, 480..950]`), les pixels verts progressent de **+52 % (`1 978 → 3 006`)**, moyenne `(37,6 ; 45,8 ; 10,4) → (42,6 ; 51,2 ; 12,1)`, les pixels écrasés `< 25` reculent de `23 523 → 20 435` et la MAE 3×3 plein écran vs `bb-probe` passe de `36,83 → 35,67`. Validation Khronos (`native-y2k1w6lc`, `BB_ADR007_TONEMAP=1`) : **0 VUID / 0 erreur Khronos**, **1224/1224 PASS**, 6 shaders PS4 recompilés actifs, sortie 0 ; natif standard (`native-4g45v2ro`) : **1219/1219 PASS**. Limites : le poids `1/d` de `#523` vaut `0,289` vs `0,455` sur la grille spatiale PS4, et la pose vent / normales G-buffer `#8` restent à porter. [Galerie autonome](preuves_avancement/2026-11-30/preuves_avancement.html#c117b-willow-uniform-sh-envspec) · [PNG Vulkan/SDL](preuves_avancement/2026-11-30/c117b-willow-uniform-sh-envspec.png) · [Provenance](preuves_avancement/2026-11-30/provenance.json) · [Rapport C117b](C117B_WILLOW_LEAVES_SHADING.md).

## C117a — Éclairage baké par sommet `id=8` (`0x0a080008`, 13/13 sous-meshes) + 6 shaders PS4 ADR-007 (2026-11-30)

Décodage du flux d’instance `id=8` (`0x0a080008`, `buf[3]`, `R16G16B16A16Float`) dans `geometry_preview.{h,cpp}` pour les **13 sous-meshes** de `menu-temple.pak` (`Submesh14` : 2 348 sommets non nuls conformes à `buf[3]`) et branchement dans `vulkan_temple_renderer.{h,cpp}`, `temple.vert` et `temple.frag` (+ `.inc`) selon la loi `55af766b.glsl` (sans `shSpec`). Les creux de la statue retrouvent un contraste sombre et les murs rouges du fond réapparaissent nettement : **MAE 9 zones vs `bb-probe` `30,86 → 27,30`** (`Médaillon` `70,57,24 → 47,34,13` vs `46,41,23`, `Creux bouche` `61,45,21 → 13,10,6` vs `19,24,20`, `Mur rouge` `26,14,11 → 66,25,16` vs `52,34,26`). Validation Khronos (`native-69s7k_8d`, `BB_ADR007_TONEMAP=1`) : **0 VUID / 0 erreur Khronos**, **1222/1222 PASS**, 6 shaders PS4 recompilés actifs (`#24 → #29` + `#48 → #53`), `zero-readback direct texture active`, sortie 0 ; natif standard (`native-947td4fm`) : **1217/1217 PASS**. Limites : la composante `W` (ombre lointaine >20 m) reste à raccorder ; les feuilles `title-vine-d` conservent leur shader matériau natif en attendant le portage `#21`. [Galerie autonome](preuves_avancement/2026-11-30/preuves_avancement.html#c117a-baked-radiosity-id8) · [PNG Vulkan/SDL](preuves_avancement/2026-11-30/c117a-baked-radiosity-id8.png) · [Provenance](preuves_avancement/2026-11-30/provenance.json) · [Rapport C117a](C117A_BAKED_VERTEX_RADIOSITY.md).

## C116m / ADR-007 Palier 2 — Brouillard PS4 complet `#24` (`0xe743d3d2`, `480×270`) → `#29` (`0x84adaaea`, `1920×1080`) + `#48 → #53` (2026-11-30)

Extraction de `bin.psarc`, recompilation SPIR-V 1.5 par `bbgpu` et branchement du vrai shader PS4 `#24` (`0xe743d3d2`, 1152 octets, table SRT 16 dwords sur `s[12:13]`, 48 dwords C114) en passe `480×270` (`R16G16B16A16_SFLOAT`) pour alimenter `fs_img1` de `#29` (`0x84adaaea`) à la place du masque neutre `1×1` (`m=1.0`). **Six shaders PS4 recompilés** tournent désormais en direct (`#24 → #29` brouillard + `#48 → #51 → #52 → #53 FXAA`). Validation Khronos (`native-sppx0p7i`) : **0 VUID / 0 erreur Khronos**, **1219/1219 PASS**, `ADR-007 PS4 #24 -> #29 fog rendered (480x270 -> 1920x1080)`, `ADR-007 PS4 #48 -> #51 -> #52 -> #53 FXAA rendered (1920x1080)`, `zero-readback direct texture active`, sortie 0 ; natif standard (`native-owiste7r`) : **1214/1214 PASS**. Écart plein écran : **MAE 1,61/255** vs C116l, **1,41/255** vs C116k. Limites : `fs_img1` de `#24` réutilise la texture R8 bruit godrays `512×512` ; les matériaux `#21` (flux baké `id=8` de la statue, feuilles `title-vine-d`) relèvent du Palier 3 ADR-007. [Galerie autonome](preuves_avancement/2026-11-30/preuves_avancement.html#c116m-adr007-ps4-fog-24-29) · [PNG Vulkan/SDL](preuves_avancement/2026-11-30/c116m-adr007-ps4-fog-24-29.png) · [Provenance](preuves_avancement/2026-11-30/provenance.json) · [Rapport C116m](C116M_PS4_FOG_NOISE_PASS.md).

## C116l / ADR-007 Palier 2 — Brouillard plein écran PS4 `#29` (`0x84adaaea`) + `#48 → #53` recompilés `1920×1080` (2026-11-30)

Extraction de `bin.psarc`, recompilation SPIR-V 1.5 par `bbgpu` et branchement du vrai shader PS4 `#29` (`0x84adaaea`, 616 octets, 16 dwords SRT sur `s[12:13]`, 72 dwords C36, blend `ONE / ONE_MINUS_SRC_ALPHA` sur `hdr_target`) sous `BB_ADR007_TONEMAP=1`, avec désactivation du brouillard manuel dans `temple.frag` lorsque `#29` est actif (et repli intact en mode standard). Cinq shaders PS4 recompilés tournent désormais en direct (`#29`, `#48`, `#51`, `#52`, `#53 FXAA`). Validation Khronos (`native-eour4q9b`) : **0 VUID / 0 erreur Khronos**, **1218/1218 PASS**, `ADR-007 PS4 #29 fog rendered (1920x1080)`, `ADR-007 PS4 #48 -> #51 -> #52 -> #53 FXAA rendered (1920x1080)`, `zero-readback direct texture active`, sortie 0 ; standard **1214/1214 PASS**. Écart plein écran vs C116k : **MAE 3,00/255**. Limites : `fs_img1` reçoit un masque neutre 1×1 (`m = 1.0`) en attendant C116m (passe bruit 480×270 PS4 `#24 0xe743d3d2`). [Galerie autonome](preuves_avancement/2026-11-30/preuves_avancement.html#c116l-adr007-ps4-fog-29) · [PNG Vulkan/SDL](preuves_avancement/2026-11-30/c116l-adr007-ps4-fog-29.png) · [Provenance](preuves_avancement/2026-11-30/provenance.json) · [Rapport C116l](C116L_PS4_FOG_PASS.md).

## C116k / ADR-007 Palier 2 — Chaîne post-process PS4 complète `#48 → #51 → #52 → #53 FXAA` recompilée `1920×1080` (2026-11-30)

Remplacement de `fxaa.frag` natif par le vrai shader PS4 `#53` FXAA (`0x749bbec9`, 2436 octets extraits de `bin.psarc`, recompilé SPIR-V 1.5 par `bbgpu` avec SGPRs directs `s[0:7]` T#, `s[8:11]` S#, `s[12:15]` V# 5 dwords, sans table SRT) derrière `#48 → #51 → #52` sous `BB_ADR007_TONEMAP=1` (avec repli automatique vers `post.frag + fxaa.frag`). Activation de `shaderImageGatherExtended` sur les périphériques Vulkan 1.2 (SDL et autonome) et passe `ps4_fxaa_pass` (`LOAD_OP_CLEAR` alpha=1 + masque d'écriture RGB) pour préserver l'opacité de la cible sans modifier le shader PS4. Validation Khronos (`native-4lk0du9b`) : **0 VUID / 0 erreur Khronos**, **1217/1217 PASS**, `ADR-007 PS4 #48 -> #51 -> #52 -> #53 FXAA rendered`, `zero-readback direct texture active`, sortie 0 ; natif standard (`native-a_ecbm0e`) : **1214/1214 PASS**. Écart plein écran : **MAE 0,02/255** vs C116j et **0,25/255** vs `post.frag + fxaa.frag` (`c113c`). Limites : les passes amont (brouillard `0x84adaaea`, flux baké `id=8` de la statue, feuilles `title-vine-d`) restent à porter en ADR-007. [Galerie autonome](preuves_avancement/2026-11-30/preuves_avancement.html#c116k-adr007-ps4-48-51-52-53) · [PNG Vulkan/SDL](preuves_avancement/2026-11-30/c116k-adr007-ps4-48-51-52-53.png) · [Provenance](preuves_avancement/2026-11-30/provenance.json) · [Rapport C116k](C116K_PS4_FXAA_PASS.md).

## C116j / ADR-007 Palier 2 — Chaîne PS4 `#48 → #51 → #52 → FXAA` recompilée en direct `1920×1080` (2026-11-29)

Raccordement des vrais shaders PS4 `#51` (`0x484cdbf5`, conversion gamma 2.2 → sRGB) et `#52` (`0x6bd1e015`, calcul de luma perceptuelle dans alpha pour FXAA `#53`) extraits de `bin.psarc` et recompilés SPIR-V 1.5 par `bbgpu` derrière `#48` (`0x3371ae8d`) sous `BB_ADR007_TONEMAP=1` (avec repli automatique vers `post.frag`). Le voile gris dans les noirs disparaît et FXAA reçoit de nouveau sa luma : l'écart plein écran `1920×1080` vs `post.frag` (`c113c`) chute de **4,38 → 0,24 / 255**. Validation Khronos (`native-nvrz4m4n`) : **0 VUID / 0 erreur Khronos**, **1216/1216 PASS**, `ADR-007 PS4 #48 -> #51 -> #52 -> FXAA rendered`, `zero-readback direct texture active`, sortie 0. Limites : les écarts restants vs `bb-probe` sur la statue (flux baké `id=8`), les feuilles (`title-vine-d`, `#21`) et le brouillard (`0x84adaaea`) proviennent des passes amont. [Galerie autonome](preuves_avancement/2026-11-29/preuves_avancement.html#c116j-adr007-ps4-48-51-52) · [PNG Vulkan/SDL](preuves_avancement/2026-11-29/c116j-adr007-ps4-48-51-52.png) · [Provenance](preuves_avancement/2026-11-29/provenance.json) · [Rapport C116j](C116J_PS4_GAMMA_LUMA.md).

## C116i / ADR-007 Palier 1 — Passe `#48` (`0x3371ae8d`) PS4 recompilée en direct `1920×1080` (2026-11-29)

Branchement du vrai shader PS4 `#48` (`0x3371ae8d`, 1484 octets extraits de `bin.psarc`, recompilé en 4213 mots SPIR-V 1.5 par `bbgpu`) dans la passe post-process réelle (`1920×1080`, opt-in `BB_ADR007_TONEMAP=1` avec fallback `post.frag`) sur le périphérique Vulkan 1.2 de présentation SDL : HDR (`fs_img0`), DoF flouté (`fs_img1`), CoC via vue swizzlée `dof_a.a` (`fs_img2`), bloom `120×67` (`fs_img3`), exposition temps réel (`ssbo_2`) et constantes C36 (`ssbo_1`, `flags = 7` : bloom cubique + DoF + exposition + tonemap filmique + gamma 1/2.2). Premier framebuffer `1920×1080` temps réel (`~2,15 ms` GPU, texture directe sans readback) avec **0 VUID Khronos**, **1214/1214 PASS** en opt-in (`native-4r8z_539`) comme en standard (`native-09x7oxxx`), et **MAE plein écran 4,38/255** vs `post.frag` (`c113c`). Limites : `#48` écrit en gamma 1/2.2 avec `alpha = 0` (la passe `#51` sRGB + luma FXAA et le brouillard ciel `#29` `0x84adaaea` relèvent du Palier 2 ADR-007) et dépend encore du fichier local `scratch/c116d_3371ae8d_srt.bin` pour les métadonnées SRT sans adresses GPU. [Galerie autonome](preuves_avancement/2026-11-29/preuves_avancement.html#c116i-adr007-ps4-tonemap) · [PNG Vulkan/SDL](preuves_avancement/2026-11-29/c116i-adr007-ps4-tonemap.png) · [Provenance](preuves_avancement/2026-11-29/provenance.json) · [Rapport C116i](C116I_PS4_TONEMAP_LIVE_PASS.md).

## C113c — Mélange 2 couches par sommet (`id=4`, `0x0a080004`) selon `55af766b.glsl` (2026-11-29)

Décodage du flux vertex `id=4` (`0x0a080004`, `half4`) dans `geometry_preview.{h,cpp}` et branchement dans `vulkan_temple_renderer.h`, `temple.vert` et `temple.frag` (+ `.inc`) avec la loi exacte `blend-color-bump-specular.fx` de `55af766b.glsl` (`blendW = 1 - clamp((blendMask.g - ((1 + 2·s)·vtxBlend - 2·s)) / (2·s), 0, 1)`). Sur `menu-temple`, la patine sombre de la statue et le mur rouge derrière le bras réapparaissent : écart RGB moyen sur 14 zones **26,53 → 22,61** (`Bras doré` `(93,71,38) → (68,51,29)` vs `(64,52,29)`, `Médaillon` `(114,95,44) → (70,57,24)` vs `(45,40,22)`, `Front` `(166,197,167) → (159,190,161)` vs `(134,165,147)`), 7 points d’audit `32,90 → 33,17` (`Pierre turquoise` `(16,39,27)` vs `(21,40,31)`). Validation native **1214/1214** (sortie `0`), hybride **SelfTest 887**, **831 détours**, **1177/1177** (`[PASS]`). Limite : les flux d’éclairage baké par sommet (`ssbo_3/5/6` de `50411a0b.glsl`) restent à localiser dans `menu-temple.pak`. [Galerie autonome](preuves_avancement/2026-11-29/preuves_avancement.html#c113c-menu-root) · [PNG Vulkan/SDL](preuves_avancement/2026-11-29/c113c-menu-root.png) · [Provenance](preuves_avancement/2026-11-29/provenance.json) · [Rapport C113](C113_MENU_TEMPLE_STATIC_SHADOWS.md).

## C113b — Passe d’ombres Vulkan alignée sur `bb-probe` passe `#11` (`VK_CULL_MODE_BACK_BIT`, `depthBiasEnable = VK_FALSE`) (2026-11-29)

Suite à l’ablation A/B/C/D contre `bb-probe` (`f888`), suppression du `depthBias` matériel redondant et passage en `VK_CULL_MODE_BACK_BIT` dans `src/u2_standalone/vulkan_temple_renderer.cpp` (`temple.frag` appliquant déjà le biais de pente côté receveur). Le `dz` au front passe de `-0,144 m` à `+0,001 m`, la visibilité 9×9 du médaillon passe de `[0,907 ; 0,955]` à `[0,502 ; 0,635]` (réf. `bb-probe f888` : `0,529`), sans acné d’ombre sur le framebuffer réel. Validation native **1213/1213** (sortie `0`). Limite : l’écart d’azimut de `2,67°` au bras et la luminosité résiduelle de la statue (shading/IBL/exposition) restent à traiter. [Galerie autonome](preuves_avancement/2026-11-29/preuves_avancement.html#c113b-menu-root) · [PNG Vulkan/SDL](preuves_avancement/2026-11-29/c113b-menu-root.png) · [Provenance](preuves_avancement/2026-11-29/provenance.json) · [Rapport C113](C113_MENU_TEMPLE_STATIC_SHADOWS.md).

## C115j — Readback GPU PS4 (`0x11418b..0x1149b0`), vrai soleil `(89.14, 69.86, 46.22)`, SSAO `[0.60, 1.0]` et brouillard calibré (2026-11-28)

Le readback GPU sur `bb-probe` (`scratch/c115j_gpu_readback.log`) prouve que les 3 tampons écran indirects PS4 (`0x11418b0000`, `0x11428b0000`, `0x11458f0000`) valent `0` en RGB partout, que le SSAO réel est dans `[0.65, 0.94]`, que la statue reçoit le soleil direct (`shadow = 1.0 / 0.71 / 0.63`) à `(89.139, 69.8635, 46.2246)` et que le brouillard `#25` ajoute `+0.85, +0.88, +0.51` sur les drapeaux du fond. Alignement dans `temple.frag` (+ `temple_frag.inc`), `ssao.frag` (+ `ssao_frag.inc`) et `u2_engine_tests.cpp` : écart RGB moyen **30,2 → 27,4** sur 14 zones et **38,8 → 32,9** sur les 7 points d’audit (statue dorée, turquoise `(18,47,32)` vs `(21,40,31)`, main `(53,46,33)` vs `(58,47,33)`, feuilles et lianes alignées). Validation native **1209/1209** (code `0`), hybride 15 s **SelfTest 887** et **EngineTest 831 DC + 1177/1177**. [Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115j-menu-root) · [PNG Vulkan/SDL](preuves_avancement/2026-11-28/c115j-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json).

## C115i — Réflexions, soleil, godrays et bloom du `menu-temple` (2026-11-28)

L’écart RGB absolu moyen passe de **42,4 à 30,2** sur 14 zones et de **54,3 à 38,8** sur les 7 points de l’audit. Le faisceau devant le plafond se rapproche de la référence, le front de la statue devient trop sombre. Validation native **1209/1209**, hybride **SelfTest 887** et **EngineTest 831 DC + 1177/1177**. [Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115i-menu-root) · [PNG Vulkan/SDL](preuves_avancement/2026-11-28/c115i-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Mesures C115i](../scratch/c115i_result.md).

## C115h — Audit `#14 43b8ee5e` / `8bfd9667` : `prop.b` (`ao`) réservé au spéculaire sur `menu-temple` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115h-menu-root) · [PNG réel `C115h`](preuves_avancement/2026-11-28/c115h-menu-root.png) · [PNG réel `C115g`](preuves_avancement/2026-11-28/c115g-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json).

L'audit `C115h` (`scratch/c115h_audit_result.md`) et la trace `BB_TRACE_SHADER=8bfd9667` ont établi que `#14 43b8ee5e` est une passe de volumes de réflexion (0 lumière dynamique cachée), que nos 33 meshes + les 2 pigeons `pigeon-fma` représentent 100 % des 214 776 indices des 35 draws opaques `#21`, et que `prop.b` (`ao`) dans `55af766b`/`8bfd9667`/`a3abc74e` module uniquement le spéculaire (jamais le diffus SH). Retrait de `ao *` sur `totalLight` dans `temple.frag` (+ `temple_frag.inc`) : mur haut gauche `(20,18,15)` → `(26,24,20)` (vs `(24,31,27)` `bb-probe`), front statue `(124,159,125)` (vs `(134,165,147)`). Natif **1206/1206** (sortie 0) ; hybride **SelfTest 887**, **EngineTest 831 DC + 1177/1177**. Suite : `C116` (2 pigeons `pigeon-fma` + animations feuilles et drapeaux).

## C115g — Cascades d'ombres `min(near, far)`, recalibrage éclairage/IBL (`55af766b` sous `E = 1.0369`) et seuil bloom `1.15` sur `menu-temple` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115g-menu-root) · [PNG réel `C115g`](preuves_avancement/2026-11-28/c115g-menu-root.png) · [PNG réel `C115f`](preuves_avancement/2026-11-28/c115f-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C115g](C115G_MENU_TEMPLE_LIGHTING_SHADOWS_BLOOM.md).

Suite à l'audit 14 zones `C115f` vs `bb-probe`, implémentation via Codex (`gpt-6.2-sol`) dans `temple.frag` (+ `temple_frag.inc`), `vulkan_temple_renderer.cpp` et `u2_engine_tests.cpp` : combinaison `min(nearShadow, farShadow)` des deux cascades d'ombres, recalibrage éclairage/IBL pour `E = 1.0369` (`directSun 1.65`, `zenith 0.85`, `SSAO SH 0.45`, `envCube 0.85`, spéculaire `0.22`) et relèvement du seuil bloom `0.65 → 1.15`. Le front de la statue passe de `(55,86,65)` à `(122,156,122)` (vs `(134,165,147)` sur `bb-probe`) et les rosettes du plafond redescendent de `(154,145,125)` à `(98,90,74)` (vs `(73,74,60)`). Natif **1206/1206** (sortie 0) ; hybride 15 s **SelfTest 887**, **EngineTest 831 DC + 1177/1177**. Suite : `C116` (animations feuilles, drapeaux de prière & pigeons `SimpleActor`).

## C115f — Transfert sRGB `#48 → #51`, rayon brouillard `#24` (`forward = 1`) et passe godrays demi-résolution `#27/#28` (`0xb4fa3a82`) sur `menu-temple` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115f-menu-root) · [PNG réel `C115f`](preuves_avancement/2026-11-28/c115f-menu-root.png) · [PNG réel `C115e`](preuves_avancement/2026-11-28/c115e-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C115f](C115F_MENU_TEMPLE_SRGB_FOG_GODRAYS_RESOLVE.md).

Après capture stabilisée de `#48 0x3371ae8d` confirmant l'inactivité de la LUT 3D (`C[76] = 0`), audit et implémentation via Codex (`gpt-6.2-sol`) : portage du transfert sRGB `#48 → #51` dans `post.frag` (avec luma perceptuelle sRGB préservée pour FXAA 3.11), correction du rayon brouillard `#24` à composante avant unitaire (`toFrag / z`) dans `temple.frag`, et séparation de la passe godrays `#27` en `960×540` (`godrays_half`) suivie de la recomposition guidée par la profondeur `#28 0xb4fa3a82` (`godrays_resolve.frag` + `vulkan_temple_renderer.cpp`). Natif **1205/1205** (sortie 0, exposition `1.0369`) ; hybride 15 s **SelfTest 887**, **EngineTest 831 DC + 1177/1177**. Suite : `C116` (animations feuilles, drapeaux de prière & pigeons `SimpleActor`).

## C115e — Exposition PS4 `#40 04f81a8f` (`E = 1.03694546`), ciel prémultiplié `post.frag` et spéculaire solaire `* ndotl` sur `menu-temple` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115e-menu-root) · [PNG réel `C115e`](preuves_avancement/2026-11-28/c115e-menu-root.png) · [PNG réel `C115d`](preuves_avancement/2026-11-28/c115d-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C115e](C115E_MENU_TEMPLE_EXPOSURE_SPECULAR.md).

Audit et implémentation via Codex (`gpt-6.2-sol`) après capture bornée de `#40 04f81a8f` sur `bb-probe.exe` prouvant que `menu-temple` utilise le mode manuel (`B0[28] = 0x80000000`, `B0[5] = 0.0523400009` → `E = exp2(0.0523400009) = 1.03694546`, exact à 8 décimales avec `C38`). Portage de `u2_native_EvaluatePs4Exposure` dans `vulkan_temple_renderer.{h,cpp}`, correction de la composition prémultipliée ciel `sky_rgb + col * (1 - alpha)` dans `post.frag`, et pondération par `ndotl` sans plancher `8.0` (`max(1e-4, 1024*S²)`) du lobe spéculaire solaire dans `temple.frag` (`0xa3abc74e`). Natif **1200/1200** (sortie 0, exposition `1.0369`) ; hybride 15 s **SelfTest 887**, **EngineTest 831 DC + 1174/1174**. Suite : `C116` (animations feuilles, drapeaux de prière & pigeons `SimpleActor`).

## C115d — Géométrie des godrays `barndoor` / `skinny-hres` (`part-menu.bin`) et clamp RGB `godrays.frag` sur `menu-temple` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115d-menu-root) · [PNG réel `C115d`](preuves_avancement/2026-11-28/c115d-menu-root.png) · [PNG réel `C115c`](preuves_avancement/2026-11-28/c115c-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C115d](C115D_MENU_TEMPLE_GODRAY_GEOMETRY.md).

Audit et implémentation via Codex (`gpt-6.2-sol`) : décodage atomique depuis `part-menu.bin` des 4 décalages signés `barndoor` `(0,-1.2), (-1.2,0), (0,+1.2), (+1.2,0)` (4 plans larges `8,5 m` croisés au lieu de la boîte `8,5 × 2,4`) et des bornes `skinny-hres` `[9, 12]` ancrés au spawner (`top = 0`, `bottom = 10,5` au lieu de `[-2, +8,8]`) dans `fx_preview.{h,cpp}`, plus clamp `max(vec3(0.0), ...)` dans `godrays.frag` (`shaders/godrays_frag.inc`). Les faisceaux descendent désormais derrière la dague phurba et l'auto-exposition adaptative baisse de `1.71` à `1.23` (vs `1.0369` sur `bb-probe`). Natif **1192/1192** (sortie 0) ; hybride 15 s **SelfTest 887**, **EngineTest 831 DC + 1167/1167**. Suite : `C115e` (exposition/SH fond), puis `C116` (animations).

## C115c — Translucidité RGB PS4 `8bfd9667.glsl` (`D · (1 + b · C · T)`, `BlendUniform` 32 B) sur `menu-temple` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115c-menu-root) · [PNG réel `C115c`](preuves_avancement/2026-11-28/c115c-menu-root.png) · [PNG réel `C115b`](preuves_avancement/2026-11-28/c115b-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C115c](C115C_MENU_TEMPLE_TRANSLUCENCY_RGB.md).

Audit et implémentation via Codex : conservation du vecteur RGB `g_cTranslucencyColor_fTranslucencyScale` (`C * T`) dans `material_preview.{h,cpp}`, `temple_preview.h`, `vulkan_temple_renderer.{h,cpp}` (`BlendUniform` étendu à 32 octets, push constants maintenus à 128 octets) et portage de la loi solaire `D * (1 + backFace * C * T)` de `8bfd9667.glsl` dans `temple.frag` sans annulation du direct sur face arrière ni override arbitraire sur `title-vine-d` ou `temple-cloth-banner-single`. Natif **1182/1182** (sortie 0) ; hybride 10 s **SelfTest 887**, **EngineTest 831 DC + 1157/1157**. Suite : `C115d` (godrays/poussière), `C115e` (exposition/SH fond), puis `C116` (animations).

## C115b — Profondeur de champ PS4 `480×270` (`0x4c610459` / `0x435d0016` / `0xb1032a3f` → `0x3371ae8d`) et Bloom cubique B-spline (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115b-menu-root) · [PNG réel `C115b`](preuves_avancement/2026-11-28/c115b-menu-root.png) · [PNG réel `C115`](preuves_avancement/2026-11-28/c115-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C115b](C115B_MENU_TEMPLE_DOF_CUBIC_BLOOM.md).

Portage exact des constantes `ssbo_1[94..105]` capturées en `C36` dans `dof.frag` (`480×270` downsample prémultiplié + flou 9 taps RGBA), `post.frag` (composition DoF `0x3371ae8d` + bloom cubique B-spline 4 taps) et `vulkan_temple_renderer.cpp`. Les rosettes du plafond, les drapeaux et lianes du fond (`z > 10 m`) et les feuilles très proches (`z < 4,1 m`) reçoivent le flou cinématique PS4 tandis que la statue et la dague restent nettes (`~2,1–2,4 ms` GPU/frame). Natif **1167/1167** (sortie 0) ; hybride 10 s **SelfTest 887**, **EngineTest 831 DC + 1144/1144**. Suite : `C115c` (translucidité/éclairage drapeaux, lianes & feuilles), `C115d` (godrays/poussière), `C115e` (exposition/SH), puis `C116` (animations).

## C115 — Godrays temps réel descendant du plafond (`ray_dir = +Z`, bruit volumétrique animé) sur `menu-temple` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115-menu-root) · [PNG réel `C115`](preuves_avancement/2026-11-28/c115-menu-root.png) · [PNG réel `C114`](preuves_avancement/2026-11-28/c114-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C115](C115_MENU_TEMPLE_GODRAYS.md).

Correction du signe de `ray_dir` dans `u2_native_BuildGodrayQuads` (`fx_preview.cpp` : `quat_rotate(q, {0, 0, 1})` au lieu de `{0, 0, -1}` qui projetait les 24 faisceaux 16 m vers le ciel depuis `C54`), alignant exactement les 24 quads sur la direction PS4 `(+0.087, -0.962, -0.258)` avec le défilement temps réel du bruit volumétrique `godrays.vert` (`noise_time` actif même en caméra statique `C112`). Les faisceaux diagonaux redescendent du plafond derrière `UNCHARTED 2` (`bg_upper_beam` passe de `(35, 34, 20)` à `(67, 62, 48)` vs `(83, 76, 54)` sur `bb-probe`) et l'auto-exposition adaptative redescend naturellement de `3.00` à `1.71`. Natif **1166/1166** (sortie 0) ; hybride 10 s **SelfTest 887**, **EngineTest 831 DC + 1144/1144**. Suite : `C116` (animations feuilles, drapeaux de prière & pigeons `SimpleActor`).

## C114 — Brouillard de fond volumétrique PS4 `0xe743d3d2` (`V0[43] = 6.0`, triplanaire `m = 6·noise + 1`) sur `menu-temple` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c114-menu-root) · [PNG réel `C114`](preuves_avancement/2026-11-28/c114-menu-root.png) · [PNG réel `C113`](preuves_avancement/2026-11-28/c113-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C114](C114_MENU_TEMPLE_BACKGROUND_FOG.md).

Capture diagnostique bornée des 48 dwords de `PS 0xe743d3d2` (draw 81, `V0[43] = 6.0`, échelles `(1/84, 1/59, 1/63)` et `(0.0549, 0.0541, 0.0529)`, distance `40.0`) et remplacement du raymarch shadow-map erroné `C56` (`mix(0.35, 1.0, ...)`) dans `temple.frag` + `vulkan_temple_renderer.cpp` (`g_tFogNoise` au `binding 13`, texture bruit `512×512 R8 UNORM` de `chunk-21-tstrm-1`). Le fond du temple retrouve le voile atmosphérique doré-olive de `bb-probe` (`(118,122,79)` vs `(117,117,79)` au centre/drapeaux, `(87,87,55)` vs `(77,78,47)` en bas). Natif **1165/1165** (sortie 0) ; hybride 10 s **SelfTest 887**, **EngineTest 831 DC + 1143/1143**. Limite : offsets de bruit figés aux constantes capturées ; suite `C115` (godrays du plafond) et `C116` (animations feuilles/drapeaux/pigeons).

## C113 — Ombres statiques rapprochées (`g_tShadowMapNear`) et occlusion PS4 `0x55af766b` (`ao` & `occ³`) sur `menu-temple` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c113-menu-root) · [PNG réel `C113`](preuves_avancement/2026-11-28/c113-menu-root.png) · [PNG réel `C112d`](preuves_avancement/2026-11-28/c112d-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C113](C113_MENU_TEMPLE_STATIC_SHADOWS.md).

Ajout d'une cascade d'ombres rapprochée `g_tShadowMapNear` (`2048×2048`, `R_near = 5,5 m`, `D_near = 18 m`, centrée devant `menu-camera-1`, biais resserré `max(0.0012*(1 - frontSunDot), 0.00025)`) dans `vulkan_temple_renderer.cpp` et portage des lois d'occlusion du pixel shader PS4 `0x55af766b` (`ao * mix(0.25, 1.0, ssao)` sur le diffus, `envOcc = specOcc³` + `ao` sur le spéculaire IBL/soleil, suppression des planchers artificiels sur le diffus solaire et la translucidité des feuilles) dans `temple.vert`/`temple.frag`. Les creux du bronze (yeux, bouche, narines), l'ombre portée sur la dague phurba et les feuilles au premier plan gagnent nettement en relief. Natif **1164/1164** (sortie 0) ; hybride 10 s **SelfTest 887**, **EngineTest 831 DC + 1143/1143**. Limite : auto-exposition adaptative `C52` montant à `~2.85–3.00` vs `E = 1.03694546` dans `bb-probe` ; suite `C114..C116` (brouillard, godrays, animations).

## C112d — `Font::Load` `xadvance + 1` (`0x00CC22C4`) : texte légal `PAGE_ROOT_MAIN` exact sur 3 lignes (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c112d-menu-root) · [PNG réel `C112d`](preuves_avancement/2026-11-28/c112d-menu-root.png) · [PNG réel `C112c`](preuves_avancement/2026-11-28/c112c-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C112/b/c/d](C112_MENU_TEMPLE_STATIC_CAMERA.md).

Portage de `Font::Load` (`0x00CC1E4C` + `0x00CC22C4` : `glyph.advance = xadvance + 1`) dans `font_preview.cpp` : le texte légal `MENU_LEGAL_COPYRIGHT` en bas de `PAGE_ROOT_MAIN` se découpe exactement sur **3 lignes** mot pour mot comme `bb-probe` (`...Published by Sony Computer` / `Entertainment Europe... All` / `rights reserved.`), et la largeur de `"Appuyer sur (X) pour commencer"` correspond exactement à `reference-titre-hybride-2026-11-11.png`. Natif **1163/1163** (sortie 0) ; hybride 10 s **SelfTest 887**, **EngineTest 831 DC + 1143/1143**. Suite : `C113..C116` (ombres, brouillard, godrays, animations).

## C112c — Alignement `PAGE_ROOT_MAIN` (`PlaceControls 480/610`, icône `(X)` `1.0×` et copyright ELF) (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c112c-menu-root) · [PNG réel `C112c`](preuves_avancement/2026-11-28/c112c-menu-root.png) · [PNG réel `C112b`](preuves_avancement/2026-11-28/c112b-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C112/b/c](C112_MENU_TEMPLE_STATIC_CAMERA.md).

Portage des trois constantes ELF exactes sur `PAGE_ROOT_MAIN` : `PlaceControls` (`0x005A2E65` : `480/610` au lieu de `469.5/649.5`, abaissant `"Appuyer sur (X) pour commencer"` de `16 px` en 1080p pour l'aligner exactement sur la pointe de la dague phurba), échelle des icônes `symbol3.fnt` (`0x00CCC438` : `scale` texte × `1.0f` sans `1.15f`, ramenant `(X)` à la taille exacte de `bb-probe`), et style du bloc légal (`0x005A4272` : `copyright_bottom_y = 640.0f`, `step = copyright_height`, alpha `0.65`, ombre `2.0`, espaces d'origine préservés). Natif **1162/1162** (sortie 0) ; hybride 10 s **SelfTest 887**, **EngineTest 831 DC + 1142/1142**. Limite : le passage sur 3 lignes du copyright (`~4 %` d'avance horizontale `main.fnt`) reste en backlog UI ; série arrière-plan `C113..C116` à suivre.

## C112b — Spawner caméra actif `menu-camera-1` (`menu-temple-ingame10.pak`, FOV `75°`) aligné au pixel près sur `bb-probe` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c112b-menu-root) · [PNG réel `C112b`](preuves_avancement/2026-11-28/c112b-menu-root.png) · [PNG réel `C112`](preuves_avancement/2026-11-28/c112-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C112/C112b](C112_MENU_TEMPLE_STATIC_CAMERA.md).

Ajout de `u2_native_LoadLevelSpawnerCamera` dans `package_manager.{h,cpp}` lisant le spawner caméra `menu-camera-1` (`0x738BF818`, `(-78.266701, 26.894699, -29.700500)`, quaternion `(-0.220124, 0.228867, 0.053213, 0.946749)`, propriété FOV `0x6FBD6D25 = 75.0°`) depuis `menu-temple-ingame10.pak` `SPAWNER_GROUP`, avec repli conservé sur `CAMERA_TABLE_1 |_cam_start_1`. Corrige l'écart résiduel de `13,8 cm` latéral et `+0,81°` de pitch constaté sur la statue dans `C112` : correspondance `≤ 3×10⁻⁷` avec `bb-probe` (`diag_projection_final.bin`) et alignement au pixel près de la statue, de la dague phurba, de la main basse, du plafond et des lianes sur `reference-titre-hybride-2026-11-11.png`. Natif **1161/1161** (sortie 0) ; hybride 10 s **SelfTest 887**, **EngineTest 831 DC + 1141/1141**. Limite : ombres (`C113`), brouillard (`C114`), godrays animés (`C115`) et animations de scène (`C116`) à porter ensuite.

## C112 — Caméra `menu-temple` statique par défaut sur la pose exacte `CAMERA_TABLE_1` / `bb-probe` (2026-11-28), validée

[Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c112-menu-root) · [PNG réel](preuves_avancement/2026-11-28/c112-menu-root.png) · [Provenance](preuves_avancement/2026-11-28/provenance.json) · [Rapport C112](C112_MENU_TEMPLE_STATIC_CAMERA.md).

Verrouillage par défaut de la caméra `menu-temple` en mode statique (`temple_resolve_static_camera = true` sauf `BB_NATIVE_STATIC_CAMERA=0`) dans `temple_preview.h` : suppression de la respiration synthétique viewer (`±25 cm` X, `±15 cm` Y, `±0.015 rad` yaw) qui créait une forte parallaxe sur la statue à `1,5 m`. La pose `CAMERA_TABLE_1` (`|_cam_start_1`, `(-78.384804, 26.898600, -29.629000)`) et la projection `RenderCamera` (`zoom = 1.303225398`, `near = 0.24`, `far = 5000`) correspondent aux constantes GPU capturées de `bb-probe` (`c27-vs-constants-table.md`, écart `2.7e-5 m`) et alignent la statue, la dague phurba, la main tenant l'encensoir, le plafond et les lianes au pixel près sur `reference-titre-hybride-2026-11-11.png`. Natif **1159/1159** (sortie 0) ; hybride 12 s **SelfTest 887**, **EngineTest 831 DC + 1139/1139**. Limite : ombres (`C113`), brouillard (`C114`), godrays animés (`C115`) et animations de scène (`C116`) à porter ensuite.

## C111 — Cadrage du logo `UNCHARTED 2` (`y = 80`), prompts ancrés sur `page_box_rect`, couleurs `GetTextStyleById` et ombres verticales de la police (2026-11-25), validée

[Galerie autonome](preuves_avancement/2026-11-25/preuves_avancement.html#c111-menu-profile) · [PNG `PAGE_PROFILE`](preuves_avancement/2026-11-25/c111-menu-profile.png) · [PNG `PAGE_ROOT_MAIN`](preuves_avancement/2026-11-25/c111-menu-root.png) · [Provenance](preuves_avancement/2026-11-25/provenance.json) · [Rapport C111](C111_MENU_TYPOGRAPHY_LOGO_PROMPTS.md).

Portage exact des règles ELF de typographie et de cadrage dans `menu_preview.{h,cpp}` et `title_preview.h` : `logo_rect = {128, 80, 1024, 256}` (`0x005BE953` `+80.0f` au lieu de `25.0f`, aligné au pixel près sur `reference-titre-hybride-2026-11-11.png`), `prompts_rect` calculé depuis `page_box_rect` (`B`) et non `panel_rect` (`0x005A50E0..0x005A514F`, abaissant `(X) SÉLECTIONNER` et `(O) RETOUR` à `B.bottom + 15 = 611` en 720p sous le liseré inférieur du bandeau), styles `MenuControl::GetSelectedStyle` (`0x0057ACB0` → `0x6DA14938` blanc pur `{1,1,1,1}`, ombre `3.0f`) et `GetUnselectedStyle` (`0x0057AD30` → `0x0CFEEAFC` bronze ambré `{0.6560, 0.4621, 0.2752, 0.7451}`, ombre `0.0f`), styles d'en-têtes `MenuLabelControl` (`0x0057C150`) et de titres de pages (`0x8736FC45` / `0x63DF88E4`), et modèle d'ombre purement vertical `MenuDrawer::DrawMeasuredDrawable` (`0x005B580E..0x005B585E` : `dx = 0`, `dy = int(d + 0.5f)`, alpha `<= 50 %` avec `dark_mul` et coupure `d <= 0.001f`). Natif **1157/1157** (sortie 0) ; hybride 12 s **SelfTest 887**, **EngineTest 831 DC + 1137/1137**. Limite : seuil SDF GPU PS4 (`0.0f`/`0.85f`) non applicable au rendu bitmap RGBA2D SDL ; prompts clavier `[SPACE]`/`[C]` non encore portés.

## C110 — `MenuDrawer::DrawBox` intégral (13/13 familles), textures `hud.pak` (`paper-grime` & `paint-strip-thin`) et alignement gauche des boutons sur `PAGE_PROFILE` (2026-11-25), validée

[Galerie autonome](preuves_avancement/2026-11-25/preuves_avancement.html#c110-menu-profile) · [PNG réel](preuves_avancement/2026-11-25/c110-menu-profile.png) · [Provenance](preuves_avancement/2026-11-25/provenance.json) · [Rapport C110](C110_COMPLETE_DRAWBOX_HUD_CARDS.md).

Portage intégral des 13/13 familles de `MenuDrawer::DrawBox` (`0x005B8710..0x005BB800`) et de l'enveloppe trapézoïdale horizontale `0x005B7140` dans `menu_preview.{h,cpp}` et `title_preview.h` : chargement borné depuis `hud.pak` de `paper-grime` (`512×512`, `white-color.tga` `2×2` BC1 + `paper-grime.tga` BC4) et `paint-strip-thin` (`2048×32` BC1 + BC1), padding exact `B = panel + (0,-10,0,+20)` et `C = Q + (-25,-10,+50,+20)` élargissant les 3 sous-cadres peints, ombre portée 8 quads (`0x005B7F60`) et biseau intérieur (`0x005B78C0`) autour du cadre central, bandes pinceau or-sable `0x73B75F68` haut/bas, et alignement à gauche des 6 boutons de `PAGE_PROFILE` (`MenuButtonControl` `0x0057D999`, `(subtype >> 1) & 1 == 0`). Natif **1148/1148** (sortie 0) ; hybride 12 s **SelfTest 887**, **EngineTest 831 DC + 1128/1128**. Limite : `anim_phase` fixé à `0.0f` à l'état stabilisé et basculement dynamique des prompts clavier `[SPACE]`/`[C]` non encore porté.

## C109 — Sauvegarde authentifiée `SAVEDATA020`, photo Polaroid du chapitre et ruban `Par effraction` sur `PAGE_PROFILE` (2026-11-24), validée

[Galerie autonome](preuves_avancement/2026-11-24/preuves_avancement.html#c109-menu-profile) · [PNG réel](preuves_avancement/2026-11-24/c109-menu-profile.png) · [Provenance](preuves_avancement/2026-11-24/provenance.json) · [Rapport C109](C109_SAVEDATA_CHAPTER_BADGE_THUMBNAIL.md).

Déchiffrement authentifié C++23 de `SAVEDATA020/USR-DATA` (`0xEA82` Blowfish-ECB + HMAC-SHA1 + CRC32 → `0xE498E69A = 0x2FF8A153`), parcours inverse de `tasks.bin` + `3.common` (`museum-steam` → `"Par effraction "`, `count = 2` → `drawable 0x2B` = cellule `1` de `shot-chapters.tga` `2048×8192` + `shot-frame.tga` dans `menu.pak`), réservation `PlaceControls` élargissant le sous-cadre gauche pour afficher la photo Polaroid du musée d'Istanbul et ruban hexagonal noir ombré `kind 12` (`0x005BEBE2`) à côté de `Continuer`. Natif **1134/1134** (sortie 0) ; hybride 12 s **SelfTest 887**, **EngineTest 831 DC + 1114/1114**. Limite : basculement dynamique des prompts clavier `[SPACE]`/`[C]` non encore porté.

## C108 — Menu `PAGE_PROFILE` à 2 colonnes, titre conditionnel `datasource 34` et `DrawBox` 3 sous-cadres (2026-11-23), validée

[Galerie autonome](preuves_avancement/2026-11-23/preuves_avancement.html#c108-menu-profile) · [PNG réel](preuves_avancement/2026-11-23/c108-menu-profile.png) · [Provenance](preuves_avancement/2026-11-23/provenance.json) · [Rapport C108](C108_MENU_COLUMNS_DRAWBOX.md).

Portage des champs `menu.bin` (`+0x40` espacement 40u, `+0x44/+0x48` `datasource 34`, `+0x58` colonne/groupe signé `[0,0,-1,0,0,1,1]`, `+0x60` séparateur 20u) et des passes complètes de `DrawBox` (`0x005B8710`) dans `menu_preview.{h,cpp}` et `title_preview.h` : `Continuer` + `Chapitres` au-dessus du séparateur puis grille 2×2 `Nouvelle partie | Options` et `Charger partie | Bonus`, masquage conditionnel du texte `DÉMARRER` en présence d'une sauvegarde campagne active (logo et panneau centrés), remplissage horizontal brun-bronze (`0xDD1ABA30`/`0x18848035`), bandes `menu-edge` `0x73B75F68` et 3 sous-cadres encadrés (`0x005BFC0D` / `0xB9F73E49`). Natif **1079/1079** (sortie 0) ; hybride 6 s **SelfTest 887**, **EngineTest 831 DC + 1059/1059**. Limite : miniature de sauvegarde dans le cadre gauche, sous-libellé chapitre à côté de `Continuer` et prompts clavier `[SPACE]`/`[C]` non encore portés.

## C98 — Personnages `start_chars` (Drake & Flynn) skinnés dans `museum-courtyard-1` (2026-11-21), validée

[Galerie autonome](preuves_avancement/2026-11-21/preuves_avancement.html#c98-museum-posed-chars) · [PNG réel](preuves_avancement/2026-11-21/c98-museum-posed-chars.png) · [Provenance](preuves_avancement/2026-11-21/provenance.json).

Skinning CPU LBS (`u2_native_SkinMeshLBS` avec `ANIM 'idle'` de `proto.pak` et garde `skin_mats[201..] = I`) intégré dans `u2_native_LoadLevelStartCharacters` avant `u2_native_PlaceActorGeometry` : `33/33` sous-maillages de Drake (`16`) et Flynn (`17`) posés puis placés dans `museum-courtyard-1` (`598` meshes, `303 648` triangles). Natif **menu-temple** exit `0` ; Hybride 18 s **SelfTest 887**, **EngineTest 831 DC + 986/986**. Limite : la caméra de départ `|_cam_start_1` du niveau regarde la cour, hors champ direct des spawners `start_chars`.

## C97 — Nathan Drake (`costume-hero-heist.pak`) skinné en pose `ANIM 'idle'` via `proto.pak` (2026-11-21), validée

[Galerie autonome](preuves_avancement/2026-11-21/preuves_avancement.html#c97-drake-posed) · [PNG réel](preuves_avancement/2026-11-21/c97-drake-posed.png) · [Provenance](preuves_avancement/2026-11-21/provenance.json).

Validation du costume de Nathan Drake (`actor27/ps4/costume-hero-heist.pak`) : `16/16` sous-maillages skinnés (`19 893` sommets, `28 055` triangles, `6` sous-maillages texturés) avec `ANIM 'idle'` (`proto.pak`) et garde `skin_mats[201..] = I`. Natif **menu-temple** exit `0` ; Hybride 18 s **SelfTest 887**, **EngineTest 831 DC + 986/986**. Limite : la tête de Drake réside dans un `.pak` séparé.

## C95 — Harry Flynn skinné en pose `ANIM 'idle'` via `proto.pak` (2026-11-21), validée

[Galerie autonome](preuves_avancement/2026-11-21/preuves_avancement.html#c95-flynn-posed) · [PNG réel](preuves_avancement/2026-11-21/c95-flynn-posed.png) · [Provenance](preuves_avancement/2026-11-21/provenance.json).

Évaluation de la pose statique `ANIM 'idle'` de `proto.pak` appliquée à `costume-hero-flynn-heist.pak` dans `temple_preview.h` (`17/17` sous-maillages skinnés, `20 368` sommets, `28 500` triangles) avec garde `skin_mats[201..] = I` supprimant la distorsion aux aisselles due aux joints `201..203` de `proto.pak`, et cadrage caméra `cam_radius = max(1.5f, raw_radius * 1.25f)` affichant le personnage des bottes aux épaules. Limite : la tête de Flynn réside dans un `.pak` séparé.

## C93 — Personnage `yak.pak` entièrement texturé (`g_tNdFetchFurColorMap` + BC4, 2026-11-20), validée

[Galerie autonome](preuves_avancement/2026-11-20/preuves_avancement.html#c93-yak-textured) · [PNG réel](preuves_avancement/2026-11-20/c93-yak-textured.png) · [Provenance](preuves_avancement/2026-11-20/provenance.json).

Décodage des textures BC4 résidentes (`format == 80`) dans `texture_preview.cpp` (`19/19` images décodées, `0` `compressed-only` sur `yak.pak`) et liaison `g_tNdFetchFurColorMap` dans `temple_preview.h` (`4/4` sous-maillages texturés : visage clair et pelage sombre réels au lieu du bleu uni de C91). Natif **1003/1003** (`menu-temple` & `yak` sortie 0) ; hybride 18 s **SelfTest 887**, **EngineTest 983/983**.

## C91 — Personnage `yak.pak` skinné en pose `ANIM 'idle'` (2026-11-20), validée

[Galerie autonome](preuves_avancement/2026-11-20/preuves_avancement.html#c91-yak-idle) · [PNG réel](preuves_avancement/2026-11-20/c91-yak-idle.png) · [Provenance](preuves_avancement/2026-11-20/provenance.json).

Évaluation CPU LBS de la pose `ANIM 'idle'` (`0x41430104`, 22 joints) et rendu Vulkan temps réel dans `temple_preview.h` (`BB_NATIVE_LEVEL=yak`) : 4/4 sous-maillages skinnés (2 930 sommets, 4 342 triangles), 3/4 texturés (fourrure `fur.fx`, cornes, sabots, yeux). Natif **1002/1002** (`menu-temple` & `yak` sortie 0) ; hybride 18 s **SelfTest 887**, **EngineTest 982/982**. Limite : le sous-maillage corps (`Submesh1`) reste uni bleu clair faute de texture décodée parmi les 8 images `compressed-only`.

## C86 — Passes `DrawBox` ELF exactes sur `PAGE_PROFILE` (2026-11-20), validée

[Galerie autonome](preuves_avancement/2026-11-20/preuves_avancement.html#c86-menu-drawbox) · [PNG réel](preuves_avancement/2026-11-20/c86-menu-drawbox.png) · [Provenance](preuves_avancement/2026-11-20/provenance.json).

Portage des passes exactes de `DrawBox` (`0x005B8710`, `0x005B9B03`, `0x005BB677`, `0x005BB7F3`) dans `title_preview.h` : fondus externes 24/40 unités, teintes intérieures chaud/cyan, et deux bandes horizontales `menu-edge` de 10 unités (haut `0..2.1875`, bas `0.5..2.6875` retourné en V et assombri `0.85x`), en supprimant les lignes 1 px et le tuilage intérieur. Natif **959/959** (sortie 0) ; hybride 18 s **SelfTest 887**, **EngineTest 939/939**.

## C85 — Menu `PAGE_PROFILE` après appui sur X & pulsation `PAGE_ROOT_MAIN` (2026-11-20), validée

[Galerie autonome](preuves_avancement/2026-11-20/preuves_avancement.html#c85-menu-after-x) · [PNG réel](preuves_avancement/2026-11-20/c85-menu-after-x.png) · [Provenance](preuves_avancement/2026-11-20/provenance.json).

Correction du menu post-démarrage (`PAGE_PROFILE`) et de la pulsation du texte d'accueil d'après `eboot.elf` : persistance du logo sur les pages `content_h <= 240` (`0x005A2E93`), placement du titre `DÉMARRER` à gauche sans chevauchement (`content_x - 60 - title_w`, `0x005A31FC`), bandeau pleine largeur rendant les prompts `(X) SÉLECTIONNER` / `(O) RETOUR` visibles, et pulsation périodique 3 phases (`0x005BE33C`, `u2_native_EvalMenuPulseAlpha`) sur `PAGE_ROOT_MAIN`. Natif **939/939+** (sortie 0) ; hybride 18 s **SelfTest 887**, **EngineTest 939/939**.

## C84 — Menu titre natif `PAGE_ROOT_MAIN` sans heuristiques viewer (2026-11-20), validée

[Galerie autonome](preuves_avancement/2026-11-20/preuves_avancement.html#c84-menu-root) · [PNG réel](preuves_avancement/2026-11-20/c84-menu-root.png) · [Provenance](preuves_avancement/2026-11-20/provenance.json).

Remplacement des conventions viewer du menu (`menu_preview.cpp` et `title_preview.h`) par les règles ELF de `menudrawer.cpp` et `menuhost.cpp` : placement cumulatif mesuré avec espacement conditionnel de 20 unités, dimensionnement et positionnement vertical des boîtes (`0x800` / `<= 240` / `> 430` / padding `0x00E33D80`), mise à l'échelle proportionnelle en cas de débordement (`measured_width > available_width + 1`), et prompts `|X|` / `|C|` (`scale * 0.75 * 0.8`, `alpha * 0.85`, ombre `2`, espacement `measured + 50`). Natif **943/943** (sortie 0) ; hybride 18 s **SelfTest 887**, **EngineTest 923/923**. Limite : listes dynamiques et hit-boxes souris non encore extraites des données runtime.

## C80 — Branche ciel `d >= 1.0` du shader `0x84adaaea` (`con-1-start` & `museum-courtyard-1`, 2026-11-19), validée

[Galerie autonome](preuves_avancement/2026-11-19/preuves_avancement.html#c80-con1) · [PNG con-1-start](preuves_avancement/2026-11-19/c80-con1-sky.png) · [PNG museum-courtyard-1](preuves_avancement/2026-11-19/c80-museum-sky.png) · [Provenance](preuves_avancement/2026-11-19/provenance.json).

Branche fond/ciel `d >= 1.0` du PS `0x84adaaea` intégrée dans `post.frag` et `vulkan_temple_renderer.cpp` (`has_sky = !lights.probes.empty()`), remplaçant le fond noir des scènes extérieures par le ciel chaud `0x84adaaea` (`c80-con1-sky.png`, `c80-museum-sky.png` avec 598 meshes dont Drake & Flynn). Natif **924/924** (sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 904/904**.

## C77 — Personnage Harry Flynn (`actor27/ps4/costume-hero-flynn-heist.pak`, 2026-11-19), validée

[Galerie autonome](preuves_avancement/2026-11-19/preuves_avancement.html#c77) · [PNG réel](preuves_avancement/2026-11-19/c77-flynn-bindpose.png) · [Provenance](preuves_avancement/2026-11-19/provenance.json).

Résolution `actor27/ps4/*.pak` dans `PackageMgr` (`6e59f3a`), chargement 3 pages et rendu Vulkan natif complet de Harry Flynn en bind-pose (17 skinned meshes, 20 368 sommets, 28 500 triangles, 150 mipmaps Vulkan, caméra `fallback-scene-center`, `0,60–0,67 ms` GPU/frame). Natif **923/923** (sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 903/903**. Limite : bind-pose sans poids d'os ni animation squelettique.

## C76 — Cour du musée d'Istanbul (`museum-courtyard-1.pak`, 2026-11-19), validée

[Galerie autonome](preuves_avancement/2026-11-19/preuves_avancement.html#c76) · [PNG réel](preuves_avancement/2026-11-19/c76-museum-courtyard-1.png) · [Provenance](preuves_avancement/2026-11-19/provenance.json).

Rendu Vulkan temps réel de `museum-courtyard-1` (565 meshes dont 25 `SimpleActor`, 247 093 triangles, 985 sondes SH, 19 992 mipmaps Vulkan, `7,71–8,15 ms` GPU/frame) couplé à `U2NativeDcMuseumTaskScene` (`0x167d4e25` → `0x3ed2be7a` → `waiting/main`). Natif **923/923** (sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 903/903**.

## C56 — Modulation volumétrique du brouillard (PS `0xe743d3d2` → `0x84adaaea`, 2026-11-17), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c56) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c56-fog-mod.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Audit des shaders PS4 `5e0b720c.glsl` (draw 80) et `e743d3d2.glsl` (draw 81) produisant `fs_img1` (`480×270 RGBA16F`) pour le brouillard `0x84adaaea` (draw 82) : `e743d3d2` réalise un raymarch 10 pas le long du rayon de vue dans la shadow map. Intégration dans `temple.vert` (`camShadowCoord`) et `temple.frag` d'un raymarch 10 pas dans `g_tShadowMap` modulant `fog_rgb` entre `0.35` (ombre) et `1.0` (ensoleillé), `1,89–2,35 ms` GPU/frame. Natif **874/874** (sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 854/854**.

## C54 — Générateurs FX natifs & orientation réelle des godrays (2026-11-17), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c54) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c54-fx.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Déplacement de la génération des quads godrays et poussières depuis `vulkan_temple_renderer.cpp` vers `src/u2_engine/ndlib/render/ngen/fx_preview.h/.cpp` (`u2_native_BuildGodrayQuads`, `u2_native_BuildDustParticleQuads`) et remplacement du vecteur `ray_dir` codé en dur par le repère orthonormé issu de `sp.orientation` (`ax`, `-az`, `ay`), supprimant la dégénérescence coplanaire des faces latérales des barndoors (`1,86–2,29 ms` GPU/frame). Natif **870/870** (sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 850/850**.

## C52 — Auto-exposition HDR adaptative multi-frame (2026-11-17), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c52) · [PNG réel](preuves_avancement/2026-11-15/native-con1-start-c52-autoexp.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Remplacement de l'exposition figée `1.03694546` par une auto-exposition adaptative multi-frame dans `vulkan_temple_renderer.h/.cpp` (`vkCmdBlitImage` `1920×1080 → 120×68 → 16×16 RGBA16F`, luminance log-moyenne via `temple_compute_adaptive_exposure` calibrée avec `kTargetKey = 0.194`, opt-out `BB_NATIVE_FIXED_EXPOSURE=1`). Convergence vérifiée sur `menu-temple` (`1.041–1.049`, `2.15–2.98 ms` GPU/frame) et adaptation dynamique sur `con-1-start` (`1.128 → 1.450`, `2.66–3.54 ms` GPU/frame). Natif **865/865** (sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 845/845**.

## C51 — Génération des godrays et particules depuis `menu-temple-ingame10.pak` (2026-11-17), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c51) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c51-pak-fx.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Décodage des spawners FX (`CRC 0xA51C3C09`) et de leur table de propriétés (`fx_name`, `alpha`, `scale`, `color`) dans `package_manager.cpp` via `u2_native_LoadLevelFxSpawners` (`21` spawners dans `menu-temple-ingame10.pak`, `86` dans `con-1-start-ingame10.pak`). Génération des `24` quads godrays (`2` `menu-godray-barndoor` + `8` `menu-godray-skinny-hres`) et `22` quads poussières (`11` `menu-light-dust`) dans `vulkan_temple_renderer.cpp` à partir des données `.pak`. Natif **864/864** (sortie 0, `1.93–2.09 ms` GPU/frame) ; hybride 18 s **SelfTest 886**, **EngineTest 845/845**.

## C50 — Caméra de secours `scene_center` + caméra libre (`con-2-mid.pak` & `dig-01-approach.pak`, 2026-11-17), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c50) · [PNG réel](preuves_avancement/2026-11-15/native-con2-mid-c50.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Caméra de secours `fallback-scene-center` lorsque `CAMERA_TABLE_1` est absent, normalisation des normales nulles de feuillage avant upload GPU (`temple_preview.h`) et caméra libre interactive (`F2` + `WASD`/flèches/`E`/`C` + souris) dans `temple_preview.h` et `engine_context.h`. Rendu Vulkan réel inspecté sur `con-2-mid.pak` (14 pages, 93 meshes dont 15 `convoy-rock`, 147 053 triangles, 2 888 mipmaps, 4,30–4,98 ms GPU/frame) et validé sur `dig-01-approach.pak` (33 pages, 464 meshes dont 40 acteurs, 746 825 triangles, 23 746 mipmaps). Natif **861/861** (sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 842/842**.

## C47 — Premier niveau jouable hors `menu.pak` (`con-1-start.pak`, 2026-11-17), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c47) · [PNG réel](preuves_avancement/2026-11-15/native-con1-start-c47.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

`PackageMgr` et `GEOMETRY_1` généralisés aux `.pak` multi-pages (10 pages, 15 338 fixups sur `con-1-start.pak`), et viewer Vulkan paramétrable (`BB_NATIVE_LEVEL=con-1-start`, `bpdata1/<pkg>.json`, désactivation des quads `menu-temple`, upgrade dictionnaire `chunk-21/22/23-tstrm` & `common-tstrm`). Rendu Vulkan réel inspecté : 75 meshes, 81 299 sommets, 102 939 triangles, 1 029 sondes SH, 1 867 mipmaps, ~2,4 ms GPU/frame. Natif **855/855** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 836/836**.

## C46 — Décodage natif des textures d'effets depuis `chunk-21-tstrm-1.pak` (2026-11-16), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c46) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c46-pak-effects.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Support BC4 (`format == 80`) dans `texture_preview.cpp` et chargement natif avec mipmaps complets de `snow-fall-03-mask.tga` (1024×128, 11 mips), `lightshaft-color.tga` (128×128, 8 mips) et `fog-trans.tga` (`fs_img0`, 512×512 BC4, 10 mips) depuis `chunk-21-tstrm-1.pak` dans `vulkan_temple_renderer.cpp` (plus de dépendance à `godrays_noise_data.h` ni aux tableaux de pixels statiques). Natif **855/855** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 836/836**.

## C44 — Interactivité du menu titre + support Manette SDL3 (2026-11-15), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c44) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c44-menu.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Support complet manette SDL3 (`SDL_INIT_GAMEPAD`, connexion/déconnexion à chaud, D-Pad, stick gauche avec zone morte 16000 et hystérésis directionnelle, boutons Croix/Sud et Rond/Est) en complément du clavier et de la souris dans `engine_context.h`, avec journalisation de `status_note` sur les actions finales. Navigation live vérifiée (`PAGE_ROOT_MAIN` → `PAGE_PROFILE` → `PAGE_CHAPTERS`). Natif **853/853** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 834/834**.

## C43 — Animation temps réel du menu titre (2026-11-15), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c43) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c43-realtime.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Animation temps réel activée par défaut après la frame 1 (424 frames en 10 s, ~2,2 ms GPU/frame) : caméra `temple_animated_camera_view_projection` avec suivi `anim_eye`, phase `fs_img0` des godrays, dérive des particules de poussière (`particles.vert` 80 o push constants) et balancement synchronisé des lianes translucides (`temple.vert` + `shadow.vert`). Opt-out via `BB_NATIVE_STATIC_CAMERA=1` / `BB_NATIVE_STATIC_SCENE=1`. Natif **853/853** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 834/834**.

## C42 — IBL par cubemap `bpdata1` (`interior_01.dds`) + parallaxe `ReflectionProxy` (2026-11-15), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c42) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c42-cubemap.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Chargement de `bpdata1/menu-temple.json` et de `u2data/cubemap/war-temple-1-entrance-sunny/interior_01.dds` (128×128×6 `B8G8R8A8_UNORM` RGBM, 7 mipmaps, `Intensity=0.25`) avec correction de parallaxe `ReflectionProxy` (`binding=10` `g_tEnvCube`, `binding=11` `EnvCubeUniform`) dans `temple.frag`. Capture réelle inspectée : reflets dorés/métalliques enrichis sur la statue et la dague. Natif **853/853** (1.94 ms GPU, sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 834/834**.

## C41 — Passe SSAO demi-résolution (960×540) + flou bilatéral 3×3 (2026-11-15), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c41) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c41-ssao.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json) · [Rapport C40](C40_LIGHTING_SHADOWS_AUDIT.md).

Z-prepass 1920×1080 (`shadow_vertex_spv` aligné Y avec `temple.vert` + `shadow_fragment_spv` alpha-test `a < 0.5`), passe SSAO demi-résolution 960×540 (`R8_UNORM`, 16 échantillons Vogel en espace monde, rayon 0,75 m) et flou bilatéral 3×3 sensible à la profondeur vers `temple.frag` (`g_tSsao` au binding 9, actif pour `sun_scale > 0`, mode C4 `sun_scale <= 0` intact). Capture réelle inspectée : creux de contact renforcés sans couture ni artefact. Natif **853/853** (1.94 ms GPU, sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 834/834**.

## C40 étape 2 — Recalibrage lumière, zénith, spéculaire et biais shadow map (2026-11-15), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c40) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c40-lighting.png) · [Rapport C40](C40_LIGHTING_SHADOWS_AUDIT.md).

Application des constats d'audit PS4 (`0x55af766b`) dans `temple.frag` : env spéculaire `fd[125]=0.5`, énergie `(0.5 + smoothness)` sans doubler `ao`, terme zénith `0.28 * max(n.y, 0)` (`fd[104..110]`), soleil recalibré (`0.85`/`0.18`) pour `E = 1.0369` et biais shadow map proportionnel à la pente. Natif **853/853** ; hybride 18 s **SelfTest 886**, **EngineTest 834/834**.

## C39 — FXAA finale post-tonemap (2026-11-15), validée

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c39) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c39-fxaa.png) · [Rapport](C39_NATIVE_FXAA.md).

Natif **853/853**, diagonale **529 pixels lissés** (contrôle sans FXAA : 0) ; hybride 18 s **SelfTest 886**, **EngineTest 834/834**. Aucun diagnostic Vulkan ; capture réelle inspectée face à C38, exposition/bloom conservés. Aucun commit.

## C38 étape 2 — exposition GPU et bloom (2026-11-15), validation partielle

[Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c38) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c38-exposure.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json) · [Rapport](C38_NATIVE_EXPOSURE_BLOOM.md).

E=1.03694546 et bloom C23=2.5/C27=1.20000005 appliqués ; C4 conservé. Capture réelle inspectée, précédentes conservées. Hybride 886/834, natif **850/852 : deux assertions échouent**, aucun diagnostic Vulkan. FXAA reportée. Aucun commit.

## C36 étape 2 — brouillard et courbe filmique (2026-11-15)

[Galerie autonome C36/C35/C34/C33/C25](preuves_avancement/2026-11-15/preuves_avancement.html#c36) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c36-fog-tonemap.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json) · [Rapport](C36_NATIVE_FOG_TONEMAP.md).

Brouillard exponentiel hauteur/profondeur caméra et composition prémultipliée C36 ; courbe rationnelle avec exposition du viewer, gamma unique vers UNORM, C4 préservé. Capture réelle inspectée : ombres plus profondes, voile moins uniforme que C35 ; différences de cadrage/éclairage avec la référence hybride. Natif **852/852**, hybride **834/834**, SelfTest **886**, full-body **831** ; aucun diagnostic de validation Vulkan, SPIR-V validés. Exposition GPU originale et modulation du brouillard non reproduites. Aucun commit.

## C35 étape 2 — particules natives et atlas sRGB (2026-11-15)

[Galerie autonome C35/C34/C33/C25](preuves_avancement/2026-11-15/preuves_avancement.html#c35) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c35-particles.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json) · [Rapport](C35_NATIVE_PARTICLES.md).

Neuf quads capturés, atlas 1024×128 décodé depuis le BC1 Morton 8×8 et identique au PNG de référence, addition HDR après faisceaux avec ombre et profondeur sans écriture. Capture réelle inspectée : **identique pixel pour pixel à C34 à la caméra initiale**, aucun gain visuel revendiqué. Un test GPU avec caméra rapprochée mesure 2/255 de gain rouge maximal sur 54 478 pixels. Build/déploiement réussis ; natif **852/852**, hybride **834/834**, SelfTest **886**, full-body **831** ; aucun diagnostic de validation Vulkan. Neuf particules statiques très fines, conventions d’ombre/bloom/tonemap du viewer. Aucun commit.

## C34 étape 2 — texture fs_img0 native et phase animable (2026-11-15)

[Galerie autonome C34, C33 et C25](preuves_avancement/2026-11-15/preuves_avancement.html#c34) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c34-img0.png) · [Provenance multiple](preuves_avancement/2026-11-15/provenance.json) · [Rapport](C34_NATIVE_FS_IMG0.md).

Le bruit procédural est remplacé par fs_img0 capturée, désentrelacée BC4 puis décodée R8 UNORM 512×512 ; six lectures triplanaires, phase fixe de référence et animation optionnelle. Framebuffer réel inspecté ; conversion sans changement des pixels. Build/déploiement réussis (code PowerShell 1 documenté), natif **848/848**, hybride **831/831**, SelfTest **886** ; aucun diagnostic de validation Vulkan. Seul mip0 disponible ; rendu du viewer encore conventionnel. Aucun commit créé.

## C33 étape 2 — 24 quads volumétriques natifs (2026-11-15)

[Galerie autonome avec comparaison C25](preuves_avancement/2026-11-15/preuves_avancement.html#c33) · [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c33-quads.png) · [Provenance](preuves_avancement/2026-11-15/provenance.json) · [Rapport](C33_NATIVE_GODRAYS.md).

Les 24 quads capturés VS `0x20e80630` / PS `0x1316fb95` remplacent le raymarch `shaftAccum` : masque BC1 sRGB décodé, soft-depth et addition HDR avant bloom. Faisceaux du plafond vérifiés sur le framebuffer réel 1920×1080. Build réussi, natif **844/844**, hybride **829/829** et SelfTest **886** au complément 18 s, aucune erreur de validation Vulkan. Limite : `fs_img0` BC4 remplacée par un bruit procédural triplanaire ; phase et conventions viewer conservées. Aucun commit.

## Chantier C25 — Contraste d'ombre & diagnostic god rays / `LIGHT_TABLE_1` (2026-11-14)

[Capture et galerie autonome](preuves_avancement/2026-11-14/preuves_avancement.html#c25) · [provenance](preuves_avancement/2026-11-14/provenance.json).

- **Ce qui a changé** :
  - Étape 1 (`1b271fe`) : décodage des 6 floats `sun_params` de `LIGHT_TABLE_1` (`sun_dir=(0.0628958,-0.982745,0.173946)`, `sun_params=(0.94223,0.334223,0.0222841,-52.1731,21.2885,-98.9614)`) et mesure `scene_radius=20.7806`.
  - Étape 2 ([temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag)) : abaissement du rebond/fill d'ombre (`mix(0.08, 1.0, shadow)` + `0.08 * fillDot`) et ajustement du ray-marching (`heightMask = mix(0.30, 1.0, smoothstep(-4.0, 4.0, ...))`, atténuation `0.018`, gain `0.62`, Mie `2.10`).
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **831** full-body + **843/843** assertions, `realtime frame=1 gpu-ms=2.73`, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **829/829**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Les god rays nets descendant du plafond de `reference-titre-hybride-2026-11-11.png` n'apparaissent pas via la seule shadow map orthographique d'un soleil quasi vertical (`sun_dir.y = -0.9827`) sous le toit du temple ; ils relèvent de la passe volumétrique dédiée (`0xecd20bdd`).

## Chantier C24 — Faisceaux volumétriques & Exposition HDR (2026-11-14)

[Capture et galerie autonome](preuves_avancement/2026-11-14/preuves_avancement.html#c24) · [provenance](preuves_avancement/2026-11-14/provenance.json).

- **Ce qui a changé** :
  - [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag) : ray-marching volumétrique porté à 24 pas (IGN jitter), phase Mie vers l'avant (`mix(0.35, 1.85, pow(max(cosTheta, 0.0), 4.0))`), atténuation `exp(-d * 0.022)`, `pathScale = min(maxRay / 22.0, 1.45)` et gain `0.48`.
  - [post.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/post.frag) : exposition HDR à `pc.params.z * 1.10` et pied sombre `mapped *= mix(0.70, 1.0, smoothstep(0.0, 0.35, mappedLuma))` lorsque `sun_scale > 0`.
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **831** full-body + **839/839** assertions, `realtime frame=1 gpu-ms=7.43`, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Réglage du viewer : comparé à `reference-titre-hybride-2026-11-11.png`, les rayons directionnels descendant du plafond restent nettement plus discrets et les ombres globales plus claires que sur la référence hybride.

## Chantier C23 ? contraste profond (2026-11-14)

[Capture et galerie autonome](preuves_avancement/2026-11-14/preuves_avancement.html#c23) ? [provenance](preuves_avancement/2026-11-14/provenance.json) ? [index PSARC observ?s](preuves_avancement/2026-11-14/c23-psarc-index.json).

Mur du fond et recoins assombris ; bronze dor? et turquoise visibles. R?glage du viewer, sans LUT de niveau identifi?e dans les index bin/core. Natif 839/839, hybride 825/825, SelfTest 886, arr?t attendu apr?s 30 s.

# Preuves d'avancement — Uncharted 2 natif

Historique des **12, 13 et 14 novembre 2026**, fuseau Europe/Paris.

- **[Ouvrir la galerie unifiée (43 captures vs référence originale côte à côte)](preuves_avancement/preuves_avancement.html)** — document HTML autonome à 2 colonnes (colonne gauche : preuve native, colonne droite : référence originale `bb-probe.exe`).
- [Ouvrir le document HTML autonome du 12 novembre](preuves_avancement/2026-11-12/preuves_avancement.html) (7 images).

## 14 novembre (Chantier C22) : Traduction des formules PBR & Post-Process des shaders PS4 (`0x6d84e189` / `0x3371ae8d`)

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c22.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Décompilation `spirv-cross` des shaders PS4 réels de `menu-temple` (`0x000000006d84e189` matériau, `0x00000000ecd20bdd` rayons volumétriques, `0x000000003371ae8d` post-process).
  - Traduction des formules PBR exactes dans [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag) : diffus `(1.0 - 0.9 * metallic) * (1.0 - 0.5 * fresnel5 * smoothness)`, spéculaire `mix(0.85 * sqrt(smoothness) * fresnel5 + 0.15, 5.0 * albedo, metallic)`, Blinn-Phong normalisé `1024 * smoothness²` (`0.0397887 * shininess + 0.3183096`), énergie `ao * (0.5 + smoothness)` et canal `.g` pour `g_tBlendMap`.
  - Ajout de la saturation luma (`0.2125, 0.7154, 0.0721`, `1.12`) et d'une vignette douce dans [post.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/post.frag).
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **839/839**, `realtime frame=1 gpu-ms=5.75`, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Les acteurs animés `SimpleActor` (pigeons) et la LUT 3D de color grading (`sampler3D`) ne sont pas encore décodés en natif.

## 14 novembre (Chantier C21) : Matériaux multi-couches `blend-color-bump-specular.fx` & joyaux turquoise sur `menu-temple`

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c21.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Décodage et upgrade dictionnaire (`chunk-21-tstrm`) de `g_tColorMap2`, `g_tSpecMaskMap2` et `g_tBlendMap` ainsi que des paramètres `g_fBlendSoftness_fBlendOffset` et `g_fBlendUvScale` dans [temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h) et [vulkan_temple_renderer.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.h).
  - Liaison des 3 samplers secondaires (`binding=5..7`) et d'un UBO `BlendUniform` (`binding=8`) dans [vulkan_temple_renderer.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.cpp), avec mélange couche 1 / couche 2 piloté par `g_tBlendMap` dans [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag).
  - La statue retrouve son bronze doré et ses joyaux turquoise/corail (diadème, collier, front, garde de dague phurba) ainsi que les fresques rouges murales ; test unitaire de mélange multi-couches ajouté dans [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp).
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **839/839**, `realtime frame=1 gpu-ms=4.70`, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Les acteurs animés `SimpleActor` (pigeons) et les lumières locales ponctuelles/spot du niveau ne sont pas encore décodés.

## 14 novembre (Chantier C20) : Réflexions IBL SH L2, rebond d'ombre & bronze de la statue sur `menu-temple`

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c20.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Ajout d'un évaluateur SH L2 réutilisable (`evalShIrradiance`) dans [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag) pour calculer la réflexion spéculaire d'environnement IBL (direction `mix(n, R, 0.5 + 0.5 * smoothness)`, Fresnel Schlick, `f0`, `metallic`, `ao`) même dans les zones ombragées.
  - Ajout d'un plancher de rebond indirect dans l'ombre (`mix(0.28, 1.0, shadow)`) et d'une lumière d'appoint avant-gauche du temple (`fillDot`) lorsque `sun_scale > 0`.
  - Le visage de bronze, le diadème, le bras et la dague phurba retrouvent du relief et des reflets métalliques ; test unitaire IBL en ombre ajouté dans [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp).
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **838/838**, `realtime frame=1 gpu-ms=2.52`, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Les incrustations turquoise/corail et la lumière clé dorée sur le haut du bras restent encore atténuées par rapport à la référence (en attente des textures de seconde couche `blend-color-bump-specular.fx` et des lumières locales du niveau).

## 14 novembre (Chantier C19) : Post-traitement HDR (Bloom multi-niveaux + Tone Mapping filmique) sur `menu-temple`

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c19.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Passage de la passe 3D en cible HDR `VK_FORMAT_R16G16B16A16_SFLOAT` dans [vulkan_temple_renderer.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.cpp) ([temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag) émet désormais du linéaire HDR lorsque `sun_scale > 0`).
  - Ajout d'une chaîne de bloom dual-filter sur 3 niveaux (`960×540`, `480×270`, `240×135`) via [post.vert](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/post.vert) et [bloom.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/bloom.frag) (bright-pass soft-knee + filtre tente 9-tap + upsample additif).
  - Composition finale et tone mapping filmique Uncharted 2 (courbe Hable, exposition `2.05`, intensité bloom `0.28`) dans [post.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/post.frag) ; test unitaire de halo HDR ajouté dans [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp).
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **837/837**, `realtime frame=1 gpu-ms=2.24` (capture) / `2.28` (post-fix), code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Exposition statique (`2.05`) et seuil bloom fixe (`0.65`) sans adaptation automatique par histogramme de luminance.

## 14 novembre (Chantier C18) : Rayons volumétriques occlus par la shadow map sur `menu-temple`

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c18.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Exposition de `shadowUbo` (`binding=4`, `lightViewProj`) au fragment shader dans [vulkan_temple_renderer.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.cpp) et déclaration dans [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag).
  - Remplacement des bandes analytiques par un ray-marching à 16 pas avec dither *Interleaved Gradient Noise* sur `gl_FragCoord.xy`, testant la visibilité réelle dans `g_tShadowMap` à chaque pas le long du rayon caméra, pondéré par la hauteur, l'atténuation exponentielle et une phase de diffusion Mie vers l'avant.
  - Les faisceaux dorés traversent désormais les ouvertures du toit et sont découpés par la géométrie du temple et la statue ; test unitaire d'occlusion volumétrique ajouté dans [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp).
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **836/836**, `realtime frame=1 gpu-ms=2.95` (capture), code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Ray-marching fragment pleine résolution sur une seule shadow map `2048×2048`, sans passe volumétrique demi-résolution ni post-traitement bloom HDR.

## 14 novembre (Chantier C17) : Ombres portées directionnelles (Shadow Map 2048×2048) sur `menu-temple`

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c17.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Ajout d'une passe d'ombre directionnelle Vulkan `2048×2048` ([shadow.vert](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/shadow.vert), [shadow.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/shadow.frag) avec découpe alpha des feuillages, [vulkan_temple_renderer.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.cpp)) et d'un UBO `lightViewProj` (`binding=4`, projection orthographique alignée sur `LIGHT_TABLE_1` `sun_direction`).
  - Filtrage PCF 3×3 dans [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag) (`binding=3` `g_tShadowMap`) modulant le diffus solaire, le spéculaire et la translucidité.
  - Les murs intérieurs sous le surplomb du toit et les zones ombragées de la statue reçoivent désormais les ombres portées tout en conservant le rebond SH L2 ; test unitaire ajouté dans [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp).
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **835/835**, `realtime frame=1 gpu-ms=3.39`, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Cascade orthographique unique `2048×2048` sans cascades CSM ni occlusion des faisceaux volumétriques par la shadow map.

## 14 novembre (Chantier C16) : Brume atmosphérique & faisceaux lumineux volumétriques sur `menu-temple`

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c16.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Ajout dans [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag) (actif lorsque `pc.cameraPos.w > 0.0`) d'une brume atmosphérique vert-dorée en profondeur et d'un ray-marching volumétrique à 8 pas aligné sur `LIGHT_TABLE_1` `sun_direction` pour les faisceaux lumineux descendant du plafond.
  - Les éléments au premier plan (statue, grandes feuilles) conservent leur contraste tandis que le fond du temple et les lianes intermédiaires reçoivent l'atmosphère et les faisceaux lumineux ; test unitaire ajouté dans [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp).
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **834/834**, `realtime frame=1 gpu-ms=6.05`, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Faisceaux volumétriques analytiques et brume de profondeur côté viewer (sans décodage des billboards `fx-menu-godray-*` ni post-traitement bloom complet).

## 14 novembre (Chantier C15) : Masquage PBR `g_tSpecMaskMap` (`-property.tga`) sur `menu-temple`

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c15.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Décodage et upgrade dictionnaire de `g_tSpecMaskMap` (`-property.tga`) dans [temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h) et liaison au `binding=2` Vulkan ([vulkan_temple_renderer.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.h), `1078` niveaux de mipmaps uploadés).
  - Mapping des canaux prouvé par le désassemblage GCN ([c13-shader-evidence.txt](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-14/c13-shader-evidence.txt)) dans [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag) : `R` = Metallic, `G` = Smoothness, `B` = AO.
  - Les creux de la statue et du plafond gagnent en occlusion ambiante tandis que le spéculaire se concentre sur les surfaces lisses/métalliques ; test unitaire ajouté dans [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp).
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **833/833**, `Vulkan trilinear mipmaps uploaded=1078`, `realtime frame=1 gpu-ms=4.46`, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Utilise une pondération viewer Blinn-Phong + AO sur `g_tSpecMaskMap` sans ombre portée directionnelle ni seconde couche `g_tSpecMaskMap2`.

## 14 novembre (Chantier C14) : Éclairage solaire directionnel & spéculaire sur `menu-temple`

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c14.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Ajout de `worldPosition` (`temple.vert`) et de `cameraPos` (`camera.translated_position` + `sun_scale`) dans les push constants Vulkan (`128` octets, [vulkan_temple_renderer.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.h), [temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h)).
  - Ajout de la composante solaire directionnelle (`0.45 * sunTint * NdotL`) et du spéculaire Blinn-Phong (`0.28 * sunTint * pow(NdotH, 32)`) dans [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag) en utilisant la direction `LIGHT_TABLE_1` (`sun_direction`) et la chromaticité solaire chaude de la passe #21 (`vec3(1.0, 0.7837, 0.5185)`).
  - La statue (masque, bras en bronze, dague phurba) et les faces avant des feuilles reçoivent un relief doré directionnel sans casser les tests d'équivalence SH L2 (`sun_scale=0`).
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **832/832**, `realtime frame=1 gpu-ms=4.71`, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - Pondération uniforme du soleil/spéculaire sans masquage par `g_tSpecMaskMap` (`-property.tga`) ni ombre portée directionnelle.

## 14 novembre (Chantier C13 — Partie 2) : Translucidité du feuillage & direction solaire (`LIGHT_TABLE_1`) sur `menu-temple`

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c13.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Décodage de `sun_direction` (`has_sun_direction`, `sun_direction[3]`) dans `LIGHT_TABLE_1` (`meta+0x58 + 0x18`, cohérent avec `g_leGameLightDatabase` capturé en live dans la passe #21 de `bb-probe.exe`).
  - Propagation de `g_cTranslucencyColor_fTranslucencyScale` vers `TempleMaterial::translucency` (`pc.flags.w`) et ajout de la translucidité arrière-face (`!gl_FrontFacing`) dans `temple.frag` avec la chromaticité solaire chaude observée (`vec3(1.0, 0.7837, 0.5185)`).
  - Les feuilles rétroéclairées (`tmp-hanging-vine`) affichent une lueur vert-doré chaude sur les faces arrière.
- **Validation** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **831/831** assertions, `realtime frame=1 gpu-ms=9.15`, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** :
  - La chromaticité solaire utilise la valeur mesurée dans la passe #21 de `bb-probe.exe` et un facteur scalaire de translucidité (la teinte RGB complète et les termes hémisphériques ciel/sol restent simplifiés).

## 14 novembre (Chantier C12) : Base SH L2 de convolution diffuse (`eboot.elf`) sur `menu-temple`

- **Document HTML autonome** : [docs/preuves_avancement/2026-11-14/preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html)
- **Nouvelle capture** : `native-menu-temple-c12.png` (mode `native-only` Vulkan, `BB_NATIVE_CAPTURE_PAGE=ROOT`)
- **Ce qui a changé** :
  - Correction de l'évaluation SH L2 dans `preview_depth.h` et `shaders/temple.frag` en remplaçant la base de reconstruction SH brute par la base de convolution d'irradiance diffuse récupérée dans `eboot.elf` (`D03C56..D03CFF`, constantes `E5B6A0..E5B6F0`).
  - Suppression des feuilles noires sur le feuillage au premier plan, éclairage plus homogène sur la statue, le plafond du temple et les bannières.
- **Limites** :
  - La translucidité / diffusion sous-surfacique des feuilles reste non décodée (certaines feuilles rétroéclairées apparaissent jaune crème clair).

## 14 novembre (Chantier C11) : Normales double-face (`!gl_FrontFacing`) sur les feuillages & bannières `SimpleActor`

[Galerie autonome Chantiers A2 à C11](preuves_avancement/2026-11-14/preuves_avancement.html) (**19** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Scène 3D menu-temple Chantier C11 avec normales double-face sur feuillages et bannières](preuves_avancement/2026-11-14/native-menu-temple-c11.png)

Audit et correction partielle des zones noires sur `title-vine-d.pak` et `temple-cloth-banner-single.pak` :
- **Cause prouvée** : les irradiances SH L2 négatives sont écrêtées à zéro (`max(irradiance, vec3(0))`), et l'absence de retournement des normales arrière (`!gl_FrontFacing`) avec `VK_CULL_MODE_NONE` y contribuait. Des faces avant orientées vers des lobes SH sombres restent toutefois noires sans ajout de lumière artificielle.
- **Correction minimale** ([temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag), [vulkan_temple_renderer.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.h), [temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h)) : retournement complet de la normale sur face arrière piloté par `pc.flags.z` pour les acteurs audités et SPIR-V régénéré/validé (`spirv-val` OK), réduisant les pixels noirs mesurés sur les feuilles de **189 476 à 186 544**.
- **Tests unitaires** ([u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp)) : validation du flag double-face et du shader SPIR-V embarqué.

Validation (build MSYS2 complet `44a7239` + C11) :
- Natif `scratch/run_native_test.ps1 6` : `Presenter: vulkan`, `zero-readback direct texture active`, `realtime frame=1 gpu-ms=2.13`, **811/811** assertions (`EngineTest`), code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **806/806**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier C10) : Grandes feuilles & drapeaux tibétains (`SimpleActor` `menu-temple-ingame10`, `33` maillages)

[Galerie autonome Chantiers A2 à C10](preuves_avancement/2026-11-14/preuves_avancement.html) (**18** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Scène 3D menu-temple Chantier C10 avec grandes feuilles et drapeaux tibétains](preuves_avancement/2026-11-14/native-menu-temple-c10.png)

Localisation et chargement des placements `SimpleActor` de `menu-temple-ingame10.pak` (`title-vine-d.pak` et `temple-cloth-banner-single.pak`) :
- **Audit & décodeur** ([geometry_preview.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/geometry_preview.h), [package_manager.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp)) : décodage des **9 placements** réels dans `menu-temple-ingame10.pak` vers `title-vine-d.pak` (`4` sous-maillages de grandes feuilles au premier plan droit) et `temple-cloth-banner-single.pak` (`8` bannières × `2` sous-maillages au fond), avec leurs matrices de placement et textures `(dictionary-upgraded)`.
- **Rendu Vulkan zéro-readback** ([temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h)) : **33 maillages** (`46 925` sommets, `59 480` triangles, **715 niveaux de mipmaps**), `realtime frame=1 gpu-ms=1.84`.
- **Tests unitaires** ([u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp)) : validation du décodage et des placements `SimpleActor`.

Validation (build MSYS2 complet `bb47f87` + C10) :
- Natif `scratch/run_native_test.ps1 6` : `Presenter: vulkan`, `zero-readback direct texture active`, `session meshes=33`, `Vulkan trilinear mipmaps uploaded=715`, **805/805** assertions (`EngineTest`), code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **803/803**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier C9) : Upgrade dictionnaire 2048 & lianes/feuillages haute résolution (`283` mipmaps)

[Galerie autonome Chantiers A2 à C9](preuves_avancement/2026-11-14/preuves_avancement.html) (**17** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Scène 3D menu-temple Chantier C9 avec lianes 2048x2048 et 2048x1024](preuves_avancement/2026-11-14/native-menu-temple-c9.png)

Correction de l'upgrade dictionnaire sur les textures de feuillage/lianes (`Submesh14` et `Submesh26`) de `menu-temple` :
- **Cause prouvée** ([texture_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/texture_preview.cpp)) : `u2_native_FindDictionaryTextureDescriptor` rejetait les textures de largeur `> 1024` et le layout linéaire BGRA8 (`format == 87`, flags `0x01000000`) des cartes de transparence des lianes, bloquant `Submesh14` en `64x64` et `Submesh26` en `64x32`.
- **Résultat** : limite bornée portée à `2048` et validation exacte des mipmaps BGRA8 (`format == 91`/`87`). Les 13/13 sous-maillages de `menu-temple` passent en `(dictionary-upgraded)` (`Submesh14` `2048x2048`, `Submesh26` `2048x1024`, **283 niveaux de mipmaps** uploadés sur Vulkan zéro-readback), révélant les lianes vertes détaillées.
- **Tests unitaires** ([u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp)) : validation de la chaîne `2048x1024` BGRA8 sRGB/linéaire et rejets des bornes dépassées ou tronquées.

Validation (build MSYS2 complet `e7bee92` + C9) :
- Natif `scratch/run_native_test.ps1 6` : `Presenter: vulkan`, `zero-readback direct texture active`, `Vulkan trilinear mipmaps uploaded=283`, **788/788** assertions (`EngineTest`), code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier C8) : Présentation Vulkan directe zéro-readback (`SDL_Renderer("vulkan")`)

[Galerie autonome Chantiers A2 à C8](preuves_avancement/2026-11-14/preuves_avancement.html) (**16** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Scène 3D menu-temple Chantier C8 en présentation Vulkan directe zéro-readback](preuves_avancement/2026-11-14/native-menu-temple-c8.png)

Suppression du readback CPU (`vkCmdCopyImageToBuffer` + staging + `SDL_UpdateTexture`) pour `menu-temple` via partage direct du périphérique et de la `VkImage` entre `SDL_Renderer("vulkan")` et `VulkanTempleSession` :
- **Renderer SDL3 Vulkan partagé** ([engine_context.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/engine_context.h)) : initialisation prioritaire de `SDL_CreateRenderer(m_window, "vulkan")` (hors `BB_NATIVE_CPU_PREVIEW=1`), avec repli automatique sur `nullptr`.
- **Liaison `VkImage` zéro-readback** ([vulkan_temple_renderer.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.h), [temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h)) : `VulkanExternalDevice` non-possédant, `render_to_image(...)` transitionnant vers `VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL` et import direct dans `SDL_CreateTextureWithProperties` (`SDL_PROP_TEXTURE_CREATE_VULKAN_TEXTURE_NUMBER`), avec destruction de `m_solid_texture` avant `m_vulkan_session`.
- **Fidélité & replis** : capture identique bit-à-bit au C7 (SHA-256 `a4024701...`), repli readback/CPU préservé, et tests unitaires dans `u2_engine_tests.cpp`.

Validation (build MSYS2 complet `a62c234` + C8) :
- Natif `scratch/run_native_test.ps1 6` : **767/767** assertions C++23 (`EngineTest`), `Presenter: vulkan`, `zero-readback direct texture active`, `realtime frame=1 gpu-ms=3.37`, code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **765/765**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier C7) : Mipmaps réels (`273` niveaux) & filtrage trilinéaire Vulkan

[Galerie autonome Chantiers A2 à C7](preuves_avancement/2026-11-14/preuves_avancement.html) (**15** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Scène 3D menu-temple Chantier C7 avec 273 mipmaps et filtrage trilinéaire Vulkan](preuves_avancement/2026-11-14/native-menu-temple-c7.png)

Décodage complet de la chaîne de mipmaps (`mip_count`) des textures PS4 et activation du filtrage trilinéaire GPU :
- **Décodage multiniveau** ([texture_preview.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/texture_preview.h), [package_manager.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp)) : `u2_native_DecodeTextureMipChain` décode tous les niveaux `0 .. mip_count - 1` pour les formats `71`/`72` (BC1), `83` (BC5) et `87`/`91` (ThinBGRA8).
- **Upload & sampler Vulkan** ([vulkan_temple_renderer.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.h), [temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h)) : **273 niveaux de mipmaps** uploadés sur `NVIDIA GeForce RTX 4080 SUPER` avec `VK_SAMPLER_MIPMAP_MODE_LINEAR` (`realtime gpu-ms=0.71..0.83`), tout en conservant le repli CPU intact.

Validation (build MSYS2 complet `f207566` + C7) :
- Natif `scratch/run_native_test.ps1 6` : **764/764** assertions C++23 (`EngineTest`), `Vulkan trilinear mipmaps uploaded=273`, code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **765/765**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier C6) : Boucle Vulkan temps réel & caméra animée sur `menu-temple`

[Galerie autonome Chantiers A2 à C6](preuves_avancement/2026-11-14/preuves_avancement.html) (**14** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Scène 3D menu-temple Chantier C6 en boucle Vulkan temps réel avec caméra animée](preuves_avancement/2026-11-14/native-menu-temple-c6.png)

Passage du rendu GPU Vulkan offscreen en boucle temps réel avec caméra animée :
- **Session Vulkan RAII persistante** ([vulkan_temple_renderer.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.h)) : `VulkanTempleSession` conserve device, pipeline, maillages, textures et staging buffer entre les frames (`gpu-ms=0.58..0.60` en régime établi sur `NVIDIA GeForce RTX 4080 SUPER`).
- **Caméra animée & texture streaming** ([temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h)) : respiration sinusoïdale douce autour de `|_cam_start_1|_cam_start_Shape1` (désactivable via `BB_NATIVE_STATIC_CAMERA=1`, identique pixel pour pixel à C5 en mode statique), mise à jour continue sur `SDL_TEXTUREACCESS_STREAMING` et repli CPU préservé.

Validation (build MSYS2 complet `04d1f12` + C6) :
- Natif `scratch/run_native_test.ps1 6` : **734/734** assertions C++23 (`EngineTest`), `[U2 Native Vulkan] realtime frame=1..111 gpu-ms=0.58..3.09`, code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier C5) : Rendu GPU Vulkan offscreen de `menu-temple`

[Galerie autonome Chantiers A2 à C5](preuves_avancement/2026-11-14/preuves_avancement.html) (**13** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Scène 3D menu-temple Chantier C5 rendue par GPU Vulkan offscreen](preuves_avancement/2026-11-14/native-menu-temple-c5.png)

Migration du rendu 3D `menu-temple` vers un pipeline GPU Vulkan offscreen (avec repli automatique vers le rasteriseur CPU) :
- **Shaders SPIR-V embarqués** ([temple.vert](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.vert), [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag)) compilés via `glslc` : projection caméra, base tangente `(T, B, N)`, alpha-cutout `discard`, normal maps BC5, irradiance SH L2 et tone-mapping Reinhard.
- **Renderer Vulkan** ([vulkan_temple_renderer.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.h), [temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h)) : rendu des `13` maillages sur `NVIDIA GeForce RTX 4080 SUPER` (`gpu-ms=3.78`, `cache-ms=411` au total contre `~2770 ms` sur CPU), avec fidélité colorimétrique quasi-identique au C4 (`0.1078/255`).

Validation (build MSYS2 complet `7791f40` + C5) :
- Natif `scratch/run_native_test.ps1 6` : **723/723** assertions C++23 (`EngineTest`), `active path=Vulkan`, code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier C4) : `LIGHT_TABLE_1` (`874` light probes SH L2) sur `menu-temple`

[Galerie autonome Chantiers A2 à C4](preuves_avancement/2026-11-14/preuves_avancement.html) (**12** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Scène 3D menu-temple Chantier C4 éclairée par les 874 light probes SH L2 de LIGHT_TABLE_1](preuves_avancement/2026-11-14/native-menu-temple-c4.png)

Décodage de `LIGHT_TABLE_1` dans `menu-temple.pak` (`login[8]`, magic `0x00012345`) et intégration à l'aperçu natif :
- **Décodeur `u2_native_ReadLightTable`** ([level_resources.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/game/loading/level_resources.h), [package_manager.{h,cpp}](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp)) : lecture des **874 light probes** (`240` octets / `60` floats : position monde, deux jeux SH L2 RGB de `27` floats et `3` floats de visibilité ciel), `dynamic_light_count == 0`, validation des bornes et de la finitude.
- **Irradiance SH L2 par pixel** ([temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h), [preview_depth.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/preview_depth.h)) : interpolation des `K=4` probes les plus proches en distance inverse par sommet, évaluation SH L2 avec les normales BC5 par pixel et tone-mapping Reinhard avant conversion sRGB (avec repli Gouraud si aucune probe n'est disponible).

Validation (build MSYS2 complet `58d26a1` + C4) :
- Natif `scratch/run_native_test.ps1 6` : **703/703** assertions C++23 (`EngineTest`), `LIGHT_TABLE_1 decoded=1 probes=874 dynamic=0`, code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **709/709**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre — Chantier C3 : normal maps BC5

[Galerie autonome C3](preuves_avancement/2026-11-14/preuves_avancement.html) : capture framebuffer réelle inspectée, PNG embarqué vérifié octet pour octet.

![Normal maps du temple](preuves_avancement/2026-11-14/native-menu-temple-c3.png)

13 maillages avec `g_tNormalMap` mis à niveau depuis `chunk-21-tstrm` ; 58/60 images résidentes décodées, 228 352 pixels. Base tangente UV et normales interpolées en perspective, lumière du viewer (ambient 0.22, diffuse 0.78), repli Gouraud si UVs dégénérés. Relief visible des pierres et frises ; aperçu CPU statique sans lightmaps ni ombres portées.

Build incrémental natif MSYS2 réussi ; EngineTest 679/679, sortie 0 après 6 secondes, sans faute ni nouvelle assertion. [Journal](preuves_avancement/2026-11-14/validation-c3-native.txt). Aucun lancement hybride ni build complet, conformément au périmètre demandé.

## 14 novembre (Chantier C2) : `13/13` maillages `menu-temple` texturés (`ThinBGRA8` 87/91 & découpe alpha des lianes)

[Galerie autonome Chantiers A2 à C2](preuves_avancement/2026-11-14/preuves_avancement.html) (**10** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Scène 3D menu-temple Chantier C2 avec 13/13 sous-maillages texturés et lianes découpées par alpha](preuves_avancement/2026-11-14/native-menu-temple-c2.png)

Décodage du 13ᵉ maillage de `menu-temple` (`Submesh26`, lianes suspendues `tmp-hanging-vine-color.tga` + `tmp-hanging-vine-trans.tga`) :
- **Décodeur `ThinBGRA8` (`87` / `91`)** dans [texture_preview.{h,cpp}](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/texture_preview.h) et [package_manager.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp) : détuilage Morton `8×8` des pixels `BGRA` 32 bits (`46/60` images résidentes décodées dans `menu-temple.pak`).
- **Masque de transparence & alpha-cutout** dans [temple_preview.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h) et [preview_depth.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/preview_depth.h) : composition du canal `-trans.` sur l'alpha de `g_tColorMap` et rejet des pixels `alpha < 128` avant écriture du Z-buffer (**13/13 maillages texturés**, `5 803 707` échantillons).

Validation (build basé sur `18bfd2e` + C2, `out/uncharted2-native.exe` SHA-256 `daade4d6...`) :
- Natif `scratch/run_native_test.ps1 6` : **673/673** assertions C++23 (`EngineTest`), `textured meshes=13`, code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **679/679**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier C1) : texturage multi-maillages `menu-temple` (`12/13` maillages, `11` mis à niveau)

[Galerie autonome Chantiers A2 à C1](preuves_avancement/2026-11-14/preuves_avancement.html) (**9** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Scène 3D menu-temple Chantier C1 avec 12/13 sous-maillages texturés en haute résolution](preuves_avancement/2026-11-14/native-menu-temple-c1.png)

Généralisation de la résolution `g_tColorMap` et de la mise à niveau `chunk-21-tstrm` à tous les sous-maillages de `menu-temple` dans [temple_preview.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h) :
- **Suppression du filtre `Submesh21`** : chaque maillage ayant ses UVs et une référence `g_tColorMap` BC1 valide (`71` / `72`) est texturé (**12/13 maillages**, `5 514 708` échantillons texturés).
- **Mise à niveau dictionnaire générique** : **11/12** maillages texturés sont passés automatiquement en haute résolution (`256×256`, `512×512`, `1024×1024`) depuis `chunk-21-tstrm` avec vérification octet pour octet du mip résident.
- **Repli propre** : le dernier maillage (bannières verticales non BC1) conserve l'éclairage Gouraud uni.

Validation (build basé sur `62f271d` + C1, `out/uncharted2-native.exe` SHA-256 `23975208...`) :
- Natif `scratch/run_native_test.ps1 6` : **672/672** assertions C++23 (`EngineTest`), code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **678/678**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier B1) : 110 pages de `menu.bin`, contrôles d'options (`type=0/3/5/6`) et défilement

[Galerie autonome Chantiers A2 à B1](preuves_avancement/2026-11-14/preuves_avancement.html) (**8** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Sous-menu PAGE_CONTROLS Chantier B1 avec en-têtes type=0, slider 50% type=5 et toggles type=3](preuves_avancement/2026-11-14/native-menu-controls-b1.png)

Ouverture complète de l'arborescence de `menu.bin` et prise en charge des contrôles d'options dans [menu_preview.{h,cpp}](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.h), [title_preview.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/title_preview.h) et [engine_context.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/engine_context.h) :
- **110 pages chargées** depuis `menu.bin` (toutes les sous-pages `Options`, `Bonus`, `Chapitres`, `Audio`, `Vidéo`, `Commandes`, `Jouabilité` `0x8917D4AD`).
- **Contrôles `type=0/3/5/6`** : en-têtes de section (`type=0` non sélectionnables), toggles `< Oui > / < Non >` (`type=3`), sliders `0%..100%` (`type=5`) et combos multi-valeurs (`type=6`), pilotables aux flèches Gauche/Droite (`A`/`D`).
- **Défilement vertical** : fenêtrage à `10` lignes visibles dans `DrawBox` pour les pages longues (`PAGE_CONTROLS`, `PAGE_AUDIO_OUTPUT`).

Validation (build basé sur `021d8a5` + B1, `out/uncharted2-native.exe` SHA-256 `a3c58ec3...`) :
- Natif `scratch/run_native_test.ps1 6` : **672/672** assertions C++23 (`EngineTest`), code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **678/678**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier A5) : texture `edge-shadow` et passes `MenuDrawer::DrawBox`

[Galerie autonome Chantiers A2 à A5](preuves_avancement/2026-11-14/preuves_avancement.html) (**7** captures framebuffer 1920×1080 embarquées, ordre chronologique croissant).

![Sous-menu PAGE_PROFILE Chantier A5 avec texture edge-shadow tuilée et liserés chauds MenuDrawer::DrawBox](preuves_avancement/2026-11-14/native-menu-profile-a5.png)

Ajout des passes manquantes de `MenuDrawer::DrawBox` (`out/big2/eboot.elf` `0x005B8710`) dans `src/u2_engine/ndlib/io/package_manager.{h,cpp}` et `src/u2_standalone/title_preview.h` :
- **Décodage de `general/menu/menu-edge`** depuis `menu.pak` `TEXTURE_TABLE` : paire `art/general/menu/edge-shadow.tga/128BB450FF1FC61D.ndb` (couleur) + `art/general/menu/edge-shadow-alpha.tga/BCB9E15BA819491A.ndb` (alpha) via `u2_cpp_PackageMgr_LoadNativeMenuEdgePreview`.
- **Passe 2 (`0x005B8E43–0x005B8F3D`)** : liserés supérieur et inférieur chauds (`#D1B18A` / `0x18848035`).
- **Passe 3 (`0x005B8FD0–0x005B917E`)** : quad tuilé `SDL_RenderTextureTiled` avec facteur UV `0.0140625f` (`0x00E61D6C`) et teinte `0xF1AF1CF1` (`0.3412, 0.2824, 0.2039, 0.4941` depuis `0x00E33030`).

Validation (build basé sur `8835c11` + A5, `out/uncharted2-native.exe` SHA-256 `d69fddfc...`) :
- Natif `scratch/run_native_test.ps1 6` : **668/668** assertions C++23 (`EngineTest`), code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **674/674**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier A4) : palette `MenuStyle` (`0x005796B0`), courbes d'easing `0..5` et transitions fluides `0.2s`

[Galerie autonome Chantiers A2, A3 &amp; A4](preuves_avancement/2026-11-14/preuves_avancement.html) (**6** captures framebuffer 1920×1080 embarquées).

![Écran-titre natif Chantier A4 avec couleur MenuStyle 0x00E32FE0 et fondu d'entrée 0.2s](preuves_avancement/2026-11-14/native-menu-root-a4.png)

![Sous-menu PAGE_PROFILE Chantier A4 avec sélection sable-doré 0x00E32FE0 et entrées inactives parchemin 0x00E330B0](preuves_avancement/2026-11-14/native-menu-profile-a4.png)

Remplacement des couleurs hardcodées du viewer (`gold` / `muted`) et des sauts instantanés par le modèle `MenuStyle` extrait de `out/big2/eboot.elf` :
- **Palette `MenuStyle` (`0x005796B0`)** : entrées inactives en parchemin doux `0x00E330B0` (`sRGB 0.7725, 0.7608, 0.7098, 0.80`) et sélection en sable-doré `0x00E32FE0` (`sRGB 0.8196, 0.6941, 0.5412, 1.0`), ainsi que les couleurs par défaut `0x00E33210..20` et la transformation `GetTextStyleById` (`0x00579EC0`).
- **6 courbes d'easing (`0x005C3C00`)** : `Cosine`, `QuadIn`, `QuadOut`, `Linear`, `Smoothstep` et `Scaled02` (`0.2 s` = `0x00E61FA0`).
- **Transitions fluides `tick(dt_sec)`** : fondu d'entrée de page (`Smoothstep` sur `0.2 s`) et interpolation du focus par contrôle (`Cosine` sur `0.2 s`) pilotés par `SDL_GetTicks()` dans `engine_context.h`.

Validation (build basé sur `27079bb` + A4, `out/uncharted2-native.exe` SHA-256 `011e3f0b...`) :
- Natif `scratch/run_native_test.ps1 6` : **667/667** assertions C++23 (`EngineTest`), code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **673/673**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier A3) : constantes exactes `MenuDrawer::DrawBox`, titre `1.25×` blanc pur et ombres `eboot.elf`

[Galerie autonome Chantiers A2 &amp; A3](preuves_avancement/2026-11-14/preuves_avancement.html) (**4** captures framebuffer 1920×1080 embarquées).

![Écran-titre natif Chantier A3 avec copyright ancré à 642 et ombre proportionnelle](preuves_avancement/2026-11-14/native-menu-root-a3.png)

![Sous-menu PAGE_PROFILE Chantier A3 avec dégradé noir pur SDL_RenderGeometry sans bordure beige](preuves_avancement/2026-11-14/native-menu-profile-a3.png)

Remplacement des approximations du viewer par les constantes extraites de `out/big2/eboot.elf` :
- **Panneau `MenuDrawer::DrawBox`** (`0x005B8710`, `0x00E61D18–0x00E61D54`) : rendu `SDL_RenderGeometry` noir pur `(0, 0, 0)` avec fondu haut `24.0f`, corps alpha `0.65f`, fondu bas `40.0f` et suppression de la bordure rectangle beige.
- **Titre & Copyright** (`0x005A4B3F`, `0x005A4250`) : titre blanc pur `(255, 255, 255, 255)` à l'échelle `1.25×`, copyright échelle `0.65f` ancré à `bottom = 642.0f` (720p).
- **Ombres portées** (`0x0059DA46`, `0x0057A9B7`) : `shadow_offset = 3.0f` (`4.0f` sur contrôles) et `shadow_alpha = 1.0f`.

Validation (build basé sur `d8f9b35`, `out/uncharted2-native.exe` SHA-256 `a0533eb5...`) :
- Natif `scratch/run_native_test.ps1 6` : **653/653** assertions C++23 (`EngineTest`), code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **659/659**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## 14 novembre (Chantier A2) : géométrie `1280×720` `MenuPage`, masquage du logo hors titre et panneau `DrawBox`

[Galerie autonome Chantier A2](preuves_avancement/2026-11-14/preuves_avancement.html) (**2** captures framebuffer 1920×1080 embarquées).

![Écran-titre natif en repère virtuel 1280×720 avec logo 1024×256 et mentions légales](preuves_avancement/2026-11-14/native-menu-root.png)

![Sous-menu PAGE_PROFILE sans grand logo avec panneau sombre centré et invites ancrées](preuves_avancement/2026-11-14/native-menu-profile.png)

Le calcul de géométrie `u2_native_ComputeMenuPageLayout` (`src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}`) et le rendu dans `src/u2_standalone/title_preview.h` appliquent les règles extraites de `out/big2/eboot.elf` :
- **Repère virtuel `1280.0f × 720.0f`** (`MenuHost::Draw` `0x005D130D–0x005D1370`) mis à l'échelle vers la sortie (`1920×1080`).
- **Visibilité du logo** (`MenuPage::DrawSinglePage` `0x005A611E` & `MenuDrawer::BuildIcon` `0x005BC6B6`) : `general/menu/menu-logo` (`1024×256` en `(128, 25)` 720p) n'est affiché que sur `PAGE_ROOT_MAIN` (`0x37656388`), et masqué sur `PAGE_PROFILE` et ses sous-pages.
- **Panneau centré `MenuDrawer::DrawBox`** (`0x005A2670`, `0x005A6341`, `0x005B8710`) : lorsque `(page_flags & 0x81000) == 0` hors écran-titre, la boîte sombre semi-transparente est centrée dans `1280×720` avec bandeau de titre de `50.0f` et séparateur, et les invites `|X|` / `|C|` (`MenuPage::DrawPrompts` `0x005A50F2`) sont ancrées juste sous le bord inférieur droit du panneau (`prompts_y = page_box_rect.y + page_box_rect.h + 15.0f`).

Validation (build basé sur `395a205`, `out/uncharted2-native.exe` SHA-256 `fb1f6feb...`) :
- Natif `scratch/run_native_test.ps1 6` : **650/650** assertions C++23 (`EngineTest`), code de sortie **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **656/656**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- Captures SDL 1920×1080 inspectées visuellement (`native-menu-root.png` SHA-256 `b82b0b8a...` ; `native-menu-profile.png` SHA-256 `80224a8c...`).

## 14 novembre (Chantier A) : habillage fidèle `MenuDrawer` et icônes `symbol3.fnt`

[Galerie autonome mise à jour](preuves_avancement/2026-11-13/preuves_avancement.html)
(référence hybride, premier aperçu natif, `main.fnt`, listes post-X, machine à états live, écran-titre épuré et `PAGE_PROFILE` fidèle avec `symbol3.fnt` — **7** images embarquées).

![Écran-titre natif épuré avec icône Croix bleue symbol3.fnt et mentions MENU_LEGAL_COPYRIGHT](preuves_avancement/2026-11-13/04-menu-fidele-ecran-titre-symbol3.png)

![Sous-menu PAGE_PROFILE flottant avec sélection dorée et invites X/O symbol3.fnt](preuves_avancement/2026-11-13/05-menu-fidele-page-profil-symbol3.png)

L'analyse binaire de `out/big2/eboot.elf` et des assets d'interface achève le retrait de l'habillage de diagnostic dans le viewer natif :
- Décodage natif de la police d'icônes PlayStation `u2data/data/fonts/ps4/symbol3.fnt` + `symbol3_00.tga` (slot 2 de `g_apFonts` `0x0144E640` chargé en `0x003F6E81`, **32** glyphes `chnl=15` `packed=0`, TGA 512×512 BGRA32 origine bas-gauche `tga[17]=0x08`) via `src/u2_engine/ndlib/render/ngen/font_preview.{h,cpp}` et `src/u2_standalone/bitmap_font_preview.h`.
- Substitution des balises `|ENTER|` / `|X|` (glyphe `5`, Croix bleue), `|C|` / `|BACK|` (glyphe `2`, Rond rouge), `|S|` (`3`) et `|T|` (`4`) prouvée dans `Font::DrawText` (`0x00CCB270–0x00CCB450`).
- Décodage dans `menu_preview.{h,cpp}` des champs `+0x20/+0x28` (`MENU_LEGAL_COPYRIGHT` `0xC313D6F2` sur `PAGE_ROOT_MAIN`), `+0x34` (`page_flags` bit `0x1` testé en `0x005A4F75` pour masquer les invites standard) et `+0x40/+0x44` (`layout_x`, `layout_y`).
- Rendu `MenuDrawer` dans `src/u2_standalone/title_preview.h` sans panneau noir, ni bandeau bas, ni fil d'Ariane, ni chevrons `> <`, ni encadré doré : `PAGE_ROOT_MAIN` affiche le logo, `"Appuyer sur [Croix bleue] pour commencer"` et les mentions légales enveloppées ; les sous-pages flottent avec ombres portées, sélection dorée (`240, 200, 40`) et invites `|X| SÉLECTIONNER` / `|C| RETOUR` en bas à droite.

Validation (build basé sur `23bba9a`, `out/uncharted2-native.exe` SHA-256 `70ccfffb...`) :
- Natif `scratch/run_native_test.ps1 6` : **643/643** assertions C++23 (dont Étape 21), full-body **831**, code **0**.
- Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log`) : SelfTest **886**, full-body **831**, EngineTest **649/649**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- Captures SDL 1920×1080 inspectées visuellement (`04-menu-fidele-ecran-titre-symbol3.png` `1 940 310` o SHA-256 `12474b47...` avec `BB_NATIVE_CAPTURE_PAGE=ROOT` ; `05-menu-fidele-page-profil-symbol3.png` `1 918 767` o SHA-256 `d19d5dbd...` avec `BB_NATIVE_CAPTURE_PAGE=PROFILE`, où `Bonus` est doré par survol pointeur initial sur l'écran secondaire). Voir [preuves et limites](NATIVE_TITLE_SCREEN_PREVIEW.md).

## 14 novembre : machine à états interactive `MenuHost` (pile de pages, sauvegardes `SAVEDATA` et navigation live)

[Galerie autonome précédente](preuves_avancement/2026-11-13/preuves_avancement.html)
(machine à états live interactive ajoutée).

![Machine à états interactive MenuHost sur PAGE_PROFILE avec curseur actif](preuves_avancement/2026-11-13/03-menu-interactif-pile-pages.png)

La machine à états hôte `U2NativeMenuStateMachine` (`src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}`)
reproduit le modèle `MenuHost` de `out/big2/eboot.elf` (`0x005CB990 TransitionToPage`,
`0x005C88CE` Sélection, `0x005C8D90` Retour) sur les pages vérifiées de
`dc1/ps4/menu.bin` et `core.psarc:text1/ps4/3.common` :
- Détection de présence profil et campagne sur `SAVEDATA02P/USR-DATA` et
  `SAVEDATA020/USR-DATA` (somme des octets `0xCD..0xD6` inclus, orientant
  `PAGE_ROOT_MAIN` `0x37656388` vers `PAGE_PROFILE` `0x82D5C00B` vs
  `PAGE_NEWPROFILE` `0x11FEFB39` et résolvant `BUTTON_CONTINUE` `0x161522F1`
  entre `"Continuer"` et `"Jouer"`).
- Décodage des cibles de navigation (`+0x48` `target_page_name`, `+0x50`
  `target_page_id`) et chargement des sous-pages `PAGE_INGAME_OPTIONS`
  (`0xB793B4B2`), `PAGE_BONUSES` (`0x22D667C0`), `PAGE_CHAPTERS` (`0xBE2C8B4B`)
  et `PAGE_MULTIMEDALS` (`0xACE1A9D5`).
- Pile de pages avec conservation du curseur par page et saut automatique des
  séparateurs et éléments non `type == 2` (`Entrée`/`X`/`Espace`, flèches/`ZQS`D,
  `Retour arrière`/`Échap`, survol/clic souris et bascule `F1`). Les actions
  gameplay (`Nouvelle partie`, `Charger partie`, `Continuer / Jouer`, `Options
  de jeu`, `Commencer chapitre`) et les feuilles/listes dynamiques non portées
  (`PAGE_CONTROLS`, `LIST_MEDALS`, etc.) restent explicitement différées sans
  simulation. Disposition du panneau, fil d'Ariane, couleurs et bandeau de
  surbrillance restent des conventions du viewer.

Validation (build basé sur `01ddd0a`, `out/uncharted2-native.exe` SHA-256
`967d194e...`) : natif **606/606** (dont Étape 20), sortie **0** après six
secondes ; séquence interactive automatisée Win32 (`Entrée` -> `PAGE_PROFILE`,
`Bas`×2 -> `cursor=3` « Nouvelle partie » en sautant le séparateur 2, capture
réelle `>= 1800 ms`, puis `Options` -> `PAGE_INGAME_OPTIONS` -> `Retour` ->
`F1` `hidden`/`visible`), sortie **0** ; hybride `scratch/run_test.ps1 6`
(`bb-probe.exe`, `user/last_run.log`) **612/612**, SelfTest **886**, full-body
**831**, zéro crash ni Guest fault jusqu'à `STOPPED_AFTER_TIMEOUT`. Capture SDL
1920×1080 inspectée visuellement (PNG `1 453 587` octets, SHA-256 `24376828...`).
Voir [preuves et limites](NATIVE_TITLE_SCREEN_PREVIEW.md).

## 14 novembre : listes du menu après X vérifiées dans `menu.bin` + `core.psarc:3.common`

[Galerie autonome mise à jour](preuves_avancement/2026-11-13/preuves_avancement.html)
(référence hybride, premier aperçu natif, capture `main.fnt` et listes post-X intégrés — 4 images embarquées).

![Listes du menu après X vérifiées avec main.fnt](preuves_avancement/2026-11-13/02-menu-apres-x-verifie.png)

L'analyse binaire de `out/big2/eboot.elf` (`0x005CB5B7` sur `PAGE_ROOT_MAIN`
`0x37656388` / `BUTTON_TITLE_START` `0x2BBBB5C5`, puis transition
`0x005C8DAB` -> `0x005CB990`) établit la bifurcation post-X vers deux pages de
`dc1/ps4/menu.bin` : **`PAGE_PROFILE`** (`0x82D5C00B` en `0x005CB851` si
profil/sauvegarde présent, titre `DÉMARRER` `0x317D0541`, **7** contrôles dont
un séparateur à l'index 2 et la source dynamique `16/0` `0x005ACAB0`
`Continuer / Jouer`) et **`PAGE_NEWPROFILE`** (`0x11FEFB39` en `0x005CB807` sans
profil, **4** contrôles dont `Médailles `). Toutes les chaînes françaises et de
navigation (`[X] SÉLECTIONNER`, `[O] RETOUR`, `Menu titre`) sont lues depuis
`core.psarc:text1/ps4/3.common` (entrée 46 à `0x410000`, `87 097` octets en
blocs bruts `[0, 21561]`) et rendues avec `main.fnt` via
`src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}` et
`src/u2_standalone/title_preview.h`. La disposition en deux cartes, les couleurs
et l'affichage statique sans transitions restent des conventions du viewer.

Validation (build basé sur `deda6fc`, `out/uncharted2-native.exe` SHA-256
`f840127d...`) : natif **552/552** (dont Étape 19), sortie **0** après six
secondes ; basculement `F1` (`hidden` / `visible`) validé, sortie **0** ; hybride
**558/558**, SelfTest **886**, full-body **831**, `77 824` copies scalaires GPU,
zéro crash ni Guest fault jusqu'à fermeture manuelle de la fenêtre au-delà de
30 s (`user/last_run.log`). Capture SDL 1920×1080 inspectée visuellement (PNG
`1 698 838` octets, SHA-256 `f28b58aa...`). Voir
[preuves et limites](NATIVE_TITLE_SCREEN_PREVIEW.md).

## 14 novembre : police réelle `main.fnt` prouvée dans `eboot.elf` et rendue sur l'écran-titre natif

[Galerie autonome mise à jour](preuves_avancement/2026-11-13/preuves_avancement.html)
(référence hybride, premier aperçu natif et capture `main.fnt` intégrés).

![Écran-titre natif avec la police réelle main.fnt](preuves_avancement/2026-11-13/title-screen-main-font-capture.png)

L'analyse binaire de `out/big2/eboot.elf` prouve que le menu utilise réellement
`main.fnt` (`Adelon-Serial DB`, **183** glyphes, **592** paires de crénage,
atlas `main_00.tga` 256×128 packé sur 4 plans B/G/R/A, chargée en slot 1 de
`g_apFonts` `0x0144E640` par `0x003F68C0`). `game3.fnt` (`0x003FE000`) n'est
lié qu'à la commande debug `reloadfont` (`0` appelant direct, texture absente).
Le texte UTF-8 (`™`, `©`, invitation française et barre d'état) est désormais
rendu par cet atlas réel dans `title_preview.h`, tandis que le placement, l'icône
croix géométrique (`symbol3.fnt` réservé aux codes ≤ 14), l'ombre et l'inversion
verticale du logo restent des conventions du viewer.

Validation (build basé sur `bdda25c`, `out/uncharted2-native.exe` SHA-256
`03baee31...`) : natif **501/501**, sortie **0** après six secondes ; basculement
`F1` (`hidden` / `visible`) validé, sortie **0** ; hybride **507/507**, SelfTest
**886**, sandbox **831**, zéro crash ni Guest fault jusqu'à fermeture manuelle
de la fenêtre au-delà de 30 s (`user/last_run.log`). Capture SDL 1920×1080
inspectée visuellement (PNG SHA-256 `d307c00b...`). Voir
[preuves et limites](NATIVE_TITLE_SCREEN_PREVIEW.md).

## 13 novembre : premier écran-titre sur le temple natif

[Galerie autonome du 13 novembre](preuves_avancement/2026-11-13/preuves_avancement.html),
avec référence hybride conservée et capture native.

![Premier écran-titre natif](preuves_avancement/2026-11-13/01-ecran-titre-natif.png)

Le logo réel **2048×512**, couleur BC1 et masque BC4, est décodé depuis
`menu.pak` après comparaison des deux chaînes aux images GPU originales.
L'invitation française et les mentions relevées apparaissent sur le temple.
Disposition et police restent provisoires ; l'invitation est statique et la
transition vers les options n'est pas portée. F1 permet de retrouver le décor seul.

Validation : natif **493/493**, sortie **0** après six secondes ; hybride
**499/499**, SelfTest et sandbox réussis, timeout attendu de **30 secondes**.
Test F1 de douze secondes réussi. Aucun crash ni nouvelle assertion.
Capture réelle SDL 1920×1080 du build basé sur `ad88d7b` avec cette évolution ;
empreinte dans la provenance. Voir [preuves et limites](NATIVE_TITLE_SCREEN_PREVIEW.md).

## Première étape : vrais sommets du temple

Capture conservée du premier aperçu validé, associé au commit `8199a62`.
Treize sous-meshes issus de `menu-temple.pak` : **12 383 positions**, dont
**11 576 visibles** depuis la caméra de départ.

![Nuage de sommets natif du temple](preuves_avancement/2026-11-12/01-temple-sommets.png)

## Deuxième étape : triangles en fil de fer

Nouvelle capture réalisée pour ce dossier sur la version `5c6750f`.
**13 680 triangles réels**, **24 130 arêtes visibles**. Les buffers d'indices
des treize sous-meshes ont été retrouvés dans les dessins du moteur original,
avec des indices de 16 bits et une topologie TriangleList sans primitive restart.

![Fil de fer natif du temple](preuves_avancement/2026-11-12/02-temple-fil-de-fer.png)

## Troisième étape : surfaces pleines avec profondeur

Capture du rendu associé au commit `f25a5f9` : les **13 680 triangles** sont
remplis avec un test de profondeur par pixel. Les surfaces proches masquent
celles derrière elles. L'image statique est calculée sur CPU puis présentée
par SDL ; les couleurs distinguent les sous-meshes, sans matériaux ni éclairage.
Espace parcourt les vues surfaces pleines, fil de fer et sommets.

![Surfaces pleines natives du temple](preuves_avancement/2026-11-12/03-temple-surfaces-pleines.png)

## Quatrième étape : relief éclairé depuis les normales

Capture du rendu associé au commit `f7447a3`. Les **12 383 normales** du PAK
pilotent un éclairage directionnel de prévisualisation : le visage de la statue,
les doigts, les bracelets et les moulures montrent désormais leur relief.
Les intensités sont interpolées avec correction de perspective.
Ce preset du viewer ne reproduit pas les lumières ou matériaux originaux ;
les textures et ombres portées ne sont pas encore présentes.

![Temple natif avec éclairage de prévisualisation](preuves_avancement/2026-11-12/04-temple-eclairage.png)

## Cinquième étape : première texture réelle décodée

La version `5273f81` décode le premier mip BC1 de la carte de couleur des
colonnes : **64 × 64, 4 096 pixels RGBA**. Ses 5 120 octets compressés, mipmaps
comprises, sont identiques à l'image GPU originale par SHA-256.
Le décodeur réordonne les blocs Thin1DThin et conserve les valeurs sRGB encodées.
Cette image est un asset décodé, pas une capture du menu texturé ; elle n'est
pas encore appliquée aux meshes. Aucune haute résolution n'est reconstruite.

![Texture de couleur des colonnes décodée en natif, mip résident 64×64](preuves_avancement/2026-11-12/05-colonnes-texture-bc1.png)

## Sixième étape : pierre texturée dans le framebuffer natif

La carte de couleur réelle du matériau « colonnes » est désormais appliquée
au sous-mesh 21 : les corniches et surfaces de pierre autour de la statue
montrent leurs détails gris, avec UV corrigés en perspective et répétition.
Le trajet UV/image/sampler est établi dans les shaders originaux capturés.

![Pierre texturée dans le rendu natif du temple](preuves_avancement/2026-11-12/06-temple-pierre-texturee.png)

Capture réelle SDL 1920×1080 du build basé sur `338d654` avec cette évolution,
identifié par SHA-256 dans `provenance.json`. Validation : natif **469/469**,
sortie **0** après six secondes ; hybride **475/475**, timeout attendu de
**30 secondes**, SelfTest et sandbox réussis. Aucun crash ni nouvelle assertion.

Limites : un seul mesh, premier mip résident **64×64**, filtre bilinéaire sans
anisotropie ni sélection LOD. L'éclairage reste celui du viewer et le matériau
original complet n'est pas reproduit. Les autres surfaces restent colorées.
Voir [preuves et méthode](NATIVE_TEMPLE_COLOR_SAMPLING.md).

## Septième étape : vraie texture de pierre 1024×1024

La même carte de couleur existe dans `chunk-21-tstrm.pak` en **1024×1024**.
Sa chaîne BC1 complète a été comparée octet pour octet à une image GPU
originale. Le viewer charge cette seule ressource et retrouve les détails
des moulures et du grain de pierre, sans agrandissement du 64×64.

![Pierre texturée en 1024×1024 dans le framebuffer natif](preuves_avancement/2026-11-12/07-temple-pierre-1024.png)

Capture réelle 1920×1080 du build basé sur `30aff7a` avec cette évolution,
identifié par SHA-256 dans `provenance.json`. Natif **484/484**, sortie **0**
après six secondes ; hybride **490/490**, timeout attendu de **30 secondes**.
SelfTest et sandbox réussis, aucun crash ni nouvelle assertion.

Le chargement est ponctuel et ciblé sur le même sous-mesh ; la politique de
streaming originale n'est pas portée. Le filtrage reste bilinéaire au premier
mip, sans choix LOD ni anisotropie. Voir [preuves et limites](NATIVE_TEMPLE_DETAILED_COLOR.md).

## Validation et provenance

| Contrôle | Résultat | Scénario |
| --- | --- | --- |
| Capture des surfaces pleines | 319/319 assertions, sortie 0 | Délai de 8 secondes atteint |
| Hybride au jalon surfaces pleines | 325/325 assertions, sans faute signalée | Timeout de 6 secondes |
| Stabilité des trois vues | 319/319 assertions, sortie 0 | 25 secondes, plusieurs cycles avec Espace |
| Capture éclairée | 349/349 assertions, sortie 0 | Délai de 8 secondes atteint |
| Validation hybride après éclairage | 355/355 assertions, sans faute signalée | Timeout de 6 secondes |
| Décodage BC1 natif | 414/414 assertions, sortie 0 | 6 secondes, dont le vrai bloc des colonnes |
| Validation hybride après BC1 | 420/420 assertions, sans faute signalée | Timeout de 6 secondes |

Les quatre premières images sont des captures réelles du framebuffer de
`uncharted2-native.exe`, en 1920 × 1080. La cinquième est une texture 64 × 64
produite par le décodeur C++ testé et inspectée visuellement.
La sixième est une nouvelle capture réelle du framebuffer, avec la première
carte de couleur appliquée à la géométrie.
La septième montre cette même surface avec sa carte originale 1024×1024.
La conversion BMP vers PNG ne comporte aucune retouche.

- [Journal de la nouvelle capture](preuves_avancement/2026-11-12/validation-native.txt).
- [Journal des surfaces pleines et des trois modes](preuves_avancement/2026-11-12/validation-surfaces.txt).
- [Journal de la capture éclairée](preuves_avancement/2026-11-12/validation-eclairage.txt).
- [Journal natif du décodage BC1](preuves_avancement/2026-11-12/validation-bc1.txt).
- [Comparaisons des octets compressés aux images GPU originales](preuves_avancement/2026-11-12/bc1-gpu-matches.json).
- [Empreintes SHA-256 des images et de l'exécutable capturé](preuves_avancement/2026-11-12/provenance.json).
- [Preuves du nuage de points](NATIVE_TEMPLE_POINT_PREVIEW.md).
- [Validation des indices dans l'original](NATIVE_TEMPLE_TRIANGLE_INDICES.md).
- [Preuves du fil de fer et du clipping](NATIVE_TEMPLE_WIREFRAME.md).
- [Preuves des surfaces pleines et limites du viewer](NATIVE_TEMPLE_SOLID_PREVIEW.md).
- [Normales réelles du temple](NATIVE_TEMPLE_NORMALS.md).
- [Calcul et validation de l'éclairage de prévisualisation](NATIVE_TEMPLE_LIGHTING.md).
- [Décodage des pixels BC1 et limites](NATIVE_TEMPLE_BC1_PIXELS.md).
- [Chargement des 60 images résidentes par métadonnées](NATIVE_TEXTURE_TABLE_LOADING.md).
- [Liaison des 100 références de matériaux aux images](NATIVE_MATERIAL_IMAGE_BINDINGS.md).
- [Échantillonnage de la carte de couleur et trajet shader vérifié](NATIVE_TEMPLE_COLOR_SAMPLING.md).
- [Carte détaillée 1024×1024 et comparaison à l'image GPU originale](NATIVE_TEMPLE_DETAILED_COLOR.md).

Le pipeline GPU du jeu, les textures des autres surfaces, l'éclairage original
et les interactions du menu restent à porter. Hors du sous-mesh de pierre
texturé, les couleurs servent à distinguer les sous-meshes. Cet aperçu emploie la caméra
de départ et une lentille de référence capturée ; son affichage n'exécute aucun
octet de code PS4.
