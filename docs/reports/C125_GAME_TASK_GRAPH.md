# C125 — Extraction data-driven complète de `GameTaskGraph` (Palier 1)

## Objectif & hypothèse
Extraire 100 % data-driven (zéro nom de niveau hardcodé) le graphe complet des tasks du jeu depuis le fichier PS4 original `/app0/u2data/build/main/dc1/ps4/tasks.bin` (export DC00 `0x6e51b48f` + table des movies `0xd6ecfddc`), afin d'identifier l'ordre exact de progression du jeu (dont `pre-game`, `main-menu`, les 26 chapitres, les cinématiques et les bonus) ainsi que les métadonnées associées (`world`, `script ss-*.bin`, `zone`/PAK, `spawn`, `restore_task_key`, `flags`).

## Preuves binaires (`dc1/ps4/tasks.bin`, 385 690 octets)
- **Export `0x6e51b48f` (`GameTaskGraph`)** :
  - `+0x00` : map des **24 roots** (`{ count, ptr_to_pairs(root_id, root_ptr) }`).
  - `+0x08` : table des **26 arêtes inter-root** (`src_root_id -> dst_root_id`) reliant `START (0x9cab8bc3)` → `pre-game` → `main-menu` → `online` → `train-wreck-first` → `museum` → `dig` → `warzone` → `temple` → `war-escape` → `train` → `train-wreck` → `village-pre` → `ice-cave` → `village-war` → `convoy` → `gompa` → `gompa-tunnel` → `shambhala` → `end-game` → `divider-task` → `0x0e54a145` → `dummy-task` → `bonus-movies` → `empty-level` → `play-testing` → `END (0xb02f292d)`.
  - **Layout `Root` (`>= 0x48` octets)** :
    - `+0x00/+0x08` : `name` / `id`
    - `+0x10/+0x18` : `world_name` / `world_id` (ex. `"world-museum"`)
    - `+0x20/+0x28` : `script_name` / `script_id` (ex. `"ss-museum"`)
    - `+0x30` : map des subnodes ; `+0x38` : arêtes locales.
  - **Layout `Subnode` (`>= 0x60` octets)** :
    - `+0x00/+0x08` : `name` / `id`
    - `+0x10/+0x18` : `title_string_name` / `title_string_id` (`"U2_TASK_TITLE_1"`..`"U2_TASK_TITLE_26"`, `"none"`)
    - `+0x20/+0x28` : `level_name` (zone/PAK) / `level_id`
    - `+0x30` : `restore_task_key` (clé de checkpoint / sauvegarde)
    - `+0x38` : ptr → `initial_state` (`u32`)
    - `+0x40` : ptr paramètres de timing (optionnel)
    - `+0x48` : `flags` (`0x40` = début de chapitre, `0x800` = `main-menu/menu`)
    - `+0x50` : ptr → spawn (`+0x00` `spawn_name`, `+0x08` `spawn_id`, ex. `"continue-player-start-1"`)
    - `+0x58` : ptr paramètres auxiliaires (optionnel)
- **Découvertes clés sur le démarrage** :
  - `pre-game` (`0x206c5c0d`) : `START -> introduction -> END`
  - `main-menu` (`0xf26a97ed`) : `START -> ndi -> menu -> END` (`ndi` = intro Naughty Dog, `menu` = `level_name="menu"`, `flags=0x800`)
  - **26 chapitres** (`flags & 0x40`) dans l'ordre exact (`Ch.01` `train-wreck-first/movie-intro-cliffhanger` → `Ch.26` `shambhala/movie-sha-elena-chloe-escape`).
- **Export `0xd6ecfddc` (`movies`)** :
  - **43 cinématiques** (`name`, `restore_task_key`), chacune résolvant exactement vers un subnode du graphe.

## Implémentation
- [src/u2_engine/ndlib/script/dc_task_graph.h](../../src/u2_engine/ndlib/script/dc_task_graph.h)
- [src/u2_engine/ndlib/script/dc_task_graph.cpp](../../src/u2_engine/ndlib/script/dc_task_graph.cpp)
  - `u2_native_ParseTaskGraph` / `u2_native_LoadTaskGraph` (validation stricte du bitmask de fixups DC00, garde anti-cycle, préservation de `*out` en cas d'échec).
  - Helpers de requête : `u2_native_FindTaskRootById`, `u2_native_FindTaskRootByName`, `u2_native_FindTaskSubnodeById`, `u2_native_FindTaskSubnodeByName`, `u2_native_FindTaskByRestoreKey`, `u2_native_NextTaskRootIds`, `u2_native_NextTaskSubnodeIds`, `u2_native_PrevTaskSubnodeIds`.
- [src/u2_engine/u2_engine_tests.cpp](../../src/u2_engine/u2_engine_tests.cpp) : 5 assertions fonctionnelles C125 (rejet d'entrées invalides/NULL/manquantes, 24 roots ordonnés, `pre-game/introduction` + `main-menu/ndi->menu` + `museum` + `bonus-movies`, 26 chapitres avec zone/spawn, 43 movies résolus par `restore_task_key`).

## Validation
- `git diff --check` : OK.
- `.\scratch\build_msys2.ps1 -Target Native -Deploy` (`-Wall -Wextra -Werror`) : OK.
- `.\scratch\run_native_test.ps1` (`out/test-runs/native-wvuoun8x/runtime.log`) : **`1246/1246 PASS`**, sortie 0.

## Limites & prochaine étape
- Les sous-structures `node+0x40` (timing) et `node+0x58` (paramètres auxiliaires) ainsi que les exports `0x1020810b` (14 worlds), `0x87b03989` et `0xcf3d3c5b` ne sont pas encore décodés en détail (inutiles tant que le Palier 2/3 ne les consomme pas).
- **Prochaine étape (Palier 2 — `C126`)** : brancher `U2NativeTaskGraph` au démarrage du port natif (`pre-game` → `main-menu/ndi` → `main-menu/menu`), ajouter la séquence d'intro (logos/vidéos `IntroState`) et l'écran de chargement (`bin.psarc` `boot1/coin.dds`).
