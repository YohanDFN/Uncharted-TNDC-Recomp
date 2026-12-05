# C115d — Géométrie des godrays `barndoor` / `skinny-hres` (`part-menu.bin`) et clamp RGB `godrays.frag` sur `menu-temple`

Date : `2026-11-28` · Branche : `dev-native` · Base : `c7e9c09`

## 1. Hypothèse falsifiable
L'audit `C115d` ([`c115d_audit_result.md`](../scratch/c115d_audit_result.md), délégué à Codex `gpt-6.2-sol`) sur `dc2/part-module/part-menu.bin`, `menu-temple-ingame10.pak` et les 24 quads capturés `C33` (`godrays_data.h`) a isolé trois écarts prouvés dans le rendu des godrays natifs :
1. **`menu-godray-barndoor`** (`part-menu.bin`, 4 émetteurs à `0xD0`, `0x18B0`, `0x2600`, `0x2B70`) : les 4 émetteurs ont `+D0 = (8.5, 15.0, 17.0)` et `+E8 + 0x20/+0x24 = (0, -1.2), (-1.2, 0), (0, +1.2), (+1.2, 0)`. Le natif construisait une boîte fermée `8.5 × 2.4` avec les faces latérales décalées à `±4.25` (au lieu de `±1.2`, soit `3.05 m` d'erreur) et rétrécies à `2.4 m` (au lieu de `8.5 m`).
2. **`menu-godray-skinny-hres`** (`part-menu.bin`, 2 émetteurs X/Y à `0x640`, `0x1E40`) : `+D0` donne les bornes de longueur `[9, 12]` (moyenne `10.5`), et les 16 quads `C33` ont leur arête haute ancrée exactement au spawner (`top = 0.0`) en descendant jusqu'à `+9.61..+11.85 m`. Le natif utilisait `top = -2.0` et `bottom = +8.8` (trop haut de `2 m` et trop court de `2–3 m`).
3. **`godrays.frag`** : absence du `max(vec3(0.0), ...)` en sortie RGB (`1316fb95.glsl:175-177`).

## 2. Modifications (implémentation déléguée à Codex `gpt-6.2-sol`)
- [`src/u2_engine/ndlib/render/ngen/fx_preview.h`](../src/u2_engine/ndlib/render/ngen/fx_preview.h) & [`fx_preview.cpp`](../src/u2_engine/ndlib/render/ngen/fx_preview.cpp) :
  - Ajout dans `U2NativeGodrayPartParams` des 4 décalages signés `barndoor_offsets`, `barndoor_offset_count`, `barndoor_length_min`/`max`, `skinny_length_min`/`max`, et passage des défauts `skinny_top = 0.0f`, `skinny_bottom = 10.5f`.
  - Décodage atomique dans `u2_native_ParseMenuFxParamsFromPartModule` des 4 émetteurs `barndoor` (signes conservés, bornes `[15, 17]`) et des émetteurs `skinny-hres` (bornes `[9, 12]`, `skinny_top = 0.0f`, `skinny_bottom = 10.5f`), avec rejet strict sans écriture sur `*out` en cas de buffer tronqué ou pointeur hors plage.
  - Reconstruction dans `u2_native_BuildGodrayQuads` des 4 plans `barndoor` larges (`8.5 × scale`) centrés à `P + scale * (dx*ax + dy*ay)` et des 2 plans croisés `skinny-hres` ancrés à `top = 0.0` et étendus à `bottom = 10.5 × scale` le long de `+Z`.
- [`src/u2_standalone/shaders/godrays.frag`](../src/u2_standalone/shaders/godrays.frag) & `shaders/godrays_frag.inc` : ajout du clamp `max(vec3(0.0), ...)` sur le RGB de sortie et recompilation SPIR-V (`glslc --target-env=vulkan1.0`).
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : 10 nouvelles assertions `C115d` vérifiant le décodage réel de `part-menu.bin`, la publication atomique sur fixture DC00 tronquée / pointeur hors bornes, et la géométrie exacte en repère local des 4 quads `barndoor` et 2 quads `skinny-hres` (`near` renommé `approx_eq` pour éviter la macro Windows `<windef.h>`).

## 3. Résultats & Validation
- `git diff --check` : OK (aucun problème d'espaces/fins de lignes).
- Build MSYS2 (`scratch/build_msys2.ps1`) : `bb-probe.exe` et `uncharted2-native.exe` compilés sans erreur.
- **Natif** (`scratch/run_native_test.ps1 5` avec `BB_NATIVE_CAPTURE`) : **1192/1192** assertions C++23 (`+10` assertions `C115d`), sortie `0`, `~2.27 ms` GPU/frame.
- **Hybride** (`scratch/run_test.ps1 15`) : **SelfTest 887**, **EngineTest 831 DC + 1167/1167**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- **Impact visuel mesuré** ([`c115d-menu-root.png`](preuves_avancement/2026-11-28/c115d-menu-root.png), galerie [`preuves_avancement.html#c115d-menu-root`](preuves_avancement/2026-11-28/preuves_avancement.html#c115d-menu-root)) :
  - L'auto-exposition adaptative descend naturellement de **`1.71`** (`C115c`) à **`1.23`** (`C115d`), se rapprochant de la référence PS4 `1.0369`.
  - Les faisceaux `skinny-hres` descendent désormais derrière la dague phurba (`bg_below_dagger (0.50, 0.56)` : `(82, 81, 56)` → `(88, 86, 63)` vs `(127, 126, 85)` sur `bb-probe`) et les plans larges `barndoor` croisent à `±1.2 m` (`bg_upper_beam (0.45, 0.34)` : `(67, 62, 49)` → `(70, 64, 51)` vs `(85, 75, 53)` sur `bb-probe`).

## 4. Limites & Prochaine expérience (`C115e`)
- Les variations par quad (`attr1.a` jusqu'à `1.247`, longueurs tirées dans `[15, 17]` / `[9, 12]`), la passe demi-résolution `#27`/`#28` (`b4fa3a82`) et la loi d'émission/vitesse de `menu-light-dust` (`paper-emitter1`, 703 quads en passe `#29`) restent à prouver côté ELF avant toute implémentation.
- **Prochaine étape (`C115e`)** : calibration de l'exposition (`E ≈ 1.0369` vs auto-exposition `1.23`), éclairage indirect SH du fond et réévaluation des pics spéculaires sur `title-vine-d`.
