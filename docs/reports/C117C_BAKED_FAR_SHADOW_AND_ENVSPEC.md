# C117c — Ombre solaire lointaine bakée `id=8.w` (`55af766b`) et synchronisation `temple_frag.inc` (`envSpec` `a3abc74e`)

## Hypothèse et découvertes

1. **Ombre solaire lointaine `id=8.w` (`50411a0b.glsl:379` + `55af766b.glsl:335, 375-377`)** : dans `55af766b.glsl`, au-delà de 35–40 m (`shadowFade = clamp(-0.2 * dist + 8.0, 0, 1)`), l'ombre dynamique `fs_img9.w` se fond vers la composante `W` du flux baké `id=8` (`out_attr4.w = buf[3].w`, déjà transporté dans `coefficients[4].w` depuis C117a) : `effectiveShadow = mix(baked.w, shadow, shadowFade)`. Jusqu'ici `temple.frag:198` forçait `mix(1.0, shadow, shadowFade)`, laissant passer le soleil direct sur les surfaces bakées lointaines avec `id=8.w = 0`.
2. **Synchronisation des deux copies `temple_frag.inc`** : le test GPU C117c a immédiatement révélé que `vulkan_temple_renderer.cpp` inclut `"temple_frag.inc"` (le fichier local `src/u2_standalone/temple_frag.inc`), qui était resté à la version C117a (`85 265` octets) pendant C117b alors que seul `src/u2_standalone/shaders/temple_frag.inc` avait été regénéré. La synchronisation des deux copies (`96 740` octets, SHA-256 `84d11bba659ba386`, identique à `out/gpu/temple_frag.inc`) active enfin sur GPU le spéculaire cubemap `a3abc74e` (sans `shSpec`) posé en C117b en plus de `id=8.w`.

## Modifications

- [`src/u2_standalone/shaders/temple.frag`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag), [`src/u2_standalone/shaders/temple_frag.inc`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple_frag.inc) et [`src/u2_standalone/temple_frag.inc`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_frag.inc) :
  - `effectiveShadow = mix(hasBaked ? clamp(coefficients[4].w, 0.0, 1.0) : 1.0, shadow, shadowFade)` selon `55af766b.glsl:375-377`.
  - Synchronisation exacte des deux `.inc` suivis (activant sur GPU le spéculaire cubemap `interior_01` sans `shSpec` de `a3abc74e` sur `!hasBaked`).
- [`src/u2_engine/u2_engine_tests.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : +1 assertion GPU HDR vérifiant qu'à 50 m (`shadowFade == 0`), un triangle baké avec `id=8.w = 0` reste noir (`< 0,01`) tandis qu'un triangle avec `id=8.w = 1` reçoit le soleil direct (`> 30`).

## Résultats et validation

- Build `-Target Native` (`-Wall -Wextra -Werror`) : **PASS** (0 avertissement), `git diff --check` OK.
- Validation Khronos (`BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `out/test-runs/native-8733usql/runtime.log`) : **0 VUID / 0 erreur Khronos**, **1225/1225 PASS**, 6 shaders PS4 recompilés actifs (`#24 → #29` + `#48 → #53`), sortie `0`.
- Natif standard (`out/test-runs/native-dhhxw2wr/runtime.log`) : **1220/1220 PASS**, sortie `0`.
- **Effet visuel spectaculaire sur les feuilles `title-vine-d`** (activation réelle du retrait de `shSpec` + cubemap `interior_01`) :
  - Bas-droite `[1380..1880, 480..950]` : pixels verts **`1 978` (C117a) → `3 013` (C117b) → `10 233` (C117c, +417 %)**, moyenne **`(25,2 ; 44,0 ; 2,9)` (`G/R = 1,75`, vert émeraude)**, pixels olive/brun `29 306 → 20 798` (-8 508).
  - Haut-droite `[1250..1880, 0..180]` : pixels verts **`3 922` → `4 000` → `6 228` (+59 %)**, moyenne **`(22,8 ; 44,4 ; 3,3)` (`G/R = 1,95`)** proche de `bb-probe` `(22,1 ; 40,6 ; 17,2)`, pixels olive `13 267 → 11 007`.
- Preuve visuelle : [`docs/preuves_avancement/2026-11-30/c117c-baked-far-shadow-and-envspec.png`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-30/c117c-baked-far-shadow-and-envspec.png).

## Limites et suite

- L'écart résiduel de luminosité/pose sur les feuilles provient de la pondération `1/d` (`0,289` sur `#523` vs `0,455` sur la grille spatiale PS4 `LIGHT_TABLE_1`) et de l'animation vent + normales G-buffer `#8` non encore portées.
- Attention build : `src/u2_standalone/temple_frag.inc` et `src/u2_standalone/shaders/temple_frag.inc` doivent toujours être maintenus identiques (ou unifiés dans `CMakeLists.txt`).
- Prochaine étape : unifier l'include `temple_frag.inc` ou porter l'interpolation spatiale `LIGHT_TABLE_1` / Palier 3 ADR-007 `#21`.
