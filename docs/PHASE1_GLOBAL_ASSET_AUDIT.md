# Phase 1 — Audit Global des `.pak` et Parseur du Manifest (`pak22_ps4.txt`)

## 1. Parseur de Manifest & Résolution `.pak`
- **API ajoutée** ([package_manager.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.h), [package_manager.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp)) :
  - `U2NativePakManifest` / `U2NativePakManifestLevel`
  - `u2_native_ReadPakManifest(data, size, out)` & `u2_native_LoadPakManifest(out, "/app0/u2data/build/main/pak22_ps4.txt")`
  - `u2_native_ResolveManifestPackageName` & fallback `-ingame` → `-ingame10.pak` dans `resolve_package_file`.
- **Contenu réel de `pak22_ps4.txt`** (`11 165` lignes) :
  - `446` niveaux (`level-name` / `level-id`), `743` entrées `package`, `701` `cache`, `6 063` `actor`, `2 605` `package-ts`, `161` `sound-bank`.

## 2. Audit structurel sur les 2 065 `.pak` (`pak22/ps4` + `actor27/ps4`)
- **Couverture structurelle** : `2 065 / 2 065` `.pak` scannés (`1,61 Gio` de VRAM cumulée).
- **Nombre de pages** : `2..43` pages (`pak22/ps4` : `515` à 2 pages, `41` à 3 pages, etc. ; `actor27/ps4` : `1 187` à 2 pages, `83` à 3 pages, etc. ; `0` paquet `> 64` pages).
- **Compression & taille** : **100 % des 6 287 pages** (`3 596` + `2 691`) ont `kind == 0` (non compressées), avec taille max `2 097 125` octets (`< 2 Mio`, `0` page `> 4 Mio`).
- **Conséquence clé** : le chargeur `u2_cpp_PackageMgr_RequestPackage` (2..64 pages, `kind == 0`, `<= 4 Mio`) est structurellement compatible avec **100 %** des `.pak` `pak22/ps4` et `actor27/ps4`. Seule la table globale en mémoire `s_requests` est bornée à `64` slots simultanés pour le runtime.

## 3. Types de ressources `login` recensés (sur 2 065 `.pak`)
- `ANIM` (`7 079`), `LEVEL_PATS_1` (`1 662`), `FOREGROUND_SECTION_2` (`1 569`), `TAG_INT` (`1 473`), `EFFECT_TABLE` (`1 473`), `TEXTURE_TABLE` (`1 473`), `GEOMETRY_1` (`1 473`), `ARTGROUP_DATA` (`1 278`), `PACKAGE_ITEM_LOOKUP` (`1 278`), `NAV_MESH_1` (`1 146`), `TAG_VEC4` (`1 072`), `JOINT_HIERARCHY` (`978`), `LEVEL_INFO_1` (`729`), `COLLISION_DATA_FOREGROUND` (`660`), `TAG_FLOAT` (`452`), `LEVEL_OFFSET_1` (`401`), `DEBUG_INFO_1` (`391`), `FEATURE_DB_2` (`389`), `SPLINE_TABLE` (`389`), `COLLISION_DATA_HAVOK_BG` (`377`), `LIGHT_TABLE_1` (`291`), `VIS_INFO_1` (`264`), `SPAWNER_GROUP` (`210`), `REGION_TREE` (`205`), `SOUND_BANK_TABLE` (`119`), `WATER_DATA` (`81`), `CAMERA_TABLE_1` (`57`), `COLLISION_HAVOK_JOINTED` (`3`).

## 4. Audit *stateless* C++ & Inventaire des 68 810 textures (`--audit-paks`)
- **Chargement *stateless*** (`u2_native_InspectPakStateless`) : **`2 065 / 2 065` `.pak` chargés et relocalisés (`failed = 0`)** sans consommer les 64 slots de `s_requests`.
- **Croisement manifest (`pak22_ps4.txt`) ↔ disque** :
  - `pak22/ps4` : `743` manifest (`on_disk = 651`, `manifest_only = 92`, `disk_only = 129`).
  - `actor27/ps4` : `1 133` manifest (`on_disk = 1 113`, `manifest_only = 20`, `disk_only = 172` dont `costume-hero-chloe`, `costume-hero-eddie`, etc.).
- **Formats exacts des `68 810` textures (`TEXTURE_TABLE`)** :
  - `format=71` (BC1 UNORM) : `28 989` (`tag=2`) + `894` (`tag=3`) = `29 883`
  - `format=72` (BC1 SRGB) : `19 405` (`tag=2`) + `207` (`tag=3`) + `665` (`layers=2`, `flags=0x060F0000`) = `20 277`
  - `format=83` (BC5 UNORM) : `16 777` (`tag=2`) + `146` (`tag=3`) = `16 923`
  - `format=80` (BC4 UNORM) : `912` (`tag=2, 0x01000000`) + `280` (`tag=3`) + `115` (`tag=2, 0x010F0000`) = `1 307`
  - `format=77` (BC3 UNORM) : `34` (`tag=2`) + `306` (`tag=3`) = `340`
  - `format=78` (BC3 SRGB) : `1` (`tag=2`) = `1`
  - `format=87` (BGRA8 UNORM) : `42` (`tag=2`) + `1` (`tag=3`) = `43`
  - `format=91` (BGRA8 SRGB) : `18` (`tag=2`) + `18` (`tag=3`) = `36`
  - **Aucun BC7 / BC6H** dans tout le jeu : ajouter **BC3 (`77/78`)**, `layout_tag=3`, `flags=0x010F0000` sur BC4 et `layers=2` couvre **100 %** des textures.

## 5. Validation
- `git diff --check` OK ; `scratch/build_msys2.ps1` OK ; `scratch/run_native_test.ps1 6` exit `0` (`1009/1009` assertions) ; `scratch/run_test.ps1 18` (`SelfTest 887 OK`, `EngineTest 831 DC + 989/989 OK`, `STOPPED_AFTER_TIMEOUT`).
- `./out/uncharted2-native.exe --audit-paks` : `loaded=2065 failed=0 total_textures=68810`.
