# C116e — Diagnostic Vulkan des barycentriques

Le test vérifie si un périphérique créé par `VulkanTempleSession` peut compiler un pipeline avec `PerVertexKHR` et `BaryCoordKHR`. Le shader de test interpole les UV du triangle plein écran et écrit les UV ainsi que la troisième coordonnée barycentrique dans une couleur.

Avec `BB_NATIVE_VULKAN_BARYCENTRIC_PROBE=1`, une session qui crée son périphérique demande Vulkan 1.1 si le chargeur le permet. Elle vérifie l’extension `VK_KHR_fragment_shader_barycentric` ainsi que `fragmentShaderBarycentric` avant de les activer. Elle crée puis détruit le pipeline de diagnostic sans le soumettre dans une commande de rendu. Les périphériques fournis par SDL sont hors de ce test. [Spécification Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceFragmentShaderBarycentricFeaturesKHR.html)

## Validation

- Build MSYS2 `-Target Native` et `git diff --check` réussis.
- `spirv-val --target-env vulkan1.1` réussit. Le module contient `FragmentBarycentricKHR`, `PerVertexKHR` et `BaryCoordKHR`.
- [Natif opt-in](../out/test-runs/native-ij6c3kqs/runtime.log) sur RTX 4080 SUPER : création du pipeline observée, `1213/1213`, sortie 0.
- [Natif standard](../out/test-runs/native-q3wyam67/runtime.log) : rendu temps réel, `1213/1213`, sortie 0.

Le test couvre la création du pipeline sur un périphérique détenu par la session. Il reste à vérifier les fonctionnalités activées sur le périphérique de présentation SDL ainsi que les autres capacités requises par un module SPIR-V 1.5. Le diagnostic ne produit aucun framebuffer à comparer.
