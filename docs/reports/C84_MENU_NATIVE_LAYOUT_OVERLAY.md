# Chantier C84 — Suppression des conventions viewer du menu (`menudrawer.cpp` / `menuhost.cpp`)

## Cible
Remplacer les conventions viewer de layout, de dimensionnement des boîtes, d'ajustement de texte et des prompts (`|X|` / `|C|`) dans [menu_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.h), [menu_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.cpp) et [title_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/title_preview.h) par les règles extraites de `eboot.elf` (`menudrawer.cpp` / `menuhost.cpp`), puis capturer le rendu réel de `PAGE_ROOT_MAIN`.

## Preuves ELF auditées (Phase 1 — Codex `read-only`)
- `0x005A2695–0x005A26B4`, `0x005A2B00–0x005A2BC5` : mesure réelle des contrôles, placement cumulatif, espacement conditionnel `20` unités, espacement inter-colonnes `+0x40` (fallback `100`).
- `0x005A2CC3–0x005A2EC6`, `0x005A63BA–0x005A6647` : règles de boîte (`0x800` : `width = max(content_w + 100, 400)`, titre non vide `height = content_h + 110`, contenu à `+60`), seuils verticaux `<= 240` (`y = 480 - h/2`, bas `<= 610`) / `> 430`, padding `0x00E33D80 = {-25, -10, +50, +20}`.
- `0x005BC3F2–0x005BC5A2` : si `measured_w > available_w + 1`, mise à l'échelle proportionnelle de la police et des deux dimensions mesurées.
- `0x005A506E–0x005A53C8` : prompts `context_scale * 0.75 * 0.8`, `alpha * 0.85` (RGB hérité), ombre `2`, espacement `measured_w + 50`, rectangles ordinaire (`x+100, w-200, y+h+15`) vs `0x800` (`x+20, w-40, bottom-35`).

## Implémentation (Phase 2 — Codex + revue Antigravity)
1. [menu_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.h) / [menu_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.cpp) : ajout des entrées mesurées et remplacement de l'estimation `longest * 14.0f` / `row_step` uniforme / plafonds `20`/`21` par les formules ELF.
2. [title_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/title_preview.h) : mise à l'échelle proportionnelle en cas de débordement et prompts ELF (`scale * 0.75 * 0.8`, `alpha * 0.85`, ombre `2`, `measured + 50`, rectangles conditionnels).
3. [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : assertions C84 sur le layout mesuré, les prompts et le débordement proportionnel.

## Validation & Preuves visuelles
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : build `bb-probe.exe` et `uncharted2-native.exe` OK (`-Wall -Wextra -Werror`).
- `scratch/run_native_test.ps1 6` (avec `BB_NATIVE_CAPTURE=scratch/c84-menu-root.bmp`) : exit `0`, capture framebuffer 1920×1080 réelle inspectée (`c84-menu-root.png`).
- `scratch/run_test.ps1 18` : `SelfTest 887`, `EngineTest 831` DC detours + `923/923` assertions C++23, `STOPPED_AFTER_TIMEOUT`.
- Preuves : [preuves_avancement.html](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/preuves_avancement.html#c84-menu-root), [c84-menu-root.png](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/c84-menu-root.png), [provenance.json](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/provenance.json).

## Limites
- Les listes dynamiques (`"Liste dynamique non portee"` sur sous-pages dynamiques) et les hit-boxes souris exactes restent à extraire des données runtime.
