# C116k — Chaîne post-process PS4 complète `#48 → #51 → #52 → #53 FXAA` (`0x749bbec9`) recompilée (ADR-007 Palier 2)

## Hypothèse et critère de validation
- **Hypothèse** : le shader PS4 `#53` FXAA (`0x749bbec9`, 2436 octets dans `bin.psarc`) utilise uniquement des registres SGPR directs (`s[0:7]` T# 2D `R8G8B8A8_UNORM`, `s[8:11]` S#, `s[12:15]` V# 20 octets = 5 dwords, sans table SRT) et peut remplacer `fxaa.frag` derrière `#48 → #51 → #52` en `1920×1080` sous `BB_ADR007_TONEMAP=1`.
- **Critère** : extraction + recompilation SPIR-V 1.5 (`1 buffer, 1 image, 1 sampler`), **0 VUID / 0 erreur Khronos**, **1217/1217 PASS** (y compris le test fonctionnel FXAA sur diagonale), texture directe SDL conservée, aucune régression en mode standard.

## Modifications
- `src/u2_standalone/ps4_shader_bridge.{h,cpp}` : ajout de `u2_native_BuildPs4Fxaa749bbec9Desc` (T# `1920×1080` UNORM, S#, V# 20 B, `needs_buffer_offsets = true`, zéro fichier `scratch/` requis).
- `src/u2_standalone/vulkan_sdl_presenter.cpp` & `src/u2_standalone/vulkan_temple_renderer.cpp` :
  - Activation de `VkPhysicalDeviceFeatures::shaderImageGatherExtended` (requis par la capacité SPIR-V `ImageGatherExtended` de `0x749bbec9`, éliminant `VUID-VkShaderModuleCreateInfo-pCode-08740`).
  - Ajout de la passe `ps4_fxaa_pass` (`LOAD_OP_CLEAR` alpha = `1.0`, masque d'écriture `R|G|B` afin de préserver l'opacité de la cible sans modifier le shader PS4 qui écrit la luma en alpha) et de l'étape `ps4_fxaa` (`ssbo_1 = {1/1920, 1/1080, 0.75, 0.166, 0.0833}`).
- `src/u2_engine/u2_engine_tests.cpp` : assertion fonctionnelle d'extraction + recompilation de `0x749bbec9` (`2436 B`, `1 buffer, 1 image, 1 sampler`).

## Validation
- Build MSYS2 `-Target Native` (`-Wall -Wextra -Werror`) et `git diff --check` : **PASS**.
- Opt-in Khronos (`VK_LAYER_KHRONOS_validation`, `BB_ADR007_TONEMAP=1`, [native-4lk0du9b/runtime.log](../out/test-runs/native-4lk0du9b/runtime.log)) :
  - **0 VUID / 0 erreur Khronos**, **1217/1217 PASS**, `ADR-007 PS4 #48 -> #51 -> #52 -> #53 FXAA rendered (1920x1080)`, `zero-readback direct texture active`, sortie 0.
  - Preuve visuelle `1920×1080` : [c116k-adr007-ps4-48-51-52-53.png](preuves_avancement/2026-11-30/c116k-adr007-ps4-48-51-52-53.png) (intégrée dans [preuves_avancement.html](preuves_avancement/2026-11-30/preuves_avancement.html#c116k-adr007-ps4-48-51-52-53)) : **MAE 0,02/255** vs C116j, **0,25/255** vs `c113c`.
- Natif standard ([native-a_ecbm0e/runtime.log](../out/test-runs/native-a_ecbm0e/runtime.log)) : **1214/1214 PASS**, sortie 0.

## Limites et prochaine étape
- Toute la chaîne post-process finale (`#48 → #51 → #52 → #53 FXAA`) tourne désormais sur 100 % de vrais shaders PS4 recompilés.
- Prochaine étape : s'attaquer aux passes amont qui causent les écarts visuels restants vs `bb-probe` — passe brouillard plein écran PS4 `#29` (`0x84adaaea`) et éclairage baké par sommet `id=8` / shaders matériaux `#21` (statue `55af766b` et feuilles `title-vine-d`).
