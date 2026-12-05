# C120d — Texture de bruit de brouillard PS4 `u2data/data/post/textured-fog-alpha.dds` (`#24 0xe743d3d2`)

## Hypothèse
L'audit HDR `C120a` a montré que le brouillard volumétrique `#24 → #29` (`0xe743d3d2` → `0x84adaaea`) ajoutait `2,1×` trop peu de radiance sur `Behind_Dagger_Mid` / `flags` car le viewer natif réutilisait `fog-trans.tga` (`BC4`, moyenne `0,489`, moyenne cubique `0,117`) à la place de la texture PS4 `0x1150fa4000` (`512×512 R8G8B8A8Unorm`, `PerlinNoiseSampler`).

## Preuves `bb-probe` et asset PS4
1. **Readback borné `bb-probe`** (`out/test-runs/hybrid-1oc6cx7e/runtime.log`, instrumentation retirée et `vk_rasterizer.cpp` restauré octet pour octet, `bb-probe.exe` recompilé propre) :
   - Descripteur `0xe743d3d2` `fs_img1` : `addr=0x1150fa4000`, `size=512×512×1`, `fmt=VK_FORMAT_R8G8B8A8_UNORM`, `levels=10`, `guest_size=1 398 784`, **`gpu_mod=0`, `cpu_dirty=0`** (texture statique jamais écrite par le GPU).
   - Statistiques mip 0 : `R = G = B` partout (`262 144/262 144`), `A = 255`, `min = 157` (`0,616`), `max = 255` (`1,000`), **`mean = 0,7894`**, **`mean³ = 0,4919`**, **`E[x³] = 0,5018`** (en accord direct avec la prédiction `C120a` `mean ≈ 0,74..0,79`), tuilage sans couture (`edgeX = 2,00`, `edgeY = 1,77`, `adjX = 1,20`).
2. **Correspondance exacte sur disque** :
   - **`u2data/data/post/textured-fog-alpha.dds`** (`1 398 228` octets = en-tête DDS 128 octets + 10 mips `512×512 → 1×1` BGRA8 non compressés `1 398 100` octets).
   - Comparaison mip 0 contre le readback GPU `bb-probe` : **`1 048 576 / 1 048 576` octets identiques** (`mean |ΔR| = 0,0`).

## Modifications
- [`src/u2_engine/ndlib/render/ngen/texture_preview.h`](../src/u2_engine/ndlib/render/ngen/texture_preview.h) et [`texture_preview.cpp`](../src/u2_engine/ndlib/render/ngen/texture_preview.cpp) : ajout de `u2_native_DecodeUncompressedDds32` et `u2_native_LoadUncompressedDds32FromFile` (décodage atomique des 10 mips 32 bits BGRA8/RGBA8 non compressés, rejet propre des entrées nulles/tronquées/FourCC).
- [`src/u2_standalone/vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) : chargement de `u2data/data/post/textured-fog-alpha.dds` (via `BB_GAME_DIR` ou chemin par défaut `CUSA02343`) et upload de ses 10 niveaux de mipmap dans une image `VK_FORMAT_R8G8B8A8_UNORM` dédiée à `#24` (`0xe743d3d2`, repli gracieux sur `fog-trans.tga` si absent). `fog-trans.tga` reste inchangé pour les godrays.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : +3 assertions unitaires (`C120d` cas négatifs/tronqués, décodage BGRA8 synthétique 2 mips, et vérification de `u2data/data/post/textured-fog-alpha.dds` réel).

## Résultats et validation
- **Build natif** (`.\scratch\build_msys2.ps1 -Target Native`) : 0 avertissement sous `-Wall -Wextra -Werror`.
- **Khronos ADR-007** (`out/test-runs/native-w__bqb9p/runtime.log`, `BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `BB_NATIVE_STATIC_SCENE=1`) : **0 VUID / 0 erreur**, **1238/1238 PASS**, `[U2 Native Vulkan] ADR-007 PS4 #24 Perlin noise loaded: 512x512 mips=10 (textured-fog-alpha.dds)`, sortie 0.
- **Natif standard** (`out/test-runs/native-bhha8jaf/runtime.log`) : **1233/1233 PASS**, sortie 0.
- **Comparaison visuelle vs `bb-probe`** (`docs/preuves_avancement/2026-12-05/c120d-fog-noise.png`, 1920×1080 → 960×540) :
  - **MAE plein écran** : `17,05` (`C120c`) → **`15,42`** (`C120d`, **`-1,63`**).
  - **`Behind_Dagger_Mid`** : `21,70` → **`9,95`** (**`-11,75`**, erreur divisée par plus de 2).
  - **`Statue_Center`** : `10,63` → **`10,19`** ; **`Right_Wall`** : `13,46` → **`12,07`** ; **`Floor_Bottom`** : `17,81` → **`16,22`**.
  - Point `flags` `(460, 280)` : `(71, 63, 44)` → **`(96, 91, 62)`** (réf `bb-probe` `(137, 127, 91)`).

## Limites et prochaine expérience
- `Ceiling_Godrays` (`21,31`) reste dominé par la loi d'alpha des 4 plans `barndoor` (`0,600` vs `0,134`, `C120e`).
- Cadencement 60 fps VSync fidèle `libSceVideoOut` (`C119`) en backlog.
