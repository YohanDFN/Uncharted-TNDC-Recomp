# C117b — SH uniforme par draw (`a3abc74e`) et spéculaire cubemap sur les feuilles `title-vine-d`

## Hypothèse et diagnostic

Sur `menu-temple` (`PAGE_ROOT_MAIN`), les feuilles de saule au premier plan (`title-vine-d`, 4 sous-meshes `Submesh0/13/27/40`, `objects/vines/fma-willow-leaf:default`) apparaissaient beaucoup plus sombres/écrasées en bas à droite (`DARK = 23 523` vs `7 726` sur `bb-probe`, `GREEN = 1 978` vs `5 683`) et plus ternes/olive que sur `bb-probe` (`reference-titre-hybride-2026-11-11.png`).

L'audit (`codex_leaves_audit_report.md` + vérification directe `menu-temple.pak` / `scratch/c115i_bbprobe_lighting.log` / `scratch/c115e_a3abc74e.glsl`) a établi :

1. **Albédo et ombres conformes** : `leafs-willow-color.tga` (`256×256`, `DXGI 72 BC1_UNORM_SRGB`, `chunk-21-tstrm`) décode à une moyenne RGB8 de `(48,05 ; 81,39 ; 20,14)` (99,76 % `G > R`, linéaire `(0,030 ; 0,082 ; 0,007)`). Les 24 022 sommets de `title-vine-d` sont dans les deux cascades d'ombres (`shadow = 0`, toit bloquant à 7,38 m).
2. **Base SH `evalShIrradiance` exacte** : la comparaison des 9 bandes SH de la sonde `#523` (`LIGHT_TABLE_1` `menu-temple.pak`, `0x2ce00`, `pos = (-76,24 ; 30,49 ; -26,52)`) avec `fd[80..118]` de `a3abc74e #600..#611` donne le même signe et le même ratio `+0,455` sur les 9 bandes (`L0..L8`), correspondant à l'interpolation linéaire verticale entre `#516` (`y = 28,49`) et `#523` (`y = 30,49`) au centre de `title-vine-d`.
3. **Spéculaire `shSpec` absent dans `a3abc74e`** : `a3abc74e #600..#611` porte `fd[136] = 1` et `fd[134] = 0,0`, ce qui annule `_685.._687` (`shSpec = 0`) dans `a3abc74e.glsl:291-325` et utilise la cubemap `interior_01` modulée par `5 * envCube * (1 - (1 - min(1, sh))^2) * ssao^3 * specTint * specEnergy * ao`. Le remplacement seul (`EXP1`) n'a modifié que les bannières/reflets (`< 1/255` sur `title-vine-d`), réfutant `shSpec` comme cause principale.
4. **SH uniforme par draw vs SH par sommet** : dans `bb-probe`, les 4 draws `a3abc74e #600..#603` de `title-vine-d` partagent une **unique matrice SH uniforme par draw** (`fd[80..118]`) évaluée au centre de l'acteur. En natif, `prepare_temple_geometry` évaluait `PreviewDepthImage::probe_coefficients` par sommet : la moitié inférieure de `title-vine-d` (`y = 24,9..27,5`) perdait la sonde `#523`, faisant chuter l'irradiance `-Z` de `~5,85` à `~0,19` et écrasant les feuilles en noir sous le pied de courbe filmique `#48`.

## Modifications

- [`src/u2_standalone/shaders/temple.frag`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag) (+ `temple_frag.inc`) : sur les surfaces sans radiosity bakée (`!hasBaked`), remplacement du repli `shSpec` par la loi cubemap prouvée de `a3abc74e.glsl:297-324, 403-419` via `sampleEnvCubemap` (déjà liée à `interior_01`).
- [`src/u2_standalone/vulkan_temple_renderer.h`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.h) & [`src/u2_standalone/vulkan_temple_renderer.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.cpp) : ajout d'un point d'échantillonnage SH uniforme optionnel (`uniform_sh_point`) dans `prepare_temple_geometry`, alimenté par le centre de boîte englobante monde des meshes sans radiosity bakée (`SimpleActor` `title-vine-d` et bannières).
- [`src/u2_engine/u2_engine_tests.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : +2 assertions fonctionnelles (`uniform_sh_point` uniforme sur tous les sommets + rejet d'un point non fini sans mutation).

## Résultats et validation

- Build `-Target Native` (`-Wall -Wextra -Werror`) : **PASS** (0 avertissement).
- Validation Khronos (`BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `out/test-runs/native-y2k1w6lc/runtime.log`) : **0 VUID / 0 erreur Khronos**, **1224/1224 PASS**, 6 shaders PS4 recompilés actifs (`#24 → #29` + `#48 → #53`), sortie `0`.
- Natif standard (`out/test-runs/native-4g45v2ro/runtime.log`) : **1219/1219 PASS**, sortie `0`.
- Effet visuel sur les feuilles bas-droite `[1380..1880, 480..950]` :
  - Pixels verts (`G > R+5`, `G > B+10`) : **`1 978 → 3 006` (+52 %)**, moyenne `(37,6 ; 45,8 ; 10,4) → (42,6 ; 51,2 ; 12,1)` (réf. `bb-probe` : `5 683`, `(44,0 ; 65,3 ; 10,9)`).
  - Pixels écrasés sombres (`< 25`) : **`23 523 → 20 435`** (-3 088 pixels).
  - MAE grille 3×3 plein écran vs `bb-probe` : **`36,83 → 35,67` (-1,16)**.
- Preuve visuelle : [`docs/preuves_avancement/2026-11-30/c117b-willow-uniform-sh-envspec.png`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-30/c117b-willow-uniform-sh-envspec.png).

## Limites et suite

- L'interpolation natif 4 plus proches sondes (`1/d`) donne un poids de `0,289` sur `#523` au centre de `title-vine-d` contre `0,455` sur la grille spatiale PS4 de `bb-probe`, et la pose d'animation vent + normales G-buffer `#8` diffèrent encore légèrement : les feuilles restent un peu plus chaudes/sombres que `bb-probe`.
- Prochaine étape : porter l'interpolation spatiale de `LIGHT_TABLE_1` (ELF `D1EFB0`) ou passer au Palier 3 ADR-007 sur `#21` (`a3abc74e` / `55af766b`) et raccorder la composante `W` d'ombre lointaine du flux `id=8`.
