# C116f — Fonctionnalités du périphérique Vulkan de présentation SDL

L’hypothèse était que le périphérique Vulkan créé par SDL omettait les barycentriques alors que le pilote les prend en charge. Le critère était de relier le `vkCreateDevice` au swapchain et à la file de présentation, puis de vérifier les extensions et la chaîne `pNext` de cet appel.

## Observation

Capture sous Windows avec SDL 3.4.16, RTX 4080 SUPER et binaire de `958fd6e`. Le [runner natif](../out/test-runs/native-kiza64ja/runtime.log) confirme `1213/1213`, sortie 0 et `zero-readback direct texture active (Presenter: vulkan)`.

| Appel dans la trace API | Valeur relevée |
| --- | --- |
| `vkCreateInstance` (ligne 2) | SDL demande Vulkan 1.1 |
| `vkCreateDevice` (ligne 380) | Périphérique `000000001EC200D0`, cinq extensions, `pEnabledFeatures = NULL`. `pNext` contient uniquement `samplerYcbcrConversion = 1`. |
| `vkGetDeviceQueue` puis `vkCreateSwapchainKHR` (ligne 13833) | Même périphérique. La file de la famille 0 est `000000001E9C14D0`. |
| `vkQueuePresentKHR` (ligne 539717) | Même file, `VK_SUCCESS`. |
| `vkCreateDevice` du diagnostic C116e (ligne 15224) | Autre périphérique, `VK_KHR_fragment_shader_barycentric` dans la liste des extensions, `fragmentShaderBarycentric = 1` dans `pNext`. |

Les cinq extensions demandées par SDL sont `VK_KHR_swapchain`, `VK_KHR_sampler_ycbcr_conversion`, `VK_KHR_maintenance1`, `VK_KHR_bind_memory2` et `VK_KHR_get_memory_requirements2`. Le périphérique de présentation observé n’active donc ni l’extension barycentrique ni sa fonctionnalité. Le périphérique de diagnostic sert de contrôle positif dans le même run. [Conditions d’activation Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceFragmentShaderBarycentricFeaturesKHR.html)

## Reproduction

Le [dump local complet](../scratch/c116f-vulkan-device-api.txt) fait 38 255 102 octets, SHA-256 `f455a156a224d7c0715f1b587e281794f1040769c430dc294b972dc7dd6e03d5`. La couche limite la trace aux deux premières frames. [Documentation LunarG](https://vulkan.lunarg.com/doc/view/latest/windows/api_dump_layer.html)

```powershell
$env:VK_LAYER_PATH = 'C:\VulkanSDK\1.4.328.1\Bin'
$env:VK_INSTANCE_LAYERS = 'VK_LAYER_LUNARG_api_dump'
$env:VK_APIDUMP_OUTPUT_RANGE = '0-2'
$env:VK_APIDUMP_DETAILED = 'true'
$env:VK_APIDUMP_FILE = 'true'
$env:VK_APIDUMP_LOG_FILENAME = Join-Path (Get-Location) 'scratch/c116f-vulkan-device-api.txt'
$env:BB_NATIVE_VULKAN_BARYCENTRIC_PROBE = '1'
powershell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6 -Expect 'zero-readback direct texture active'
```

Ce diagnostic couvre le périphérique créé par cette version de SDL dans cette configuration. Pour tester des fonctionnalités supplémentaires sur le chemin de présentation, l’expérience suivante consiste à fournir à SDL un périphérique configuré par l’application et à vérifier le pipeline de diagnostic ainsi que `vkQueuePresentKHR` sur ce même périphérique. [Propriétés Vulkan de création du renderer SDL](https://wiki.libsdl.org/SDL3/SDL_CreateRendererWithProperties)
