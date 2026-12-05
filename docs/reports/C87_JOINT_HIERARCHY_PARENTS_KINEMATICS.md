# C87 — JOINT_HIERARCHY Parent-Index Decoder & World-Bind Kinematics

## Objectif
Décoder les indices parents dans les blobs `JOINT_HIERARCHY` (`0x41480106`) via les commandes à `blob + 0x40` (opcode `0x0328`) et calculer les matrices world bind 4x4 row-major pour les joints animés (`u2_native_ComputeJointWorldBindMatrices`), en vérifiant l'identité `M_world_bind * M_inv_bind == I`.

## Preuves & Format binaire (`0x41480106`)
- `blob + 0x40` (`u32 cmd_table_off`) : table de descripteurs de sets de commandes de 8 octets (`u16 flags`, `u16 byte_size`, `u32 offset`), terminée dès `byte_size == 0` ou hors bornes.
- Dans `[offset, offset + byte_size)`, chaque commande commence par `u16 opcode` où l'octet haut (`opcode >> 8`, 3 ou 4) donne le nombre d'opérandes `u16` suivant l'opcode (taille totale `(operands + 1) * 2`, soit 8 ou 10 octets : `0329`, `042f`, `032c`, `032d`, `0427`, `0328`).
- Pour `opcode == 0x0328` :
  - `u16 num_4rec_blocks` (`at + 2`) -> `records = num_4rec_blocks * 4` enregistrements de 4 octets.
  - `u16 rel_off` (`at + 6`) -> début des enregistrements à `offset + rel_off`.
  - Chaque enregistrement `(u16 raw_child, u16 raw_parent)` encode :
    - `child = int32_t(raw_child >> 4) - 1`
    - `parent = int32_t(raw_parent >> 4) - 1` (`-1` pour la racine).

## Implémentation
- [`src/u2_engine/ndlib/render/ngen/geometry_preview.h`](../src/u2_engine/ndlib/render/ngen/geometry_preview.h) :
  - Ajout de `int32_t parent_index{-1};` dans `U2NativeJointPreview`.
  - Déclaration de `u2_native_ComputeJointWorldBindMatrices(const U2NativeJointHierarchyPreview &jh, std::vector<std::array<float, 16>> *out_world)`.
- [`src/u2_engine/ndlib/render/ngen/geometry_preview.cpp`](../src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) :
  - Décodage borné de la table `cmd_table_off` et des opcodes `0x0328` dans `u2_native_ReadJointHierarchyPreviewMulti`.
  - Composition `T * R(quat xyzw) * S` row-major et propagation `world[i] = (parent >= 0 ? world[parent] : I) * local[i]` pour `0 .. num_animated_joints - 1`, avec rejet des valeurs non finies, parents invalides/cycliques/avant (`parent >= i`), et préservation de `*out_world` en cas d'échec.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) :
  - Vérification des 22 `parent_index` exacts sur `yak.pak` et `M_world * M_inv_bind == I` (`< 1e-4f`) sur les 22 joints.
  - Vérification de la chaîne parent sur `proto.pak` (`root`, `lower_base`, ...) et `M_world * M_inv_bind == I` (`< 1e-4f`) sur les joints `0..200`.
  - Tests négatifs (pointeur nul, hiérarchie vide, cycle/parent avant, auto-parent, parent négatif invalide/hors bornes, composante non finie, joints manquants) préservant `*out_world`.

## Validation
- `git diff --check` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK (`ninja: no work to do` / build C87 validé).
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` : OK (code de sortie `0`, fermeture propre).
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest` `887` OK, `EngineTest` `831` détours DC + `950/950` assertions fonctionnelles OK, `STOPPED_AFTER_TIMEOUT`, aucun crash ni faute guest.

## Limites
- Dans `proto.pak`, les joints animés `201..203` et les joints `204..229` (blocs SRT big-endian sans enregistrement `0x0328`) restent hors vérification d'identité `M_world * M_inv_bind == I` ; la suite logique (skinning GPU/CPU complet sur personnages) devra traiter l'application de la pose animée et la liaison avec les palettes d'indices de skinning.
