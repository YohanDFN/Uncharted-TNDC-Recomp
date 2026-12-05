# C117e — Interpolation quadratique `K=5` de `LIGHT_TABLE_1` (`0xd1e630..0xd1f030`)

## Hypothèse et diagnostic

Dans `C117b`/`C117c`, `PreviewDepthImage::probe_coefficients` ([`src/u2_standalone/preview_depth.h`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/preview_depth.h)) utilisait encore une convention viewer (`1/d` sur les 4 plus proches sondes) qui donnait un poids trop faible à la sonde `#523` (`0,289` vs `0,455` sur `bb-probe` `a3abc74e #600..#611`).

Le désassemblage de la fonction d'évaluation `LIGHT_TABLE_1` de l'ELF PS4 (`0xd1e630..0xd1f030`, deux appelants : `0xd03adf` avec `r8d = 1` et `0xd1c981` avec `r8d = 0` par défaut) établit l'algorithme exact de Naughty Dog :

1. **Sélection `K+1` plus proches sondes** (`0xd1e7c2..0xd1eae6`) : en mode par défaut (`r8d = 0`), **`K = 5`** (distance euclidienne isotrope ; `K = 16` avec échelle `(1, 2, 1)` lorsque `r8d = 1`).
2. **Rayon de troncature `d_max`** (`0xd1eaec..0xd1eb19`) : `idx = min(K, N - 1)`, `d_max = sqrt(dist_sq[idx])` — soit la distance à la **6e plus proche sonde** lorsque `N >= 6`.
3. **Pondération quadratique de Wendland/Shepard** (`0xd1ee70..0xd1ee92`) :
   - `t_i = max(0, (d_max - d_i) / d_max)` pour `i = 0 .. min(K, N) - 1`
   - `w_i = t_i * t_i`
   - Normalisation `w_i / sum_w` si `sum_w >= 0.001f` (`0xe690dc`, `0xd1ee94..0xd1ef87`), copie directe si `N == 1` (`0xd1edd7..0xd1ee42`), et repli moyenne uniforme si toutes les `K+1` sondes sont confondues ou équidistantes.

Sur `menu-temple.pak` autour de `#516` / `#523` (`y = 29,5`), cette formule donne `C0 = (6,80 ; 3,51 ; 2,65)` contre `(6,92 ; 3,54 ; 2,66)` sur `bb-probe a3abc74e #600` (contre `(5,53 ; 2,92 ; 2,22)` avec l'ancien `1/d` sur 4 sondes, soit -20 %).

## Modifications

- [`src/u2_standalone/preview_depth.h`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/preview_depth.h) : remplacement de la convention `4-nearest 1/d` dans `PreviewDepthImage::probe_coefficients` par l'interpolation quadratique `K=5` (`d_max = d_5`, `w_i = max(0, 1 - d_i/d_max)^2`, seuil `sum_w >= 0.001`) prouvée par `0xd1e630..0xd1f030`.
- [`src/u2_engine/u2_engine_tests.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : +3 assertions fonctionnelles vérifiant la formule exacte sur 6 sondes (`42 / 2.2 = 19.0909`), le poids nul de la 6e sonde (`d_max`), et le repli propre sur sondes équidistantes (`sum_w < 0.001`).

## Validation et résultats

- Build `-Target Native` (`-Wall -Wextra -Werror`) : **PASS** (0 avertissement).
- `git diff --check` : propre.
- Validation Khronos (`BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `out/test-runs/native-dd2nrxl6/runtime.log`) : **0 VUID / 0 erreur Khronos**, **1228/1228 PASS**, 6 shaders PS4 recompilés actifs, sortie `0`.
- Natif standard (`out/test-runs/native-m3_o4uvb/runtime.log`) : **1223/1223 PASS**, sortie `0`.
- Effet visuel réel `1920×1080` (`C117e` vs `C117c` : `30,22 %` des pixels mis à jour, `max_diff = 137`, `MAE = 1,37`) :
  - **Feuilles bas-droite `[1380..1880, 480..950]`** : `GREEN 61 567 → 70 733 (+14,9 %)`, moyenne `(19,3 ; 35,0 ; 2,2) → (25,2 ; 44,1 ; 3,0)` (+26 % luminance verte), `DARK (<25) 97 094 → 84 097 (-13,4 %)`.
  - **Feuilles haut-droite `[1250..1880, 0..180]`** : `GREEN 35 626 → 40 052 (+12,4 %)`, moyenne `(17,9 ; 36,2 ; 2,5) → (24,4 ; 47,3 ; 3,0)` (+31 % luminance verte), `DARK 36 844 → 28 571 (-22,5 %)`.
- Preuve visuelle : [`docs/preuves_avancement/2026-12-01/c117e-light-table-wendland-k5.png`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-12-01/c117e-light-table-wendland-k5.png).

## Limites et suite

- Le mode anisotrope `r8d = 1` (`K = 16`, échelle verticale `(1, 2, 1)`) utilisé par certains acteurs (`0xd03adf` ou bit `0x400000` dans `0xd1c880`) n'est pas encore distingué par flag d'instance.
- L'animation vent et les normales G-buffer `#8` sur `title-vine-d`, ainsi que le Palier 3 ADR-007 (`#21` `55af766b` / `a3abc74e`), restent pour les prochaines itérations.
