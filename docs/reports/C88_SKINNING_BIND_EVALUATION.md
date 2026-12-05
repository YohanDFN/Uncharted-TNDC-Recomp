# C88 — Skinning Block Decoder (`MeshDesc + 0x60`) & CPU LBS Evaluation

## Objectif
Décoder le bloc d'influences de skinning (`MeshDesc + 0x60`) sur les maillages sans attribut stream `0x0C` (ex. `yak.pak`), calculer les matrices de skinning `M_skin[j] = M_world[j] * M_inv_bind[j]`, et évaluer le skinning linéaire (LBS) sur CPU en vérifiant l'invariance exacte en bind pose (`v_skinned == v_bind`).

## Preuves & Format binaire
- Sur `yak.pak` (`GEOMETRY_1`, 4 sous-maillages, 2 930 sommets), aucun attribut stream `0x0C` / `0x0D` n'est présent ; `MeshDesc + 0x60` pointe vers un bloc de `0x28` octets :
  - `+0x04 u32 total_influences`
  - `+0x08 u64 ptr -> u16 influence_count[vertex_count]` (1..4 influences par sommet)
  - `+0x10 u64 ptr -> u16 influence_offset[vertex_count]` (somme préfixe)
  - `+0x18 u64 ptr -> u16 joint_index[total_influences]` (`0..19` sur `yak.pak`, dans les 22 joints de `JOINT_HIERARCHY`)
  - `+0x20 u64 ptr -> float weight[total_influences]` (écart maximal `|somme - 1| = 1.035e-6` sur les 2 930 sommets)
- Sur `costume-hero-flynn-heist.pak`, l'attribut stream `0x0C` fournit déjà `skin_indices` (`{74, 53, 63, 55}` sur le sommet 0) tandis que `MeshDesc + 0x60` contient les indices non remappés : le lecteur `MeshDesc + 0x60` ne s'applique que lorsque `mesh.skin_indices.empty()`.

## Implémentation
- [`src/u2_engine/ndlib/render/ngen/geometry_preview.h`](../src/u2_engine/ndlib/render/ngen/geometry_preview.h) :
  - Ajout de `std::vector<std::array<float, 4>> skin_weights;` dans `U2NativeMeshPreview`.
  - Déclaration de `u2_native_ComputeSkinMatrices` et `u2_native_SkinPositionsLBS`.
- [`src/u2_engine/ndlib/render/ngen/geometry_preview.cpp`](../src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) :
  - Décodage borné et aligné de `MeshDesc + 0x60` dans `u2_native_ReadGeometryPreviewMulti` (quand `mesh.skin_indices.empty()`).
  - Implémentation de `u2_native_ComputeSkinMatrices` et `u2_native_SkinPositionsLBS` avec validation des bornes, finitude des flottants et préservation des sorties en cas d'échec.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) :
  - Assertions sur `yak.pak` (4 sous-maillages, 2 930 sommets, poids normalisés à `1e-4f`, `M_skin[j] == I` sur 22 joints, `v_skinned == v_bind < 1e-4f`).
  - Tests négatifs (`nullptr`, tailles invalides, indices hors bornes, valeurs non finies) et vérification de préservation de `*out_*`.

## Validation
- `git diff --check` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` : code de sortie `0`, fermeture propre.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest` `887` OK, `EngineTest` `831` détours DC + `979/979` assertions fonctionnelles OK, `STOPPED_AFTER_TIMEOUT`, aucun crash ni faute guest.

## Limites
- Les clips `ANIM` (`0x41430104`, présents dans `yak.pak` et `proto.pak`) ne sont pas encore décodés pour piloter des poses animées hors bind pose.
- `FOREGROUND_SECTION_2` sur `yak.pak` lit encore `+0x10` (= 43) comme `count * u64` alors que `0x50600..0x50657` contient `22 * u32` (non bloquant ici, à traiter lors du branchement des palettes de remapping).
