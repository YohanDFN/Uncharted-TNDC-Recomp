# C72 — Traversée inter-racines `tasks.bin` (`0xA5E5F0`)

## Hypothèse
Dans `task-subnode-active?` (`0xA5D6E0` dans `out/big2/eboot.elf`), lorsqu'une arête de prérequis porte `src_id == 0x9cab8bc3` ou `0xb02f292d`, le moteur appelle `0xA5E5F0` pour parcourir le graphe parent des racines (`*(root + 0x40)`) et vérifier l'état `== 3` des sous-nœuds de sortie (`dst_id == 0xb02f292d`) des racines prérequises.

## Preuves ELF
- Désassemblage de `0xA5D76D..0xA5D790` (`out/big2/eboot.elf`) :
  - Passe `edi = *(r12 + 0x08)` (`root_id`), `rsi = *(r12 + 0x40)` (`parent_graph`), `rdx = { fn = 0xA5F780, ctx = &active, reverse = 1 }`, `ecx = 1` à `0xA5E5F0`.
- Désassemblage de `0xA5E5F0..0xA5E822` et `0xA5F780` :
  - Parcourt les arêtes de `*(parent_graph + 8)` où `dst_id == cur_root_id`, résout `src_root` dans `*(parent_graph)`, puis parcourt `*(src_root + 0x38)` pour `edge.dst_id == 0xb02f292d`.
  - Si `edge.src_id` vaut `0x9cab8bc3` ou `0xb02f292d`, poursuit récursivement sur `src_root` ; sinon appelle `0xA5F780` qui exige `*(subnode + 0x38) == 3`.

## Implémentation
- `src/u2_engine/ndlib/script/dc_script_loader.h` / `.cpp` :
  - Suppression de la limite `has_unsupported_group_prerequisite`.
  - `u2_native_ParseDcTaskSubnode` implémente la traversée inter-racines bornée via `root + 0x40` (`parent_graph` -> `roots_map` + `root_edges`) avec protection contre les cycles (`visited_roots`), vérification stricte des bits de relocalisation et bornes, et préservation de `*out` en cas d'échec.

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
- `scratch/run_native_test.ps1 6` : sortie `0`, `EngineTest` `915/915` assertions passées (inclut rejet propre sans `root + 0x40`, fixture synthétique inter-racines `0x9cab8bc3` / `0xb02f292d`, et protection contre les cycles).
- `scratch/run_test.ps1 18` : `SelfTest` `886`, `EngineTest` `895/895`, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Le sens direct (`reverse = 0`, activation montante hors `task-subnode-active?`) n'est pas câblé.
- La porte initiale niveau/joueur/Flynn avant `0x3ed2be7a` dans `museum` reste hors périmètre.
