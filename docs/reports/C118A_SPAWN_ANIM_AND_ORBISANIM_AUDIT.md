# C118a — Décodage `ss-play-anim-on-spawn` (`SPAWNER_GROUP`) et audit `orbisanim` (`anim-menu.pak`)

## Constat et preuves binaires

Sur `menu-temple` (`PAGE_ROOT_MAIN`), les 14 instances `pigeon-1`..`pigeon-14` (`pigeon-fma`) de `menu-temple-ingame10.pak` sont sérialisées à `(0, 0, 0)` avec quaternion identité, car leur placement monde provient de leurs clips d'animation `anim-menu.pak` :

1. **PropertyMap `SimpleActor` à `record + 0x68`** (`menu-temple-ingame10.pak`, page 0 `0x2e60`) :
   - `*(u64*)(pmap + 0)` = tableau de `*(u32*)(pmap + 8)` entrées `(u32 key_hash, u32 pad, u64 val_ptr)`.
   - Pour les 14 `pigeon-*` :
     - `0x45C51F9F` (`type = 5`, string) = `"ss-play-anim-on-spawn"`
     - `0x8C01D740` (`type = 5`, string) = `"menu-temple"`
     - `0x9FD65E3F` (`type = 5`, string) = `"menu-page"`, `"menu-page-a"`..`"menu-page-k"`, **`"menu-page-nose"`** (`pigeon-13`, perché sur le diadème) et **`"menu-page-sit"`** (`pigeon-14`, perché sur la main).
   - Le manifeste `pak22_ps4.txt` (`menu-temple`) déclare `actor anim-menu`, `actor pigeon-fma`, `actor temple-cloth-banner-single`, `actor title-vine-d`.
2. **Clips `ANIM` (`0x41430104`) dans `anim-menu.pak`** :
   - 14 entrées `ANIM`, toutes avec `hierarchy_hash = 0xFE7679E4` (`pigeon-fma`), `chunks = 1`, `frames = 816`, `fps = 30.0`, `num_static = 19`.
   - Opcodes présents : `0x0316` (40 canaux statiques, déjà décodé) + 6 opcodes dynamiques multi-frames (`0x060b`, `0x041b`, `0x041d`, `0x041e`, `0x040f`, `0x0410`), rejetés jusqu'ici par le garde `frame_count != 1` de `u2_native_ReadAnimPreviewMulti`.
3. **Table de dispatch `orbisanim` localisée dans `eboot.elf`** :
   - Dispatcher : `0x00D3B2E0` (`orbisanim/source/commandblock.cpp`), table `PT_SCE_RELRO` à `0x1049F70` (résolue via `DT_SCE_RELA`).
   - Handlers (`orbisanim/source/commands.cpp`) :
     - `0x0b` (`0x060b`) → `0x00D39850` → `0x00D3B900` (décompression bitstream vers `keyCache`, 2 frames consécutives)
     - `0x1b` (`0x041b`) → `0x00D3A1A0` → `0x00D3D9B0` (déquantification `keyCache`)
     - `0x1d` (`0x041d`) → `0x00D3A240` → `0x00D3DCE0` (déquantification `keyCache`)
     - `0x1e` (`0x041e`) → `0x00D3A290` → `0x00D3DF20` (déquantification `keyCache`)
     - `0x0f` (`0x040f`) → `0x00D39990` → `0x00D3C540` (LERP `keyA + frac * (keyB - keyA)` → `out_pose[dest & 0xfff0]`)
     - `0x10` (`0x0410`) → `0x00D399D0` → `0x00D3C6D0` (interpolation quaternions → `out_pose[dest & 0xfff0]`)

## Modifications (`C118a`)

- [`src/u2_engine/ndlib/render/ngen/geometry_preview.h`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/geometry_preview.h) & [`.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) : ajout de `spawn_anim_clip` dans `U2NativeActorPlacementPreview` et lecture bornée/alignée de la `PropertyMap` optionnelle `+0x68` (`0x45C51F9F == "ss-play-anim-on-spawn"` + `0x9FD65E3F`) dans `u2_native_ReadSimpleActorPlacements`.
- [`src/u2_engine/ndlib/io/package_manager.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp) : résolution data-driven des packages `anim-*` du manifeste dans `load_level_actors_preview_impl`, décodage de `JOINT_HIERARCHY` sur les acteurs, et branchement du skinning LBS (`EvaluateAnimPoseWorld` → `ComputeSkinMatrices` → `SkinMeshLBS`) dès que le clip `spawn_anim_clip` est disponible.
- [`src/u2_engine/u2_engine_tests.cpp`](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : +1 assertion vérifiant `pigeon-13` → `"menu-page-nose"`, `pigeon-14` → `"menu-page-sit"` et `simple-actor-7184` → vide.

## Suite (`C118b`)

- Désassembler et porter les 6 handlers `orbisanim` (`0x00D3B900`, `0x00D3D9B0`, `0x00D3DCE0`, `0x00D3DF20`, `0x00D3C540`, `0x00D3C6D0`) dans `u2_native_ReadAnimPreviewMulti` pour décoder la frame `f` des clips multi-frames (`anim-menu.pak` 816 frames, `temple-cloth-banner-single.pak` 201 frames), puis basculer `temple_preview.h` sur `u2_native_LoadLevelActorsPreview` pour afficher les 2 pigeons sur la statue et animer les bannières.
