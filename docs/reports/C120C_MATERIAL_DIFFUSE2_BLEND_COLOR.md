# C120c — Portage de `g_cDiffuse2` (`f1ef5c58`) et `g_cBlendColor` (`6d84e189`/`56f7ad4c`)

## Hypothèse
L'audit `C120b` (`scratch/c120b_audit_result.md`) a prouvé que les 13 sous-meshes de `menu-temple.pak` partagent le même facteur de radiosité (`6,99961996`) et un flux multiplicatif unitaire, mais que :
- `Submesh21` (mur haut-gauche `wall_upper_left`, `50411a0b / f1ef5c58`) applique un tint linéaire **`g_cDiffuse2 = (0.476580, 0.459136, 0.421181)`** au calque 2 avant `mix(C2 * g_cDiffuse2, C1, q)`,
- `Submesh0` (`6d84e189`) et `Submesh25/35` (`56f7ad4c`) appliquent un tint de couture de transition **`g_cBlendColor = (0.223425, 0.219557, 0.211933)`** via `mix(g_cBlendColor, 1.0, abs(2 * q - 1))`.
Leur extraction data-driven depuis le PAK et leur application dans `temple.frag` doivent réduire nettement le sur-éclat du mur haut-gauche (`wall_upper_left`) et la MAE plein écran face à `bb-probe`, sans régression sur la statue.

## Changements
- **`src/u2_engine/ndlib/render/ngen/material_preview.h` & `material_preview.cpp`** : ajout de `diffuse2_tint` (`g_cDiffuse2`, défaut `{1,1,1}`) et `blend_color` (`g_cBlendColor`, défaut `{1,1,1}`) dans `U2NativeMaterialScalars` et `u2_native_ExtractMaterialScalars` (rejet propre des valeurs négatives ou non finies).
- **`src/u2_standalone/vulkan_temple_renderer.h`, `temple_preview.h` & `vulkan_temple_renderer.cpp`** : transport de `diffuse2_tint` et `blend_color` dans `TempleMaterial` et extension de `BlendUniform` (`binding = 8`) de `32` à `64` octets.
- **`src/u2_standalone/shaders/temple.frag`** (recompilé automatiquement en `out/gpu/temple_frag.inc` par CMake/Ninja) : application de `color2.rgb *= blendUbo.diffuse2Tint.rgb` avant `mix(color.rgb, color2.rgb, blendW)`, puis `color.rgb *= mix(blendUbo.blendColor.rgb, vec3(1.0), abs(2.0 * blendW - 1.0))` (algébriquement identique à `f1ef5c58.glsl:216-235` et `6d84e189.glsl:220-246`).
- **`src/u2_engine/u2_engine_tests.cpp`** : assertion `C120c` vérifiant l'extraction synthétique, le rejet des valeurs invalides (`< 0`, `NaN`) et les valeurs réelles sur `menu-temple.Prototype0.Submesh21` (`g_cDiffuse2`) et `Submesh0` (`g_cBlendColor`).

## Validation & Preuves
- `git diff --check` : propre.
- Build `-Target Native` (`-Wall -Wextra -Werror`) : **PASS** (0 avertissement, `temple_frag.inc` regénéré).
- Validation Khronos ADR-007 (`BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `out/test-runs/native-59ebgnfq/runtime.log`) : **0 VUID / 0 erreur**, **1235/1235 PASS**, sortie `0`.
- Natif standard (`out/test-runs/native-3s9c0tjk/runtime.log`) : **1230/1230 PASS**, sortie `0`.
- **Preuve visuelle réelle** (`docs/preuves_avancement/2026-12-05/c120c-blend-tints.png`, `1920×1080`, sans retouche, comparée à `scratch/c38-step2-reference-inspection.png`) :
  - **MAE plein écran vs `bb-probe`** : **`18,78` (`C118c`) → `18,08` (`C120c`, `-0,70`)**.
  - **`wall_upper_left` (`0.03, 0.12`, `Submesh21`)** : `(76, 67, 59)` → **`(40, 34, 26)`** vs `bb-probe` `(28, 35, 31)` (écart R ramené de `+48` à `+12`, G de `+32` à `-1`, B de `+28` à `-5`).
  - **`statue_medallion`** : `(34, 25, 10)` inchangé (zéro régression).

## Limites et prochaine expérience
- `Submesh36` (`godray_ceiling`, `c215c20d`, un seul calque) n'utilise ni `g_cDiffuse2` ni `g_cBlendColor` : le sur-éclat plafond résiduel relève des godrays `Barndoor 1` (`0,600` vs `0,134`, `C120e`) et du SSAO plafond (`0,824` vs `0,714`).
- Le plus gros écart restant sur l'écran est **`Behind_Dagger_Mid` / `flags` (`MAE = 38,75`)** dû à la texture procédurale PS4 `512×512 RGBA8` (`0x1150fa4000`) de `#24` (`0xe743d3d2`) → prochaine cible **`C120d`** (ou **`C119`** cadencement 60 fps VSync).
