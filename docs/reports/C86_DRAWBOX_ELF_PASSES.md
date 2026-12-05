# Chantier C86 — Passes exactes `DrawBox` (`0x005B8710`) dans le menu natif

## Cible
Remplacer les passes simplifiées de `DrawBox` dans [title_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/title_preview.h) (tuilage sur tout l'intérieur du panneau + deux `SDL_RenderLine` de 1 px) par la géométrie exacte auditée dans `eboot.elf`.

## Preuves ELF (`0x005B8710..0x005BB7F8`)
- `0x005B8CD3` / `0x005B8DCE` : fondus verticaux externes de `24` unités en haut et `40` unités en bas.
- `0x005B9B03` / `0x005B9BF6` : gradients intérieurs chaud en haut `(1, 1, 204/255, 0.10 * a)` et cyan en bas `(0, 1, 1, 0.05 * a)` sur `min(100, box.h * 0.5)`.
- `0x005BB677` / `0x005BB7F3` : deux bandes `menu-edge` de `10` unités de hauteur (`box.y - 5*sy` et `box.y + box.h - 5*sy`), UVs `(0,0)..(2.1875,1)` en haut et `(0.5,1)..(2.6875,0)` retournés verticalement avec facteur RGB `0.85` en bas.
- `0x0057A7D0` : le contrôle de base ne dessine aucun bandeau de sélection, uniquement l'interpolation de style texte (alpha/couleur/ombre).

## Implémentation
- [title_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/title_preview.h) : remplacement complet du bloc `DrawBox` par les fondus 24/40, les teintes chaud/cyan intérieures et les deux bandes `edge_strip` fractionnées aux frontières de wrap UV, sans aucune `SDL_RenderLine`.

## Validation & Preuves visuelles
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : build `bb-probe.exe` et `uncharted2-native.exe` OK (`-Wall -Wextra -Werror`).
- `scratch/run_native_test.ps1 6` (`BB_NATIVE_CAPTURE_PAGE=PROFILE`, `BB_NATIVE_CAPTURE=scratch/c86-menu-drawbox.bmp`) : exit `0`, capture inspectée (`c86-menu-drawbox.png`).
- `scratch/run_test.ps1 18` : `SelfTest 887`, `EngineTest 831` DC detours + `939/939` assertions C++23, `STOPPED_AFTER_TIMEOUT`.
- Preuves : [preuves_avancement.html](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/preuves_avancement.html#c86-menu-drawbox), [c86-menu-drawbox.png](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/c86-menu-drawbox.png), [provenance.json](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/provenance.json).

## Limites
- Les listes dynamiques et hit-boxes souris exactes hors `PAGE_PROFILE` restent à porter.
