# Chantier C123c — Vignette plein écran `#53 draw 1` (`general/menu/menu-edge/Default`)

## Hypothèse
Le voile atmosphérique vert-bleu au premier plan sur l'écran titre `menu-temple` (`+(13, 21, 20)` dans les ombres de la statue, des feuilles `title-vine-d` et des quatre coins sur `bb-probe` vs `C122b`) ne provient ni de `#48` (LUT/overlay désactivés) ni de `#50`/`#51` (`0x114d2c0000` neutre), mais du **1er draw plein écran de `#53`** (`vs 0xe2af2e3e / ps 0x5f970563`, quad `(-1, 1) → (1, -1)`, `SRC_ALPHA / ONE_MINUS_SRC_ALPHA`) appliquant la texture `256×256` BC1+BC4 **`general/menu/menu-edge/Default`** (`edge-shadow.tga` + `edge-shadow-alpha.tga`, `pak22/ps4/menu.pak`) avant le logo `UNCHARTED 2`.

## Preuves
1. **Sonde `bb-probe` `C123a`** (`out/test-runs/hybrid-z500uv4g/runtime.log`) :
   - `#50` (`0x19367542`, `0x114d2c0000`, `960×540 RGBA8`) est 100 % neutre (`0 / 518 400` pixels non-neutres, `(0, 0, 0, 255)` partout). Le bit `0x08` de `#51` (`0x484cdbf5`) a un effet nul sur l'écran titre.
2. **Sonde `bb-probe` `C123b` à régime permanent (`hit = 420`)** (`out/test-runs/hybrid-07vpxv71/runtime.log`) :
   - `#48` (`0x3371ae8d`) : `C[35]=0`, `C[36..38]=(1,1,1)`, `C[40..42]=(0,0,0)`, `C[76]=0` (LUT OFF), `C[108]=0` (overlay OFF).
   - Entre `OUT51_HIT420` (avant `#53 draw 1`) et `OUT53_DRAW1` (immédiatement après `#53 draw 1`, `img[0]=0x11544f8000` `256×256` BC1, `img[1]=0x1154504000` `256×256` BC4) :
     - `TopLeft (15,15)` : `(41.1, 37.6, 30.3)` → `(27.1, 34.2, 30.0)`
     - `BotLeft (65,970)` : `(11.4, 6.8, 3.0)` → `(19.1, 25.9, 23.0)`
     - `StatueShadow (100,805)` : `(12.0, 10.3, 7.8)` → `(17.9, 23.7, 20.9)`
     - `WillowShadow (1750,990)` : `(10.7, 18.0, 1.0)` → `(18.9, 28.8, 22.0)`
     - `BotRight (1905,1065)` : `(5.6, 5.1, 2.4)` → `(17.5, 25.4, 22.3)`
     - `MidFog (1030,660)` : `(102.6, 102.5, 64.1)` → `(102.6, 102.5, 64.1)` (Δ = 0, alpha = 0 au centre)
3. **Audit Codex lecture seule `C123c`** (`scratch/c123c_audit_result.md`) :
   - Identifie `0x11544f8000` / `0x1154504000` comme `art/general/menu/edge-shadow.tga/128BB450FF1FC61D.ndb` (`256×256` BC1 UNORM, offset `0x28362F0`, RGB `(22, 33, 30)` aux coins) + `edge-shadow-alpha.tga/BCB9E15BA819491A.ndb` (`256×256` BC4 UNORM, offset `0x28416F0`, alpha `186/255 = 0.729` aux coins, `142/255` sur les bords, `0` au centre `(128,128)`).
   - Trace l'appelant dans `out/big2/eboot.elf` : `0x005D1521` (sauté ssi `(page_flags & 0x2) != 0`, donc actif sur `PAGE_ROOT_MAIN` `0x5001`, `PAGE_PROFILE` `0x20`, `PAGE_NEWPROFILE` `0x10020`, `PAGE_CHAPTERS` `0`, exclu sur `PAGE_GALLERY_ART0..8`) → `0x005D153B` → `0x005D1A00` → `0x005B6940` → `0x005B4E90` (sélecteur `1`, `general/menu/menu-edge/Default`), avec sommets blancs `(1,1,1,1)`, alpha forcé à `1.0` indépendamment de `page_fade`, et `V=1` en haut / `V=0` en bas.
   - Le rejeu bilinéaire sur les valeurs RGB encodées reproduit `OUT53_DRAW1` à **≤ 0,32/255** sur les 6 zones.

## Modifications
- [`src/u2_engine/ndlib/render/ngen/menu_preview.h`](../src/u2_engine/ndlib/render/ngen/menu_preview.h) & [`menu_preview.cpp`](../src/u2_engine/ndlib/render/ngen/menu_preview.cpp) : ajout de `U2NativeMenuPageLayout::show_edge_vignette = (page.page_flags & 0x2u) == 0u` (`0x005D1521`).
- [`src/u2_standalone/title_preview.h`](../src/u2_standalone/title_preview.h) : rendu plein écran de `m_edge` (`u2_cpp_PackageMgr_LoadNativeMenuEdgePreview`, déjà chargée) avec `SDL_BLENDMODE_BLEND`, alpha `1.0f`, `SDL_FLIP_VERTICAL` (`V=1` haut / `V=0` bas) et enregistrement `u2_cpp_MenuDrawer_DrawQuad` juste avant `m_logo`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : assertion fonctionnelle `C123c` sur le gating `(page_flags & 0x2) == 0`.

## Résultats visuels et mesures (`1920×1080` vs `reference-titre-hybride-2026-11-11.png`)
Capture réelle : [`docs/preuves_avancement/2026-12-05/c123c-menu-edge-vignette.png`](preuves_avancement/2026-12-05/c123c-menu-edge-vignette.png) (`native-wyx3h04m`).

| Zone (`17×17`) | `bb-probe` réf | `C122b` (MAE) | `C123c` (MAE) | Δ MAE |
|---|---:|---:|---:|---:|
| `WillowShadow (1750,990)` | `(18.7, 28.8, 22.0)` | `(10.2, 17.8, 1.0)` (`13.47`) | **`(18.8, 30.3, 21.0)` (`0.91`)** | **`-12.57`** |
| `StatueShadow (100,805)` | `(17.3, 23.2, 20.4)` | `(4.1, 3.1, 2.6)` (`17.02`) | **`(14.6, 21.8, 18.1)` (`2.15`)** | **`-14.87`** |
| `BottomLeft (65,970)` | `(19.0, 25.8, 23.0)` | `(6.0, 3.6, 2.0)` (`18.73`) | **`(17.8, 26.4, 22.0)` (`0.95`)** | **`-17.78`** |
| `MidFog (1030,660)` | `(107.4, 107.5, 67.8)` | `(112.0, 110.8, 70.2)` (`3.44`) | `(112.0, 110.8, 70.2)` (`3.43`) | `0.00` |
| `TopLeft (15,15)` | `(27.2, 34.2, 29.9)` | `(43.9, 40.4, 32.0)` (`10.60`) | **`(27.9, 36.4, 29.9)` (`1.81`)** | **`-8.78`** |
| `BotRight (1905,1065)` | `(17.5, 25.4, 22.4)` | `(25.5, 36.6, 3.4)` (`18.34`) | **`(23.0, 35.4, 22.2)` (`5.23`)** | **`-13.11`** |
| **Moyenne 3 zones d'ombre** | — | **`16.41`** | **`1.33`** | **`-15.07`** |
| **Plein écran** | — | **`15.424`** | **`8.557`** | **`-6.867`** |
| **Pixels modifiés (`76,0 %`)** | — | **`16.420`** | **`7.385`** | **`-9.034`** |

## Validation
- `git diff --check` : propre.
- Build `.\scratch\build_msys2.ps1 -Target Native -Deploy` (`-Wall -Wextra -Werror`) : PASS (0 avertissement).
- Khronos ADR-007 statique (`out/test-runs/native-wyx3h04m/runtime.log`, `BB_ADR007_TONEMAP=1`, `BB_NATIVE_STATIC_SCENE=1`, `VK_LAYER_KHRONOS_validation`, `-Capture`) : **0 VUID / 0 erreur**, `gpu-ms = 0,43 ms`, **1249/1249 PASS**, sortie `0`.
- Khronos ADR-007 live animé (`out/test-runs/native-7o5wu74o/runtime.log`, `BB_ADR007_TONEMAP=1`, `BB_NATIVE_STATIC_SCENE=0`, `VK_LAYER_KHRONOS_validation`) : **0 VUID / 0 erreur**, `309` frames, `gpu-ms = 0,39 ms`, **1249/1249 PASS**, sortie `0`.
- Natif standard (`out/test-runs/native-jolcrfpa/runtime.log`) : **1241/1241 PASS**, sortie `0`.
- Sondes `vk_rasterizer.cpp` retirées et `bb-probe.exe` recompilé au propre.

## Limites et suite
- Les états globaux `7..11` exclus à `0x005D1A21..30` ne sont pas encore modélisés dans `U2NativeMenuStateMachine` (hors scope `PAGE_ROOT_MAIN` / `PAGE_PROFILE`).
- Suite backlog : audit de l'animation des feuilles de premier plan (`title-vine-d`), portage du dernier shader `#21` (`0x3df591b2`, `pigeon-fma`) et déphasage par instance des 8 bannières.
