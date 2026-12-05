# C118e — Re-skinning temps réel des 23 `SimpleActor` dans la boucle Vulkan (`menu-temple`)

## Hypothèse
En conservant pour chaque sous-mesh animé multi-frames un descripteur `U2NativeAnimatedActorRig` (index de mesh, `anim_package`, `anim_clip`, hiérarchie de joints, placement monde et `bind_mesh` avant skinning) issu de `u2_native_LoadLevelActorsPreview`, et en ré-évaluant le skinning LBS + tangentes + mise à jour du vertex buffer host-visible (`draw.vertex`) dans `VulkanTempleSession::render_frame` dès que `time != last_anim_time` (avec cache de matrices par clip/frame), tous les `SimpleActor` de `menu-temple` (pigeons, bannières, saule) s'animent en temps réel dans la scène et dans les deux cascades d'ombres, sans aucune exécution de code PS4 et avec 0 VUID Khronos.

## Changements
- **`src/u2_engine/ndlib/io/package_manager.h` & `package_manager.cpp`** :
  - Ajout de `U2NativeAnimatedActorRig` et du vecteur `U2NativeTitleActorsPreview::animated_rigs`.
  - Dans `load_level_actors_preview_impl`, enregistrement automatique des packages d'acteurs contenant un clip `ANIM` embarqué multi-frames (`u2_cpp_PackageMgr_RequestPackage(nullptr, asset.c_str())` pour `temple-cloth-banner-single` 201 f et `title-vine-d` 26 f) et émission d'un `U2NativeAnimatedActorRig` pour chaque sous-mesh skinné multi-frames (`34` sous-meshes sur les `23` `SimpleActor` de `menu-temple`).
- **`src/u2_standalone/vulkan_temple_renderer.h` & `vulkan_temple_renderer.cpp`** :
  - Paramètre optionnel `const std::vector<U2NativeAnimatedActorRig> *animated_rigs = nullptr` sur `VulkanTempleSession::create`.
  - Dans `VulkanTempleSession::render_frame`, lorsque `time != last_anim_time` : évaluation via `u2_cpp_PackageMgr_EvaluateNativeAnimAtTime` (avec `skin_cache` par paire `anim_package|anim_clip` pour ne décoder `temple-cloth-banner-single` qu'une seule fois par frame pour ses 8 instances), skinning LBS (`u2_native_SkinMeshLBS`), placement monde, recalcul des tangentes par triangle, et copie `vkMapMemory`/`memcpy`/`vkUnmapMemory` dans le vertex buffer host-visible `draw.vertex` avant `vkBeginCommandBuffer` (après synchronisation queue/fence).
  - À `time == 0.0f`, aucun re-skinning superflu n'est exécuté : le rendu initial est bit-à-bit identique à C118c.
- **`src/u2_standalone/temple_preview.h`** :
  - Transmission de `prep.animated_rigs` (décalés de `background_meshes`) à `VulkanTempleSession::create`.
  - Ajout de la variable optionnelle `BB_NATIVE_CAPTURE_TIME` permettant de capturer un framebuffer réel à un instant `t` donné (défaut inactif).
- **`src/u2_engine/u2_engine_tests.cpp`** :
  - Assertion `C118e` vérifiant `animated_rigs.size() >= 23` sur `menu-temple` (couvrant `anim-menu`, `temple-cloth-banner-single` et `title-vine-d`).
  - Assertion GPU `C118e` créant une `VulkanTempleSession` sur une bannière animée et vérifiant sous validation Khronos que `render(t = 1.5 s)` diffère de `render(t = 0.0 s)` (`> 50` pixels modifiés) et que le retour à `render(t = 0.0 s)` est bit-à-bit déterministe.

## Validation & Preuves
- `git diff --check` : propre.
- Build `-Target Native` (`-Wall -Wextra -Werror`) : **PASS** (0 avertissement).
- Validation Khronos ADR-007 (`BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `out/test-runs/native-eqnz227p/runtime.log`) :
  - **0 VUID / 0 erreur**, **1234/1234 PASS**, sortie `0`.
  - `[U2 Native Vulkan] C118e animated actor rigs=34`, `~4,8 ms` GPU en temps réel.
- Natif standard (`out/test-runs/native-w9803uci/runtime.log`) : **1229/1229 PASS**, sortie `0`, `~27–28 fps` en direct (`gpu-ms ~4,8–5,5 ms`).
- **Preuve visuelle réelle** (`t = 1,5 s`, `BB_ADR007_TONEMAP=1`, `BB_NATIVE_CAPTURE_TIME=1.5`, `out/test-runs/native-tr346kbt/runtime.log`) :
  - `docs/preuves_avancement/2026-12-01/c118e-realtime-anim-t15.png` (`1920×1080`, sans retouche).
  - Écart vs `c118c-banners-willow.png` (`t = 0,0 s`) : **`105 972` pixels modifiés (`> 3`)**, **`27 330` pixels fortement déplacés (`> 15`)**, `max_diff = 214,7` (saule en mouvement, bannières animées, pigeons, sans artefact ni géométrie corrompue).

## Limites et prochaine expérience
- Le re-skinning s'effectue sur CPU avant copie vers le VB host-visible (`~27–28 fps` en mode `menu-temple`, largement fluide pour les `34` sous-meshes) ; un skinning GPU (compute ou vertex shader) ne sera pertinent que pour des niveaux à forte densité d'acteurs.
- **Prochaine cible (Piste B)** : audit du sur-éclat `Ceiling_Godrays` (`+30` vs `bb-probe`), volumes de réflexion `#14 43b8ee5e` ou Palier 3 ADR-007 (`#21`).
