# C71 — Dépendances `tasks.bin` pour `task-subnode-active?` (`museum`)

## Hypothèse
Le prédicat `0x13e68c9f` (`task-subnode-active?`, `0xA5D6E0` dans `out/big2/eboot.elf`) et le prédicat `0x4d2bf414` (sous-tâche inactive et non terminée, descripteur C67 `0x32058`) peuvent être évalués pour les états `0` et `1` en lisant les arêtes de prérequis sous la racine `museum` (`0x6577a65a`) dans `dc1/ps4/tasks.bin` et en suivant l'état des sous-nœuds prérequis dans la scène native.

## Preuves ELF et `tasks.bin`
- Désassemblage de `0xA5D6E0` (`out/big2/eboot.elf`) :
  - Lit le mot d'état `ecx = *(uint32_t *)*(rdi + 0x38)`.
  - `ecx == 3` (`0xa5d705`) -> retourne `0` (inactif).
  - `ecx == 2` (`0xa5d713`) -> retourne `1` (actif).
  - `ecx == 0` ou `1` : initialise `active = 1`, lit la racine `r12 = *(rdi + 0x88)` puis la table d'arêtes `r15 = *(r12 + 0x38)` (`{ uint32_t count; uint64_t edges_ptr; }`, entrées `{ uint32_t src_id, uint32_t dst_id }` de 8 octets).
  - Pour chaque arête avec `dst_id == *(rdi + 0x08)` (`subnode_id`) :
    - Si `src_id == 0x9cab8bc3` ou `0xb02f292d` : appelle `0xa5e5f0` (groupe spécial).
    - Sinon : recherche `src_id` dans `*(r12 + 0x30)` (table triée des sous-nœuds) et vérifie `*(uint32_t *)*(subnode + 0x38) == 3` ; si un prérequis vaut `!= 3`, retourne `0`.
- Inspection de `dc1/ps4/tasks.bin` :
  - Racine `museum` (`0x6577a65a`, offset `0x1320`) : 34 sous-nœuds, 36 arêtes.
  - Le sous-nœud `museum-courtyard-1-lower-balcony` (`0xba5c7494`) possède exactement 1 prérequis direct : `0x85c8ddc7` (état initial sérialisé `0`), sans groupe spécial `0x9cab8bc3` / `0xb02f292d`.

## Implémentation
- `src/u2_engine/ndlib/script/dc_script_loader.h` / `.cpp` :
  - Ajout de `U2NativeDcTaskPrerequisite` et extension de `U2NativeDcTaskSubnode` (`prerequisites`, `has_unsupported_group_prerequisite`) et `U2NativeDcMuseumTaskScene` (`prerequisite_states`).
  - `u2_native_ParseDcTaskSubnode` valide et lit la table d'arêtes `root + 0x38` (relocalisation, alignement 4 octets pour le tableau d'arêtes, bornes strictes, préservation de `*out` en cas d'échec), résout les états initiaux des prérequis et marque `0x9cab8bc3` / `0xb02f292d` comme non supportés.
  - `u2_native_EvaluateDcMuseumTaskPredicate` implémente fidèlement `0xA5D6E0` pour `0x13e68c9f` et `!active && state != 3` pour `0x4d2bf414` (retourne `std::nullopt` si groupe non supporté ou prérequis absent/invalide).

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
- `scratch/run_native_test.ps1 6` : code de sortie `0`, `EngineTest` `915/915` assertions passées (inclut `tasks.bin` réel, fixture synthétique d'arêtes/relocations/groupes, `progression_state == 1` avec `0x85c8ddc7` à `0` -> `0x32058` -> `waiting` et à `3` -> `0x32078` -> `waiting`, cas d'erreur).
- `scratch/run_test.ps1 18` : `SelfTest` `886`, `EngineTest` `895/895`, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Les groupes spéciaux `0x9cab8bc3` / `0xb02f292d` (`0xa5e5f0`) restent explicitement rejetés (`std::nullopt`).
- La porte initiale niveau/joueur/Flynn avant `0x3ed2be7a` et les mutations de `tasks.bin` hors scène restent hors périmètre.
