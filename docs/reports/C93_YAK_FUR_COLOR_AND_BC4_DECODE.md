# C93 — Décodage BC4 résident & liaison `g_tNdFetchFurColorMap` (`yak.pak`)

## Objectif
Débloquer le décodage des textures BC4 résidentes (`format == 80`, `flags == 0x01000000`, `layout_tag == 2`, `<= 64×64`) dans `u2_native_ReadTextureTablePreview` et lier le paramètre `g_tNdFetchFurColorMap` (et `g_tColorMap0`) dans `TemplePreview::load` afin de texturer intégralement `yak.Prototype0.Submesh1` (corps/tête/pattes).

## Implémentation
- [`src/u2_engine/ndlib/render/ngen/texture_preview.cpp`](../src/u2_engine/ndlib/render/ngen/texture_preview.cpp) : ajout de `bc4` (`format == 80`) dans `u2_native_ReadTextureTablePreview`, décodant les 8 textures `furriness0..7.tga` de `yak.pak` (`19/19` décodées, `0` `compressed-only`).
- [`src/u2_standalone/temple_preview.h`](../src/u2_standalone/temple_preview.h) : repli vers `g_tNdFetchFurColorMap` / `g_tColorMap0` lorsque `g_tColorMap` est absent.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : vérification que `yak.pak` décode toutes ses 19 textures et lie `g_tNdFetchFurColorMap` sur `Submesh1`.

## Preuve visuelle
- Capture réelle Vulkan (`1920×1080`) : [`docs/preuves_avancement/2026-11-20/c93-yak-textured.png`](preuves_avancement/2026-11-20/c93-yak-textured.png) (intégrée dans [`docs/preuves_avancement/2026-11-20/preuves_avancement.html`](preuves_avancement/2026-11-20/preuves_avancement.html)).
- Observation : `4/4` sous-maillages texturés ; le corps et la tête du yak affichent désormais la texture réelle (visage clair, pelage sombre) au lieu du bleu uni de C91.

## Validation
- `git diff --check` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
- `BB_NATIVE_LEVEL=yak BB_NATIVE_STATIC_CAMERA=1 BB_NATIVE_CAPTURE=scratch/c93-yak-textured.bmp scratch/run_native_test.ps1 4` : exit `0`, `1003/1003` assertions, `4/4` textured meshes.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` (menu-temple) : exit `0`.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest` `887` OK, `EngineTest` `831` détours DC + `983/983` assertions OK, `STOPPED_AFTER_TIMEOUT`.
