# C115f — Transfert sRGB `#48 → #51`, rayon brouillard `#24` (`forward = 1`) et passe godrays demi-résolution `#27/#28` (`0xb4fa3a82`) sur `menu-temple`

Date : `2026-11-28` · Branche : `dev-native` · Base : `06cec99`

## 1. Hypothèse & Preuves
Suite à la capture stabilisée de `#48 0x3371ae8d` ([`c115f_3371ae8d.log`](../scratch/c115f_3371ae8d.log), draw 400, `vk_rasterizer.cpp` restauré à l'octet près `1840B40EE4D4CEDF`) prouvant que la LUT 3D `32×32×32` (`C[76] = 0`) et la balance RGB (`C[35] = 0`, `C[36..38] = (1,1,1)`, `C[40..42] = 0`) sont inactives sur `menu-temple`, l'audit `C115f` ([`c115f_audit_result.md`](../scratch/c115f_audit_result.md), délégué à Codex `gpt-6.2-sol`) a isolé trois écarts prouvés par les shaders PS4 :
1. **Transfert couleur `#48 → #51`** (`484cdbf5.glsl`) : `#48` stocke `pow(O, 1/2.2)` en UNORM8, puis `#51` applique `pow(R, 2.2)` vers `R8G8B8A8Srgb` (encodage sRGB final plutôt que `pow(O, 1/2.2)` en UNORM).
2. **Rayon brouillard `#24 0xe743d3d2`** : le raymarch 10 pas du bruit volumétrique PS4 avance selon un rayon de composante avant (`forward`) égale à `1`, alors que `temple.frag` utilisait un rayon normé à `1` (raccourcissant les pas hors axe).
3. **Passes godrays `#27` (`960×540`) + `#28` (`0xb4fa3a82`)** : le PS4 accumule les godrays en HDR demi-résolution `960×540` puis remonte en `1920×1080` par sélection guidée par la profondeur (évitant les fuites sur les silhouettes proches).

## 2. Modifications (implémentation déléguée à Codex `gpt-6.2-sol`)
- [`src/u2_standalone/shaders/post.frag`](../src/u2_standalone/shaders/post.frag) (+ `post_frag.inc`) : quantification UNORM8 `#48` + `pow(2.2)` → `srgbEncode` `#51`, tout en conservant la luma perceptuelle sRGB en alpha pour les seuils FXAA 3.11 Quality (`0.0833/0.166`) sur cible UNORM.
- [`src/u2_standalone/shaders/temple.frag`](../src/u2_standalone/shaders/temple.frag) (+ `temple_frag.inc`) : rayon de raymarch brouillard `rayStepDir = toFrag / z` (`forward = 1`) sur les vues perspectives.
- [`src/u2_standalone/shaders/godrays.frag`](../src/u2_standalone/shaders/godrays.frag), [`godrays_resolve.frag`](../src/u2_standalone/shaders/godrays_resolve.frag) (+ `godrays_frag.inc`, `godrays_resolve_frag.inc`, [`build_godrays.ps1`](../src/u2_standalone/shaders/build_godrays.ps1)) et [`vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) : cible HDR demi-résolution `960×540` (`godrays_half`) + passe `#28 0xb4fa3a82` de recomposition additive guidée par la profondeur pleine résolution avant les particules `#29`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : `+5` assertions `C115f` couvrant le transfert `#48 → #51` (`(78,75,55) → (77,74,52)`), le rayon brouillard hors axe et la passe `#27/#28` sans fuite au bord d'un occludeur.

## 3. Résultats & Validation
- `git diff --check` + build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- **Natif** (`scratch/run_native_test.ps1 5` avec `BB_NATIVE_CAPTURE`) : **1205/1205** assertions C++23 (`+5` assertions `C115f`), sortie `0`, exposition `1.0369`, `~2.1–2.7 ms` GPU/frame.
- **Hybride** (`scratch/run_test.ps1 15`) : **SelfTest 887**, **EngineTest 831 DC + 1177/1177**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- **Preuve visuelle** : [`c115f-menu-root.png`](preuves_avancement/2026-11-28/c115f-menu-root.png) · [`preuves_avancement.html#c115f-menu-root`](preuves_avancement/2026-11-28/preuves_avancement.html#c115f-menu-root).

## 4. Limites & Prochaine expérience (`C116`)
- Les écarts résiduels (éclairage indirect écran `fs_img7/8/9`, `attr1.a` variable par quad godray, pose statique de `title-vine-d`) relèvent des passes d'éclairage différé écran ou des animations de scène.
- **Prochaine étape (`C116` — Phase 1 audit)** : animations de l'arrière-plan `menu-temple` — feuilles (`title-vine-d`), drapeaux de prière (`temple-cloth-banner-single`) et pigeons (`pigeon-fma` / `SimpleActor`).
