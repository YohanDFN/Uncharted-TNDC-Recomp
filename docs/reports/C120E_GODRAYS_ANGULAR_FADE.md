# C120e — Fondu angulaire PS4 des godrays `barndoor` et `skinny-hres` (`0xD27F6F–0xD28095`)

## Hypothèse & preuves ELF (`scratch/c120e_audit_result.md`)
L'audit délégué sur `out/big2/eboot.elf` et `dc2/part-module/part-menu.bin` a prouvé la loi exacte du fondu angulaire des 6 émetteurs godrays (`0xD0`, `0x18B0`, `0x2600`, `0x2B70`, `0x640`, `0x1E40`) dans `particle-cull.cpp` (`0xD27F6F–0xD28095`) :
- Chaque émetteur active le flag `0x40000` à `+0x40` et fournit `hi = 0.22495216` (`+0x164`) et `lo = 0.06975774` (`+0x168`).
- Par plan (`P` = milieu de l'arête haute, `N` = normale monde, `eye` = œil caméra, repli `+Z` si `||eye − P||² ≤ 1e-30`) :
  `d = |dot(N, normalize(eye − P))|`, `t = clamp((d − lo) / (hi − lo), 0, 1)`, `fade = t²(3 − 2t)`.
- Avec l'œil C33 (`(-78.3848, 26.8986, -29.6290)`), la formule reproduit bit pour bit les alphas `Barndoor 1` quad 14 (`0.134277344`) et `Barndoor 2` quad 3 (`0.055236816`), ainsi que les 24 quads de `godrays_data.h` (`abs_err = 0`).

## Modifications
- [`src/u2_engine/ndlib/render/ngen/fx_preview.h`](../src/u2_engine/ndlib/render/ngen/fx_preview.h) et [`fx_preview.cpp`](../src/u2_engine/ndlib/render/ngen/fx_preview.cpp) :
  - Extraction data-driven du flag `0x40000` (`+0x40`) et des seuils `hi`/`lo` (`+0x164/+0x168`) dans `u2_native_ParseMenuFxParamsFromPartModule` (rejet atomique si bloc tronqué `< 0x16C`).
  - Ajout de `u2_native_EvalGodrayAngularFade` et paramètre optionnel `camera_eye` dans `u2_native_BuildGodrayQuads`.
- [`src/u2_standalone/vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) : conservation des spawners/paramètres godrays dans `VulkanTempleSession::Impl` et mise à jour du vertex buffer host-visible `godrays_vertex` avec `camera_position` dans `render_frame` (mise à jour paresseuse uniquement quand `camera_position` change).
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : +4 assertions (`u2_native_EvalGodrayAngularFade` cas limites `d<=lo`, `d>=hi`, `-N`, `+Z` dégénéré, `hi<=lo` ; rejet atomique DC00 tronqué avec `0x40000` ; lecture `part-menu.bin` réel ; vérification des alphas `0.1343`/`0.0552` sur œil C33 et `0.1671`/`0.0491` sur œil natif).

## Résultats et validation
- **Build natif** (`.\scratch\build_msys2.ps1 -Target Native`) : 0 avertissement sous `-Wall -Wextra -Werror`.
- **Khronos ADR-007** (`out/test-runs/native-8k0y0xyu/runtime.log`, `BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `BB_NATIVE_STATIC_SCENE=1`) : **0 VUID / 0 erreur**, **1242/1242 PASS**, sortie 0.
- **Natif standard** (`out/test-runs/native-94tjj9um/runtime.log`) : **1237/1237 PASS**, sortie 0.
- **Comparaison visuelle vs `bb-probe`** (`docs/preuves_avancement/2026-12-05/c120e-godrays-fade.png`) :
  - **MAE plein écran** : `15,42` (`C120d`) → **`15,10`** (`C120e`, **`-0,32`**).
  - **`Ceiling_Godrays`** : `21,31` → **`19,95`** (**`-1,36`**).
  - **`Upper_Left_Wall`** : `19,61` → **`17,33`** (**`-2,28`**).
  - **`Statue_Center`** : `10,19` → **`9,97`** ; **`Behind_Dagger_Mid`** : `9,95` → **`9,90`**.

## Limites et suite
- La modulation temporelle LCG/cosinus des 16 `skinny-hres` (graines initiales et ticks de naissance) n'est pas encore portée.
- Prochain chantier en backlog : **`C119`** (cadencement 60 fps VSync `libSceVideoOut`), volume de réflexion `#14 43b8ee5e` et Palier 3 ADR-007 (`#21`).
