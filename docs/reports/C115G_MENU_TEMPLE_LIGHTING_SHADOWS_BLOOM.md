# C115g — Cascades d'ombres `min(near, far)`, recalibrage éclairage/IBL (`55af766b` sous `E = 1.0369`) et seuil bloom `1.15` sur `menu-temple`

Date : `2026-11-28` · Branche : `dev-native` · Base : `2692d90`

## 1. Hypothèse & Mesures 14 zones (`C115f` vs `bb-probe`)
L'audit direct sur 14 régions (moyennes 9×9 px) entre `c115f-menu-root.png` (`E = 1.0369`) et `reference-titre-hybride-2026-11-11.png` a isolé 3 causes majeures d'écart visuel :
1. **Fuite de cascade d'ombre (`temple.frag:125-155`)** : `sampledNear = true` court-circuitait `g_tShadowMap` (globale), laissant passer le soleil direct sur `title-vine-d` quand un occludeur toit dépasse `D_near = 18 m`.
2. **Éclairage & IBL sous-calibrés pour `E = 1.0369`** : `8_statue_forehead` était à `(55,86,65)` vs `(134,165,147)` (`0,45×`) à cause des gains viewer hérités de `E ≈ 2.0` (`directSun 0.90`, `zenith 0.24`, `envCube 0.25`, `SSAO 0.25..1.0`).
3. **Seuil bloom trop bas (`0.65`, `knee = 0.25`)** : les godrays au plafond déclenchaient le bloom (`2.5 * bloom^1.2`), brûlant `1_ceiling_rosette_L` à `(154,145,125)` vs `(73,74,60)` (`2,05×`).

## 2. Modifications (déléguées à Codex `gpt-6.2-sol` + ajustement spéculaire `0.22`)
- [`src/u2_standalone/shaders/temple.frag`](../src/u2_standalone/shaders/temple.frag) (+ `temple_frag.inc`) :
  - Combinaison `shadow = min(nearShadow, farShadow)` des deux cascades d'ombres.
  - Recalibrage sous `E = 1.0369` : `directSun 0.90 → 1.65`, `zenith 0.24 → 0.85` (`mix(0.35, 1.0, shadow) * mix(0.50, 1.0, ssao)`), `SSAO SH 0.25 → 0.45`, spéculaire solaire `0.18 → 0.22` (conservant la séparation énergie sur matériaux mats).
- [`src/u2_standalone/vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) :
  - Intensité cubemap IBL `menu-temple` portée de `0.25` à `0.85`.
  - Seuil bright-pass `bloom.frag` relevé de `0.65` à `1.15`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : `+1` assertion Vulkan `C115g` (occludeur présent uniquement dans la cascade globale ombrant un récepteur dans la cascade proche) + mise à jour `C115e` (`0.22f`) et `C114` (matériau mat).

## 3. Résultats & Validation
- `git diff --check` + build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- **Natif** (`scratch/run_native_test.ps1 5`) : **1206/1206** assertions C++23, sortie `0`, exposition `1.0369`, `~2.2–2.4 ms` GPU/frame.
- **Hybride** (`scratch/run_test.ps1 15`) : **SelfTest 887**, **EngineTest 831 DC + 1177/1177**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- **Progrès visuel mesuré** ([`c115g-menu-root.png`](preuves_avancement/2026-11-28/c115g-menu-root.png) · [`preuves_avancement.html#c115g-menu-root`](preuves_avancement/2026-11-28/preuves_avancement.html#c115g-menu-root)) :
  - `8_statue_forehead` : `(55,86,65)` → **`(122,156,122)`** vs `(134,165,147)` sur `bb-probe` (écart réduit de `-79` à **`-12`**).
  - `1_ceiling_rosette_L` : `(154,145,125)` → **`(98,90,74)`** vs `(73,74,60)` sur `bb-probe` (écart réduit de `+81` à **`+25`**).
  - `14_fg_leaf_bright` : `(201,165,76)` → **`(141,103,40)`**.

## 4. Limites & Prochaine expérience (`C116`)
- Les lianes suspendues du fond (`(39,39,22)` vs `(110,95,58)`) et le bras doré (`(35,25,17)` vs `(64,52,29)`) bénéficient sur PS4 de la passe d'éclairage différé `#14 CS 43b8ee5e` (`fs_img6/8/9`) non encore portée en natif.
- **Prochaine étape (`C116` — Phase 1 audit)** : animations de l'arrière-plan `menu-temple` — feuilles (`title-vine-d`), drapeaux de prière (`temple-cloth-banner-single`) et pigeons (`pigeon-fma` / `SimpleActor`).
