# C91 — Rendu natif Vulkan du personnage skinné `yak.pak` (`ANIM 'idle'`)

## Objectif
Brancher l'évaluation de pose animée et le skinning LBS (`u2_native_EvaluateAnimPoseWorld` + `u2_native_ComputeSkinMatrices` + `u2_native_SkinPositionsLBS`) dans le viewer natif Vulkan (`TemplePreview::load`) afin d'afficher le personnage `yak.pak` en pose `idle` avec ses textures décodées, sans altérer le rendu par défaut de `menu-temple`.

## Implémentation
- [`src/u2_standalone/temple_preview.h`](../src/u2_standalone/temple_preview.h) :
  - Lors du chargement d'un package non-`menu-temple`, si `JOINT_HIERARCHY` et `ANIM` `"idle"` sont présents, évaluation des matrices de skinning et mise à jour des positions des sous-maillages avant le calcul de boîte englobante et l'upload Vulkan.
  - Ajustement de la distance de caméra de repli (`cam_radius = max(1.2f, raw_radius)`) pour cadrer les personnages (~1–3 m) lorsque aucune caméra de départ n'est présente dans le pak.

## Preuve visuelle
- Capture réelle du framebuffer Vulkan (`1920×1080`) : [`docs/preuves_avancement/2026-11-20/c91-yak-idle.png`](preuves_avancement/2026-11-20/c91-yak-idle.png) (intégrée dans [`docs/preuves_avancement/2026-11-20/preuves_avancement.html`](preuves_avancement/2026-11-20/preuves_avancement.html)).
- Observation : 4/4 sous-maillages skinnés en pose `idle` (`ANIM 'idle'`), 3/4 texturés en Vulkan (fourrure `fur.fx`, cornes, sabots, yeux, museau) ; le sous-maillage du corps (`yak.Prototype0.Submesh1`) reste uni bleu clair car sa texture référencée fait partie des 8 textures `compressed-only` / dictionnaire non monté dans ce pak autonome.

## Validation
- `git diff --check` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
- `BB_NATIVE_LEVEL=yak BB_NATIVE_STATIC_CAMERA=1 BB_NATIVE_CAPTURE=scratch/c91-yak-idle.bmp scratch/run_native_test.ps1 4` : exit `0`, capture sauvegardée et inspectée.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` (mode par défaut `menu-temple`) : exit `0`, fermeture propre.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest` `887` OK, `EngineTest` `831` détours DC + `1002/1002` assertions OK, `STOPPED_AFTER_TIMEOUT`.
