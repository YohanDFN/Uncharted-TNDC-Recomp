# C118b — Décodeur `orbisanim` multi-frames (`0x060b`..`0x0410`) et 2 pigeons `pigeon-fma` sur la statue

## Hypothèse et preuves ELF

Sur `menu-temple` (`PAGE_ROOT_MAIN`), les 14 placements `pigeon-1..14` (`pigeon-fma`) sont sérialisés à `(0, 0, 0)` dans `SPAWNER_GROUP` et positionnés par les 14 clips 816 frames d'`anim-menu.pak` (`hierarchy_hash = 0xFE7679E4`).

Le désassemblage complet des 6 handlers `orbisanim/source/commands.cpp` dans `eboot.elf` (table `PT_SCE_RELRO` `0x1049F70` résolue via `DT_SCE_RELA`) établit exactement :

1. **`0x060B` (`0x00D3B900`)** : décompression bitstream depuis le flux de frames (`chunk_end + frame_off`) vers `keyCache` (`stride = 32 B`, permutation `0xDF35A0` byte-swap 32-bit BE→LE).
2. **`0x041B` (`0x00D3D9B0` + `0x00D46700`)** : déquantification de vecteurs 3D `min + scale * q` (scale/min compressés sur 16 octets + descripteur de bit-widths `(bx, by, bz_off, bz)`).
3. **`0x041D` (`0x00D3DCE0`)** : carte exponentielle `exp(v)` (polynômes de Taylor `sinc`/`cos` en `r^2`, rodata `0xE5CFD0..0xE5D030`) multipliée par un quaternion de base SoA par paires `int16 / 32768` (`quat_mul(q_base, exp(v))`).
4. **`0x041E` (`0x00D3DF20`)** : `quat_mul(quat_mul(q_left, exp(v)), q_right)` avec `q_left`/`q_right` entrelacés en `int16 / 32768`.
5. **`0x040F` (`0x00D3C540`)** & **`0x0410` (`0x00D3C6D0`)** : écriture des translations/échelles (`c % 3 == 0` Scale, `c % 3 == 2` Translation) et rotations (`c % 3 == 1` Rotation) dans la pose de sortie (frame 0, `frac = 0`).

## Modifications

- [`src/u2_engine/ndlib/render/ngen/geometry_preview.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) : support des clips multi-frames (`frame_count >= 1`) et implémentation bornée des 6 opcodes `0x060B`, `0x041B`, `0x041D`, `0x041E`, `0x040F`, `0x0410` (plus indexation directe `data_off + i * 6` pour `0x0316`) dans `u2_native_ReadAnimPreviewMulti`.
- [`src/u2_standalone/temple_preview.h`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h) : chargement uniforme de tous les `SimpleActor` de `menu-temple` via `u2_native_LoadLevelActorsPreview` (`23 placements, 34 meshes, 15 textures, skinned = 14`).
- [`src/u2_engine/u2_engine_tests.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : +1 assertion vérifiant le décodage des 14 clips `anim-menu.pak` (`menu-page-nose` et `menu-page-sit`, `816 frames`, `0xFE7679E4`, translations racines finies distinctes `> 10 m`) et mise à jour du test `proto` (désormais `walk`, `31 frames` décodé !).

## Validation et résultats

- Build `-Target Native` (`-Wall -Wextra -Werror`) : **PASS** (0 avertissement).
- `git diff --check` : propre.
- Validation Khronos (`BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `out/test-runs/native-7offhgl2/runtime.log`) : **0 VUID / 0 erreur**, **1230/1230 PASS**, `anim-menu` `17/17` entrées actives (`14` clips `ANIM`), `menu-temple` `skinned = 14`, sortie `0`.
- Natif standard (`out/test-runs/native-o8csqxmi/runtime.log`) : **1225/1225 PASS**, sortie `0`.
- Effet visuel réel `1920×1080` : les **2 pigeons `pigeon-fma`** apparaissent posés à leur emplacement exact sur la statue — `menu-page-sit` sur la main/sceptre (`Hand_Pigeon` `diff > 15 = 792 px, max_diff = 209`) et `menu-page-nose` sur le diadème (`Head_Pigeon` `diff > 15 = 2 217 px, max_diff = 231`).
- Preuve visuelle : [`docs/preuves_avancement/2026-12-01/c118b-pigeons.png`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-12-01/c118b-pigeons.png).

## Limites et suite

- L'évaluation actuelle décode la **frame 0** (`frac = 0`) ; l'avance temporelle en boucle (`frame = t * fps % frame_count`, avec interpolation `keyA`/`keyB` de `0x040F`/`0x0410`) et l'application du clip 201 frames de `temple-cloth-banner-single.pak` relèvent de `C118c`.
