# Chantier C85 — Layout `PAGE_PROFILE` (après appui sur X) & pulsation `PAGE_ROOT_MAIN`

## Cible
Corriger les 4 écarts visuels observés en comparant l'écran après appui sur **X** (`PAGE_PROFILE`) et l'animation de `"Appuyer sur (X) pour commencer"` (`PAGE_ROOT_MAIN`) avec `eboot.elf`.

## Preuves ELF (`menudrawer.cpp` / `menuhost.cpp`)
- `0x005A2E93` : `0xf0(%r12) = 1` (`show_logo = true`) lorsque `content_h <= 240` et `!(flags & (0x2000 | 0x100000))` (le logo `UNCHARTED 2` reste affiché sur `PAGE_PROFILE` pendant que la liste s'affiche en moitié basse).
- `0x005A31FC–0x005A325A` (`0xe61b38..0xe61b40` = `-180`, `300`, `-60`) : le titre (`DÉMARRER`) est placé **à gauche** de `content_rect` (`content_x - 60 - min(title_w, 300)`), avec décalage de `content_x` si `title_w > content_x - 180`.
- `0x005A3287–0x005A32A1` (`-25`, `52`) & `0x005A50E0` : bandeau horizontal pleine largeur (`0..1280`) permettant d'afficher les prompts `(X) SÉLECTIONNER` et `(O) RETOUR` sous le bandeau.
- `0x005BE33C–0x005BE46D` (`0xe61e8c..0xe61eb0`) : pulsation périodique à 300 Hz / `20 units/s` (`fade-in 20`, `hold duration`, `fade-out 20` via `fmodf`).

## Implémentation (Codex + revue Antigravity)
1. [menu_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.h) / [menu_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.cpp) :
   - Persistance du logo sur `PAGE_PROFILE` (`show_logo`) tout en conservant `show_box = true`.
   - Titre latéral gauche (`title_rect.x = content_x - 60 - title_w`) sans chevauchement avec `content_rect`.
   - Bandeau pleine largeur `0..1280` pour `panel_rect` / `prompts_rect`.
   - Ajout de `u2_native_EvalMenuPulseAlpha` et du timer `m_pulse_time_sec` dans `U2NativeMenuStateMachine::tick`.
2. [title_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/title_preview.h) :
   - Alignement à droite du titre latéral dans `title_rect` et application de `root_pulse_alpha()` sur `PAGE_ROOT_MAIN`.
3. [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) :
   - Assertions C85 sur `PAGE_PROFILE` (`show_logo`, `show_box`, `title_rect` à gauche, `prompts_rect.w >= 400`) et sur toutes les phases de `u2_native_EvalMenuPulseAlpha`.

## Validation & Preuves visuelles
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : build `bb-probe.exe` et `uncharted2-native.exe` OK (`-Wall -Wextra -Werror`).
- `scratch/run_native_test.ps1 6` (`BB_NATIVE_CAPTURE_PAGE=PROFILE`, `BB_NATIVE_CAPTURE=scratch/c85-menu-after-x.bmp`) : exit `0`, capture inspectée (`c85-menu-after-x.png`).
- `scratch/run_test.ps1 18` : `SelfTest 887`, `EngineTest 831` DC detours + `939/939` assertions C++23, `STOPPED_AFTER_TIMEOUT`.
- Preuves : [preuves_avancement.html](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/preuves_avancement.html#c85-menu-after-x), [c85-menu-after-x.png](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/c85-menu-after-x.png), [provenance.json](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/provenance.json).

## Limites
- Les listes dynamiques et hit-boxes souris exactes hors `PAGE_PROFILE` restent à porter.
