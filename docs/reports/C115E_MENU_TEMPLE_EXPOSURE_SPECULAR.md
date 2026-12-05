# C115e — Exposition PS4 `#40 04f81a8f` (`E = 1.03694546`), brouillard ciel prémultiplié `post.frag` et lobe spéculaire solaire `ndotl` sur `menu-temple`

Date : `2026-11-28` · Branche : `dev-native` · Base : `8b2e698`

## 1. Hypothèse & Preuves runtime / SPIR-V
L'audit `C115e` ([`c115e_audit_result.md`](../scratch/c115e_audit_result.md), délégué à Codex `gpt-6.2-sol`), complété par une capture bornée de `#40 04f81a8f` sur `bb-probe.exe` ([`c115e_04f81a8f_menu.log`](../scratch/c115e_04f81a8f_menu.log), `vk_rasterizer.cpp` restauré à l'octet près `1840B40EE4D4CEDF`) et la décompilation de `04f81a8f_0.spv` / `a3abc74e_0.spv`, a établi trois faits exacts :
1. **Exposition PS4 `#40 04f81a8f` sur `menu-temple`** (dispatch 400) : `bb-probe` passe `B0[28] = 0x80000000` (mode manuel actif), `B0[2] = 0.0`, `B0[5] = 0.0523400009f` (`0x3d566278`), d'où `E = exp2(0.0 + 0.0523400009f) = 1.03694546f` (`0x3f84baa1`, exact à 8 décimales avec le readback GPU `C38`). La scène `menu-temple` n'utilise pas d'auto-exposition adaptative ; l'heuristique `C52` (`0.194 / G`) surexposait le rendu (`1.23` en `C115d`).
2. **Brouillard ciel prémultiplié dans `post.frag`** : `sky_rgb` contient déjà `P * T`, mais `post.frag` appliquait `mix(col, sky_rgb, alpha)` (double prémultiplication) au lieu de `sky_rgb + col * (1.0 - alpha)` (`0x84adaaea`).
3. **Lobe spéculaire solaire dans `temple.frag` vs `0xa3abc74e`** : `a3abc74e.glsl:372-440` utilise `1024 * S²` sans plancher `8.0` et multiplie le spéculaire solaire par `ndotl` (`_944 = sunColor * shadow * ndotl`). `temple.frag:198` omettait `* ndotl` et imposait `max(8.0, 1024 * S²)`.

## 2. Modifications (implémentation déléguée à Codex `gpt-6.2-sol`)
- [`src/u2_standalone/vulkan_temple_renderer.h`](../src/u2_standalone/vulkan_temple_renderer.h) & [`vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) : ajout de `U2NativePs4ExposureParams` et `u2_native_EvaluatePs4Exposure` (branches manuelle `0x80000000` et mode 1 EV adaptatif de `#40 04f81a8f`), activé sur `menu-temple` avec les constantes capturées (`E = 1.03694546f`), les autres scènes conservant `C52`.
- [`src/u2_standalone/shaders/post.frag`](../src/u2_standalone/shaders/post.frag) (+ `post_frag.inc`) : composition prémultipliée `sky_rgb + col * (1.0 - alpha)`.
- [`src/u2_standalone/shaders/temple.frag`](../src/u2_standalone/shaders/temple.frag) (+ `temple_frag.inc`) : ajout de `* ndotl` sur le lobe spéculaire solaire et remplacement du plancher `8.0` par `1e-4`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : 8 nouvelles assertions `C115e` vérifiant les modes manuel (`1.03694546f`) et EV adaptatif de `#40 04f81a8f`, ainsi que l'atténuation du lobe spéculaire solaire à incidence rasante dans le framebuffer HDR Vulkan.

## 3. Résultats & Validation
- `git diff --check` + build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- **Natif** (`scratch/run_native_test.ps1 5` avec `BB_NATIVE_CAPTURE`) : **1200/1200** assertions C++23 (`+8` assertions `C115e`), sortie `0`, exposition stable **`1.0369`** (`~2.28 ms` GPU/frame).
- **Hybride** (`scratch/run_test.ps1 15`) : **SelfTest 887**, **EngineTest 831 DC + 1174/1174**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- **Preuve visuelle** ([`c115e-menu-root.png`](preuves_avancement/2026-11-28/c115e-menu-root.png) · [`preuves_avancement.html#c115e-menu-root`](preuves_avancement/2026-11-28/preuves_avancement.html#c115e-menu-root)) : contraste général et bronze alignés sur `E = 1.0369` ; `leaf3` `(242,229,153)` → `(238,222,139)` (vs `(201,182,111)` sur `bb-probe`).

## 4. Limites & Prochaine expérience (`C116`)
- Sur `title-vine-d` à droite, les feuilles en pose statique restent orientées face au soleil (`leaf1/leaf2` éclairées) alors que `title-vine-d` oscille dans `bb-probe` ; l'écart résiduel derrière la dague (`(78,75,55)` vs `(127,126,85)`) dépend des facteurs par quad godrays (`#27/#28`) et de la contribution d'éclairage indirect/brouillard en espace écran.
- **Prochaine étape (`C116` — Phase 1 audit)** : animations de l'arrière-plan `menu-temple` — feuilles (`title-vine-d`), drapeaux de prière (`temple-cloth-banner-single`) et pigeons (`pigeon-fma` / `SimpleActor`).
