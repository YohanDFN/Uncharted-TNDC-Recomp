# C116g — Périphérique Vulkan de présentation fourni à SDL

Le critère était de créer le pipeline de diagnostic barycentrique sur le périphérique qui crée le swapchain et présente la fenêtre, en conservant la texture directe.

`BB_NATIVE_VULKAN_SDL_DEVICE_PROBE=1` crée une fenêtre Vulkan et un périphérique compatible avec sa surface. L’application vérifie les familles de files, active `fragmentShaderBarycentric` et conserve la conversion YCbCr quand SDL la demande. SDL reçoit l’instance, la surface, le périphérique et les familles de files par ses propriétés de création. L’application libère ces ressources après la session de rendu et le renderer SDL. Si la configuration échoue, l’initialisation revient au chemin SDL habituel. [Propriétés Vulkan de SDL](https://wiki.libsdl.org/SDL3/SDL_CreateRendererWithProperties) · [Implémentation SDL 3.4.16](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/render/vulkan/SDL_render_vulkan.c)

## Preuve sur RTX 4080 SUPER

Le [runner opt-in](../out/test-runs/native-68w2zgkh/runtime.log) confirme `1213/1213`, sortie 0, texture directe et création du pipeline barycentrique sur le périphérique `000000001AA800D0`. Le shader de test est celui de [C116e](C116E_VULKAN_BARYCENTRIC_PROBE.md).

| Appel dans la trace API | Valeur relevée |
| --- | --- |
| `vkCreateDevice`, ligne 358 | `fragmentShaderBarycentric = 1`, `samplerYcbcrConversion = 1` |
| `vkGetDeviceQueue`, ligne 492 | Périphérique `000000001AA800D0`, famille 0, file `000000001A8214D0` |
| `vkCreateSwapchainKHR`, ligne 14064 | Même périphérique, `VK_SUCCESS` |
| `vkQueuePresentKHR`, lignes 532824 et 541310 | Même file, `VK_SUCCESS` |

Le [dump local](../scratch/c116g-vulkan-device-api.txt) est borné aux deux premières frames de présentation. SHA-256 `b604125826c6fed17ed2355dcf4f117e90a14ac5f7e87ef3870585109a13cbbb`. La procédure de [C116f](C116F_SDL_VULKAN_DEVICE.md) s’applique en remplaçant son flag de diagnostic par `BB_NATIVE_VULKAN_SDL_DEVICE_PROBE=1`.

## Validation

- Build MSYS2 `-Target Native` et `git diff --check` réussis.
- [Natif standard](../out/test-runs/native-jiz28e82/runtime.log) : texture directe, rendu temps réel, `1213/1213`, sortie 0.
- La couche Khronos signalait en baseline les mêmes erreurs en [opt-in](../out/test-runs/native-sh5dn281/runtime.log) et en [standard](../out/test-runs/native-i97xi_2v/runtime.log) (reproduites en [native-bcp1ord4](../out/test-runs/native-bcp1ord4/runtime.log)) : quatre occurrences de `VUID-vkCmdDraw-None-09600` (`dof_b` échantillonné en `UNDEFINED` lorsque `sun_scale <= 0`) et six de `VUID-VkImageViewCreateInfo-image-04441` (`vkCreateImageView` sur `luma_mid`/`luma_small` transfer-only).
- Après correction dans `src/u2_standalone/vulkan_temple_renderer.cpp` (transition initiale de `dof_b` vers `SHADER_READ_ONLY_OPTIMAL` et garde `vkCreateImageView` sur les usages compatibles vue) : **0 erreur Khronos / 0 VUID** en [standard](../out/test-runs/native-m7xvxtcd/runtime.log) (`1214/1214`, sortie 0) et en [opt-in SDL + barycentriques](../out/test-runs/native-b9ewmdk6/runtime.log) (`1214/1214`, sortie 0, `barycentric probe pipeline created on SDL presentation device`, `zero-readback direct texture active`).

Le pipeline de test est créé puis détruit sans être soumis. Le shader de la passe #48 reste au stade de recompilation hors pipeline. Le retour au chemin standard sur un GPU dépourvu des barycentriques reste à tester.
