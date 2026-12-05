# C118c — Pose `ANIM` embarquée des bannières `temple-cloth-banner-single` (201 f) et du saule `title-vine-d` (26 f)

## Hypothèse et preuves

L'audit binaire de `temple-cloth-banner-single.pak` et `title-vine-d.pak` a montré que chacun embarque déjà son propre squelette `JOINT_HIERARCHY` et son propre clip `ANIM` (`0x41430104`), utilisant uniquement les 8 opcodes `orbisanim` portés en `C118b` (`0x0316`, `0x0318`, `0x060B`, `0x041B`, `0x041D`, `0x041E`, `0x040F`, `0x0410`) :

- `temple-cloth-banner-single.pak` : `1` clip, `201 frames @ 10 fps`, `117 joints` (`hierarchy_hash = 0x5C770DDE`).
- `title-vine-d.pak` : `1` clip, `26 frames @ 5 fps`, `26 joints` (`hierarchy_hash = 0xF7766EDF`).

## Modifications

- [`src/u2_engine/ndlib/io/package_manager.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp) (`load_level_actors_preview_impl`) : décodage du clip `ANIM` embarqué dans chaque modèle `SimpleActor` et calcul de ses matrices de skinning LBS lorsque `embedded_clip.hierarchy_hash == jh.hierarchy_hash`, appliqué par défaut aux instances sans `spawn_anim_clip` externe (les 8 `temple-cloth-banner-single`, `title-vine-d`, ainsi que les 15 `convoy-rock` de `con-2-mid`).
- [`src/u2_engine/u2_engine_tests.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : +1 assertion vérifiant le décodage des clips embarqués de `temple-cloth-banner-single` (`201 frames`, `0x5C770DDE`) et `title-vine-d` (`26 frames`, `0xF7766EDF`).

## Validation et résultats

- Build `-Target Native` (`-Wall -Wextra -Werror`) : **PASS** (0 avertissement).
- `git diff --check` : propre.
- Validation Khronos (`BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `out/test-runs/native-itd8qzl1/runtime.log`) : **0 VUID / 0 erreur**, **1231/1231 PASS**, `menu-temple` **`skinned = 23/23`**, `con-2-mid` `skinned = 15/15`, sortie `0`.
- Natif standard (`out/test-runs/native-ddhsfzsa/runtime.log`) : **1226/1226 PASS**, sortie `0`.
- Effet visuel réel `1920×1080` (`14,52 %` de l'écran modifié vs `C118b`, `max_diff = 240`) :
  - **MAE 3×3 plein écran normalisée vs `bb-probe` : `19,54 (C117e) → 19,18 (C118c)`** (toutes les 9 zones améliorées ou stables).
  - `Grid[1,2]` : `17,57 → 16,22` (`-1,35`) ; `Grid[2,2]` : `19,42 → 18,44` (`-0,98`) ; `Leaves_BotRight` : `17,97 → 16,96` (`-1,01`) ; `Grid[1,0]` : `16,64 → 16,33` (`-0,31`).
- Preuve visuelle : [`docs/preuves_avancement/2026-12-01/c118c-banners-willow.png`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-12-01/c118c-banners-willow.png).

## Limites et suite

- Toutes les poses sont encore évaluées à la **frame 0** (`frac = 0`) ; l'animation temps réel en boucle (`frame_index` + interpolation `keyA`/`keyB` dans `0x040F`/`0x0410` pour pigeons, bannières et feuilles) et l'audit du sur-éclat `Ceiling_Godrays` (`+30`) / Palier 3 ADR-007 (`#21`) restent pour les itérations suivantes.
