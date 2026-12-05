# C94 — Décodeur `ANIM` (`0x41430104`) multi-chunks statiques (`proto.pak`)

## Objectif
Prendre en charge les descripteurs de chunks 16 octets (`chunk_count` à `+0x0C`, table à `+0x30 + c * 16`) dans `u2_native_ReadAnimPreviewMulti` afin de décoder les clips statiques multi-chunks à 1 frame de `proto.pak` (ex. 2 chunks `0x0316`+`0x0318` pour `0x56db0`) et d'évaluer la pose mondiale des 204 joints animés.

## Preuves
- Dans `proto.pak`, les 280 clips `frame_count == 1` utilisent `chunk_count == 2` (`+0x30` et `+0x40` sont des descripteurs de chunks 16 octets `[hdr_off, data_off/num_joints, end_off, flags]`, chacun contenant uniquement `0x0316` et `0x0318`).
- En bouclant sur `0 .. chunk_count - 1` et en fusionnant par `joint_index < 512`, `proto.pak` décode ses clips statiques et évalue `u2_native_EvaluateAnimPoseWorld` sur les 204 joints animés.

## Implémentation
- [`src/u2_engine/ndlib/render/ngen/geometry_preview.cpp`](../src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) : boucle multi-chunks (`chunk_count <= 4`) dans `u2_native_ReadAnimPreviewMulti`, rejetant tout opcode non statique.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : assertion `C94 proto 2-chunk static ANIM decodes and evaluates 204-joint world pose`.

## Validation
- `git diff --check` & `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` : exit `0`, `1004/1004` assertions OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest` `887` OK, `EngineTest` `831` détours DC + `984/984` assertions OK, `STOPPED_AFTER_TIMEOUT`.
