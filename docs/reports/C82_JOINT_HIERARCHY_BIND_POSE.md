# Chantier C82 — Décodage natif `JOINT_HIERARCHY` (noms, hashes, bind-poses locaux et matrices inverse bind-pose)

## Cible
Décoder le bloc `JOINT_HIERARCHY` présent dans `actor27/ps4/*.pak` (`proto.pak`, `yak.pak`, `chloe-base.pak`, etc.) afin d'exposer les noms et hashes d'articulations, leurs transformations locales de bind-pose (`scale`, `rotation`, `translation`) et leurs matrices inverse bind-pose (`3x4` float) côté moteur natif sans exécution de code PS4.

## Hypothèse
Dans un paquet relogé par `PackageMgr` (`RelocatePages`), la ressource de login `JOINT_HIERARCHY` contient :
- `+0x08` : offset non relogé vers `"JOINT_HIERARCHY\0"` dans la page courante ;
- `+0x14` : `uint32_t magic` (`0x12345`) ;
- `+0x24` : `uint32_t joint_count` (`1..512`) ;
- `+0x28` : pointeur relogé vers le blob `JointHierarchy` (`magic == 0x41480106`, `hierarchy_hash` à `+0x04`, `blob_bytes` à `+0x08`, `num_total` / `num_animated` à `+0x0C`/`+0x0E`, `local_bind_offset` à `+0x28`, `inv_bind_offset` à `+0x30`, chacun de taille `joint_count * 48` octets) ;
- `+0x38` : pointeur relogé vers une table de `joint_count` descripteurs de `16` octets (`uint32_t hash` à `+0x00`, `uint64_t name_ptr` à `+0x08`).

Sur les joints non animés / helpers (`i >= num_animated`), la pose locale peut contenir des flottants non finis dans les voies de remplissage ; les matrices inverse bind-pose restent finies pour tous les joints.

## Implémentation
1. [geometry_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/geometry_preview.h) / [geometry_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) :
   - Ajout de `U2NativeJointPreview`, `U2NativeJointHierarchyPreview` et `u2_native_ReadJointHierarchyPreviewMulti(...)`.
   - Validation complète du type, des magics (`0x12345` et `0x41480106`), des bornes du blob et des tables, des noms terminés par `\0`, et des flottants finis (`inv_bind_rows` pour tous les joints, `local_*` sur `i < num_animated` hors padding `.w`), avec préservation de `*out` en cas d'échec.
2. [package_manager.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.h) / [package_manager.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp) :
   - Décodage automatique de `JOINT_HIERARCHY` lors du login et exposition thread-safe via `u2_cpp_PackageMgr_GetNativeJointHierarchyPreview(const char *package, U2NativeJointHierarchyPreview *out)`.
3. [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) :
   - Tests négatifs (`nullptr`, tampon invalide, paquet inexistant, préservation de `*out`).
   - Validation sur `actor27/ps4/proto.pak` (`hierarchy_hash == 0xef94465du` correspondant au poids fort de `FOREGROUND_SECTION_2.section_hash`, `230` joints, `204` animés, `joints[0] == "root"` / `0x19d64d2au`, `joints[1] == "lower_base"` / `0x6264bf2cu`, `local_translation[1] ~= 1.0671`, `inv_bind_rows[2][3] ~= -1.0671`).
   - Validation sur `actor27/ps4/yak.pak` (`hierarchy_hash == 0xfb76752bu`, `22` joints, `joints[0] == "root"`).

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : build `bb-probe` et `uncharted2-native` OK (`-Wall -Wextra -Werror`).
- `scratch/run_test.ps1 18` : `SelfTest 886`, `EngineTest 831` DC detours + `909/909` assertions C++23, `STOPPED_AFTER_TIMEOUT`.
- `scratch/run_native_test.ps1 6` : exit 0 (aucun crash ni régression visuelle).

## Limites et suite
- C82 expose les bind-poses locaux et les matrices inverse bind-pose `3x4` pour chaque articulation ; la lecture des indices parents (`pSegments` / hiérarchie de segments dans le blob `0x41480106`) et l'application du skinning/placement des personnages dans le viewer Vulkan restent à faire dans un chantier ultérieur.
