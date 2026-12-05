# C119 — Cadencement VSync fidèle (`libSceVideoOut`) & pipeline vertex `DEVICE_LOCAL` 60+ fps

## Problème mesuré
La boucle principale (`src/u2_standalone/engine_context.h:631`) appelait inconditionnellement `SDL_Delay(16)` après `render_frame()`, et tous les vertex/index buffers de `VulkanTempleSession` étaient alloués en mémoire système `HOST_VISIBLE`, avec re-skinning CPU de `391 752` sommets non indexés (`204 B/sommet` = `~80 Mo/frame`) et recalcul `tangent_frame` sur `130 584` triangles par frame. Résultat avant `C119` : `~12–15 fps` en temps réel animé (`gpu-ms = 31–35 ms` sur RTX 4080 SUPER).

## Modifications
- [`src/u2_standalone/vulkan_sdl_presenter.cpp`](../src/u2_standalone/vulkan_sdl_presenter.cpp) : activation de `SDL_PROP_RENDERER_CREATE_PRESENT_VSYNC_NUMBER = 1` (`VK_PRESENT_MODE_FIFO_KHR`, équivalent PC de `sceVideoOutSetFlipRate(0)` / `flipMode = 1`).
- [`src/u2_standalone/engine_context.h`](../src/u2_standalone/engine_context.h) : appel `SDL_SetRenderVSync(m_renderer, 1)` + vérification `SDL_GetRenderVSync`, suppression de `SDL_Delay(16)` inconditionnel, et repli `SDL_GetTicksNS` (`16 666 667 ns`) uniquement si le VSync matériel est indisponible (`!m_vsync_active`).
- [`src/u2_standalone/vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) :
  - Ajout de `device_buffer` (`VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT` + upload staging) et `mapped_buffer` (staging persistant proprement unmappé dans `~Renderer()`).
  - Scission du flux de sommets en 2 bindings Vulkan : **binding 0** dynamique (`TempleDynamicVertex`, `24 B` : `position + normal`) et **binding 1** statique (`TempleStaticVertex`, `168 B` : `tangent + uv + sh[9]` en VRAM `DEVICE_LOCAL`, jamais recopié).
  - Indexation des 34 sous-meshes animés (`391 752 → ~87 000` sommets uniques, soit `~2 Mo/frame` au lieu de `80 Mo/frame`, `-97,5 %` de trafic PCIe), mise en cache du skinning local entre instances identiques (`temple-cloth-banner-single`), et transfert par `vkCmdCopyBuffer` + `VkMemoryBarrier` (`TRANSFER_WRITE → VERTEX_ATTRIBUTE_READ`).

## Résultats et validation
- **Performance temps réel** (`out/test-runs/native-zitldbsf/runtime.log`, `BB_ADR007_TONEMAP=1`, `VSync: 1`) :
  - **`gpu-ms`** : `31–35 ms` → **`0,52–0,94 ms`** (`50×` plus rapide).
  - **Cadence** : `12–15 fps` → **`70–85 fps`** (`frame 1 → 84 → 169 → 251 → 289 → 348` en 5 s, au rythme VSync de l'écran).
- **Build natif** (`.\scratch\build_msys2.ps1 -Target Native`) : **0 avertissement** sous `-Wall -Wextra -Werror`.
- **Khronos ADR-007** (`out/test-runs/native-_jhmcw0i/runtime.log`, `BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`) : **0 VUID / 0 erreur**, **1244/1244 PASS**, sortie 0.
- **Natif standard + Khronos animé** (`out/test-runs/native-in5g36bj/runtime.log`, `VK_LAYER_KHRONOS_validation`, `VSync: 1`, `gpu-ms = 0,49–1,61 ms`, `556` frames en 5 s) : **0 VUID / 0 erreur**, **1239/1239 PASS**, sortie 0.

## Limites et suite
- Pas de changement visuel de rendu statique (même shader et mêmes attributs `location 0..12`), donc aucune nouvelle capture galerie requise.
- Prochaines pistes : réflexion/spéculaire SH indirect + `specTint` direct sur drapeaux/bannières (`8bfd9667` / `617ebf88`), déphasage par instance des 8 bannières, Palier 3 ADR-007 (`#21`).
