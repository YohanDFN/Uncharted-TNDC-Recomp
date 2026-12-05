# Chantier C124 — Prédiction inter-items `orbisanim 0x041B` (`0xD3D9B0` / `0xD46700`) et animation réelle des feuilles `title-vine-d`

## Hypothèse
En mode live, les feuilles de premier plan (`title-vine-d`, 4 sous-meshes `Submesh0/13/27/40`) bougeaient 8× moins qu'en hybride `bb-probe` (`10,69 mm` max vs `83,32 mm` sur `Submesh0`) parce que le décodeur natif `0x041B` (`geometry_preview.cpp`) ignorait les sélecteurs prédictifs inter-items (`px`, `py`, `pz`) présents dans le descripteur `d`, laissant 21 des 25 joints (dont toute la chaîne `vine_a`) figés à `0,004°`.

## Preuves
1. **Audit Codex lecture seule** (`scratch/c124_vine_anim_audit.md`) :
   - Confirme que les 4 sous-meshes de `title-vine-d` sont bien dans `animated_rigs`, re-skinnés chaque frame et lus par le Z-prepass `#8` et `ps4_actor_a3abc74e.vert`, mais que le clip `idle` (`26` clés à `5 Hz`) ne produisait que `0,003°–0,022°` sur `joint_1..4` (et toute `vine_a`) et `1,25°` sur les 4 `joint_5` (`10,69 mm` max).
2. **Sondes bornées `bb-probe` `C124a`, `C124b`, `C124d`** :
   - `C124a` (`out/test-runs/hybrid-5hcive_x/runtime.log`) : sur 360 frames (~6 s), `Submesh0` (`8 176` sommets) bouge de **`max = 83,321 mm`**, **`p95 = 50,671 mm`**, **`p50 = 21,306 mm`**, `7 936` sommets > `1 mm`, `6 894` > `10 mm`, `434` > `50 mm`.
   - `C124b` (`out/test-runs/hybrid-pbf9yo2o/runtime.log`) : la palette d'os `buf[5]` (`26 × 48 B = 1 248 B`) du CS `#54` (`0x8f067540`) montre une accumulation linéaire exacte **`1×, 2×, 3×, 4×, 5×`** sur toutes les 5 chaînes `vine_a..e_joint_1..5` (`1,124°–1,248°` par joint → `5,62°–6,24°` au bout, jusqu'à `109,20 mm` sur `vine_c_joint_5`).
   - `C124d` (`out/test-runs/hybrid-onv6y3z0/runtime.log`) : l'axe de rotation exact est `(-0.001, +0.997, -0.079)` (identique à `q_base` de `0x041D` dans `title-vine-d.pak`), avec `vine_a` = `+vine_d`, `vine_b` = `-vine_d`, `vine_c` en quadrature et `vine_e` déphasée.
3. **Désassemblage `out/big2/eboot.elf` (`0x00D3D9B0` + `0x00D46700`)** :
   - `0xD3DA62..0xD3DB33` maintient deux accumulateurs vectoriels `prev_A` (`xmm2`) et `prev_B` (`xmm3`), initialisés à `0` et passés en 3e argument vectoriel à `0xD46700` à chaque item `i`.
   - `0xD467EA..0xD46891` extrait 3 sélecteurs de 2 bits depuis le descripteur `d` : `px = (d >> 6) & 3`, `py = (d >> 14) & 3`, `pz = (d >> 30) & 3`. Si `p != 0`, `prev[p - 1]` est additionné à la composante déquantifiée `min + scale * q`.

## Modifications
- [`src/u2_engine/ndlib/render/ngen/geometry_preview.cpp`](../src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) : ajout de `prev_vec[2]` et des sélecteurs prédictifs `px/py/pz` dans `opcode == 0x041B` (`u2_native_ReadAnimFrameMulti`).
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : assertion fonctionnelle `C124` vérifiant que `EvaluateNativeAnimAtTime("title-vine-d", nullptr, ...)` restaure ~`1,25°/joint` entre `t = 0,0 s` et `t = 2,6 s` sur les chaînes `vine_a`, `vine_b`, `vine_d` et `vine_e`.

## Résultats visuels et validation
- Capture réelle à `t = 2,6 s` (`BB_NATIVE_CAPTURE_TIME=2.6`, `native-hmx9pczp`) : [`docs/preuves_avancement/2026-12-05/c124-vine-predictive-t26.png`](preuves_avancement/2026-12-05/c124-vine-predictive-t26.png).
- Mouvement mesuré dans la zone droite des feuilles (`x = 1300..1920`, `t = 0,0 s` `native-f7n3joap` vs `t = 2,6 s` `native-hmx9pczp`) : **`35,0 %` des pixels > `5`**, **`19,2 %` > `15`**, **`6,4 %` > `40`**, `max_diff = 202`, sans artéfact de profondeur ni de skinning.
- `git diff --check` : propre ; build `-Target Native -Deploy` (`-Wall -Wextra -Werror`) : PASS (0 avertissement).
- Khronos ADR-007 live animé (`out/test-runs/native-744oo8fx/runtime.log`, `BB_ADR007_TONEMAP=1`, `BB_NATIVE_STATIC_SCENE=0`, `VK_LAYER_KHRONOS_validation`) : **0 VUID / 0 erreur**, **1250/1250 PASS**, sortie `0`.
- Natif standard (`out/test-runs/native-0f4itcsg/runtime.log`) : **1242/1242 PASS**, sortie `0`.
- `vk_rasterizer.cpp` restauré et `bb-probe.exe` recompilé au propre.

## Limites et suite
- Ce correctif bénéficie à tous les clips `orbisanim` utilisant `0x041B` prédictif dans le jeu (bannières, pigeons, personnages).
- Suite backlog : portage du dernier shader `#21` (`0x3df591b2`, `pigeon-fma`, 2 draws restants → 100 % `#21`) et déphasage par instance des 8 bannières `temple-cloth-banner-single`.
