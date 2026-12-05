# C79 — Décodage du flux d'indices de skinning (`0x2204000C`) dans `GEOMETRY_1`

## Objectif
Décoder les indices de skinning par sommet (`0x2204000C`, 4 octets/sommet) des meshes de personnages (`costume-hero-flynn-heist.pak`, `costume-hero-heist.pak`) et documenter la table `FOREGROUND_SECTION_2` (`0x40` = 64 os/hashes).

## Changements
- `src/u2_engine/ndlib/render/ngen/geometry_preview.h` / `.cpp` :
  - Ajout de `skin_indices` (`std::vector<std::array<uint8_t, 4>>`) à `U2NativeMeshPreview`.
  - `u2_native_ReadGeometryPreviewMulti` valide et lit l'attribut optionnel `definitions[a*4] == 12` (`0x2204000C`, `stride == 4`, `vertices * 4` octets) dans `mesh.skin_indices`.
- `src/u2_engine/u2_engine_tests.cpp` :
  - Vérification de `flynn_meshes[0].skin_indices.size() == flynn_meshes[0].positions.size()` et des premiers indices `{74, 53, 63, 55}` sur `costume-hero-flynn-heist.pak`.

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
- `scratch/run_native_test.ps1 6` : sortie `0`, `EngineTest` `924/924` assertions passées.
- `scratch/run_test.ps1 18` : `SelfTest` `886`, `EngineTest` `904/904`, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Les poids de skinning, la hiérarchie de squelette (`FOREGROUND_SECTION_2`) et les pistes d'animation (`anim-*.pak`) ne sont pas encore évalués sur GPU.
