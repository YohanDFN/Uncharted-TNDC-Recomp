# C116h — Premier draw + readback Vulkan 1.2 du shader PS4 `#48` (`0x3371ae8d`) recompilé (ADR-007 Palier 1)

## Hypothèse et critère de validation
- **Hypothèse** : l'élévation du périphérique Vulkan de présentation SDL (`VulkanSdlPresenterDevice`) et du périphérique autonome (`VulkanTempleSession`) à Vulkan 1.2 avec les capacités requises par les modules SPIR-V 1.5 émis par `bbgpu` (`sampleRateShading`, `shaderInt64`, `shaderInt16`, `storageBuffer16BitAccess`, `storageBuffer8BitAccess`, `shaderInt8`, `fragmentShaderBarycentric`) permet de compiler, lier ses 10 descripteurs (2 SSBO, 5 textures 2D, 1 LUT 3D, 2 samplers séparés), soumettre un draw synthétique 4×4 et relire le pixel du shader PS4 `#48` (`0x3371ae8d`) recompilé directement sur le périphérique de présentation SDL.
- **Critère** : correspondance numérique exacte (±1 LSB) avec la formule analytique C36 de `#48` (tonemap + gamma, alpha = 0), **0 VUID / 0 erreur Khronos**, texture directe SDL préservée, aucune régression en mode standard.

## Modifications
- `src/u2_standalone/shaders/ps4_fullscreen.vert` (+ `ps4_fullscreen_vert.inc`) : vertex shader plein écran exportant `location=0 vec4` compatible avec l'entrée `PerVertexKHR vec4[3]` de `#48`.
- `src/u2_standalone/vulkan_sdl_presenter.cpp` : passage du périphérique fourni à SDL à `VK_API_VERSION_1_2` avec vérification et activation des fonctionnalités SPIR-V 1.5 + `fragmentShaderBarycentric` (et `samplerYcbcrConversion` via `VkPhysicalDeviceVulkan11Features` quand SDL la demande).
- `src/u2_standalone/vulkan_temple_renderer.{h,cpp}` : activation des mêmes capacités sur les sessions autonomes en mode opt-in (`BB_ADR007_RECOMPILE=1` / `BB_NATIVE_VULKAN_BARYCENTRIC_PROBE=1`), ajout de `VulkanTempleSession::probe_ps4_tonemap_3371ae8d(...)` et déclenchement sur le périphérique de présentation SDL quand `BB_NATIVE_VULKAN_SDL_DEVICE_PROBE=1` + `BB_ADR007_RECOMPILE=1` + `BB_ADR007_SRT_CAPTURE` sont définis.
- `src/u2_engine/u2_engine_tests.cpp` : assertion fonctionnelle sur le readback GPU de `#48` (`hdr = (0.5, 0.25, 0.125)`, `exposure = 1.0`, constantes C36, `flags = 4`).

## Validation
- Build MSYS2 `-Target Native` (`-Wall -Wextra -Werror`) et `git diff --check` : **PASS**.
- Opt-in Khronos (`VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation`, `BB_NATIVE_VULKAN_SDL_DEVICE_PROBE=1`, `BB_ADR007_RECOMPILE=1`, `BB_ADR007_SRT_CAPTURE=scratch/c116d_3371ae8d_srt.bin`, [native-f77vszsr/runtime.log](../out/test-runs/native-f77vszsr/runtime.log)) :
  - **0 VUID / 0 erreur Khronos**, `1217/1217 PASS`, sortie 0.
  - EngineTest (périphérique autonome) : `PS4 0x3371ae8d GPU draw+readback=1 rgba=(70,41,24,0) expected=(70,41,24,0)`.
  - Périphérique de présentation SDL (`000000001A5C00D0`) : `ADR-007 #48 draw+readback on SDL presentation device: rgba=(70,41,24,0)` et `zero-readback direct texture active (Presenter: vulkan)`.
- Natif standard ([native-sjwi94g8/runtime.log](../out/test-runs/native-sjwi94g8/runtime.log)) : `1214/1214 PASS`, sortie 0.

## Limites et prochaine étape
- Le shader `#48` est validé sur un draw synthétique 4×4 (`flags = 4`, tonemap + gamma) avec la capture SRT locale `scratch/c116d_3371ae8d_srt.bin` ; il n'est pas encore branché en remplacement de `post.frag` dans la passe post-process réelle (`1920×1080`) avec bloom (`fs_img3`), DoF (`fs_img1`/`fs_img2`) et exposition temps réel (`ssbo_2`).
- Prochaine étape : brancher le pipeline `#48` recompilé dans la passe post-process réelle (opt-in `BB_ADR007_TONEMAP=1` d'abord, avec fallback `post.frag`), comparer visuellement et numériquement le rendu `menu-temple` contre `post.frag` et `bb-probe`, puis vérifier 0 VUID Khronos.
