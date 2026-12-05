# C90 — Unified Skinning (`global_skin_indices` + `skin_weights`) on `costume-hero-flynn-heist.pak`

## Objectif
Séparer les indices de joints globaux (`MeshDesc + 0x60`) des indices stream GPU `0x0C` (`skin_indices`) afin de décoder les poids et indices de skinning sur les 17 sous-maillages de `costume-hero-flynn-heist.pak` (20 368 sommets) sans casser les tests existants.

## Preuves
- Sur `costume-hero-flynn-heist.pak` (`actor27/ps4`), l'attribut stream `0x0C` encode les indices locaux de palette shader (ex. `{74, 53, 63, 55}`), alors que `MeshDesc + 0x60` encode directement les indices de `JOINT_HIERARCHY` (`[2, 225]`) et les poids normalisés (`max |sum - 1| = 1.04e-6` sur 20 368 sommets).
- Sur `yak.pak`, l'attribut `0x0C` est absent et `MeshDesc + 0x60` remplit à la fois `global_skin_indices` et `skin_indices`.

## Implémentation
- [`src/u2_engine/ndlib/render/ngen/geometry_preview.h`](../src/u2_engine/ndlib/render/ngen/geometry_preview.h) : ajout de `global_skin_indices` dans `U2NativeMeshPreview`.
- [`src/u2_engine/ndlib/render/ngen/geometry_preview.cpp`](../src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) : `MeshDesc + 0x60` remplit `global_skin_indices` + `skin_weights` (et `skin_indices` uniquement si vide) ; `u2_native_SkinPositionsLBS` privilégie `global_skin_indices` s'il est non vide.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : vérification des 17 maillages (20 368 sommets), normalisation des poids et invariance bind LBS (`< 1e-4f`) sur `costume-hero-flynn-heist.pak`.

## Validation
- `git diff --check` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` : exit `0`, fermeture propre.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest` `887` OK, `EngineTest` `831` détours DC + `982/982` assertions OK, `STOPPED_AFTER_TIMEOUT`.

## Limites
- Le rendu visuel temps réel du personnage skinné (`yak.pak` `idle` et `costume-hero-flynn-heist.pak`) dans le viewer natif Vulkan reste à brancher (prochains chantiers C91–C92).
