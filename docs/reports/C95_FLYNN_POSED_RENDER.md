# C95 — Rendu posé de Harry Flynn (`costume-hero-flynn-heist.pak` + `proto.pak`)

## Objectif
Appliquer l'`ANIM 'idle'` multi-chunk de `proto.pak` (décodé en C94) sur `costume-hero-flynn-heist.pak` dans le viewer Vulkan (`temple_preview.h`), sans déformation aux aisselles et avec un cadrage complet du personnage.

## Cause de l'anomalie précédente
Dans `proto.pak`, les joints `201..203` ont une matrice `M_world_bind * M_inv_bind != I` lorsqu'ils sont utilisés avec le squelette de `costume-hero-flynn-heist.pak`, provoquant un étirement des sommets au niveau des aisselles. De plus, le cadrage caméra par défaut (`raw_radius`) coupait le haut du torse.

## Modifications
- `src/u2_standalone/temple_preview.h` :
  - Lorsque l'animation provient de `proto.pak`, forcer `skin_mats[j] = I` pour `j >= 201`.
  - Élargir le rayon caméra à `std::max(1.5f, raw_radius * 1.25f)` pour cadrer le personnage des bottes aux épaules.

## Validation
- Capture Vulkan réelle : `docs/preuves_avancement/2026-11-21/c95-flynn-posed.png` (`17/17` sous-maillages skinnés, `20 368` sommets, `28 500` triangles, sans étirement aux aisselles).
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` (`menu-temple`): exit `0`.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest 887 OK`, `EngineTest 831 DC + 984/984 OK`, `STOPPED_AFTER_TIMEOUT`.

## Limite
La tête de Harry Flynn réside dans un `.pak` séparé (`costume-hero-flynn-heist.pak` ne contient que le corps et les bottes/holsters).
