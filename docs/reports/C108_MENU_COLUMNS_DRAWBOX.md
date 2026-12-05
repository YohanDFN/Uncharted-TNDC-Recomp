# C108 — Colonnes `PlaceControls`, titre conditionnel `datasource 34` et `DrawBox` complet (`PAGE_PROFILE`)

Date : 2026-11-23 · Branche : `dev-native` (base `e8d55ba`) · Aucun code PS4 exécuté en natif.

## Hypothèse & Critère de validation
- **Hypothèse** : les champs non encore exploités des enregistrements `0x70` de `menu.bin` (`+0x40` espacement inter-colonnes, `+0x44/+0x48` `datasource 34` du titre, `+0x58` colonne/groupe signé, `+0x60` hauteur de séparateur) et les passes complètes de `MenuDrawer::DrawBox` (`0x005B8710`) dans `eboot.elf` suffisent à reproduire sans aucune exception codée par nom de page la mise en page à 2 colonnes + 3 sous-cadres encadrés + fond brun-bronze chaud de `PAGE_PROFILE` (`0x82D5C00B`).
- **Critère** : assertions unitaires C++23 synthétiques et sur vrais assets `menu.bin` + `3.common` vertes, zéro régression MSYS2 / natif / hybride, et capture réelle du framebuffer Vulkan+SDL3 de `PAGE_PROFILE` inspectée et archivée.

## Preuves ELF & `menu.bin` (`09546f61...` / `51098222...`)
Les adresses ci-dessous sont des VA (`offset fichier = VA + 0x4000`) :

1. **Placement en 2 colonnes et séparateur de groupe (`0x005A2670`, `0x005A2110`, `0x0057C880`)** :
   - Contrôle `+0x58` (`int32_t`) sur `PAGE_PROFILE` (`menu.bin:0x5748..0x5A58`) : `[0, 0, -1, 0, 0, 1, 1]`.
   - `0x005A274A..0x005A2759` accumule 2 colonnes logiques (`0` et `>= 1 -> 1`) espacées de `page+0x40` (`40` unités sur `PAGE_PROFILE`, fallback `100` à `0x005A26AC` si absent).
   - `0x005A297D..0x005A2A81` : une valeur négative (`-1` sur le séparateur `index 2`, `type == 1`) vide les deux colonnes, ajoute la hauteur du séparateur (`record+0x60`, défaut `20.0f` à `0x00E614F4` via `0x0057C880`) et réaligne l'origine Y des deux colonnes pour le second groupe (`Nouvelle partie | Options` et `Charger partie | Bonus`).
2. **Titre conditionnel `datasource 34` (`0x005C5653`, `0x005D3923`, `0x005AE3F0`, `0x005AE480`)** :
   - Sur `PAGE_PROFILE`, `page+0x44 = 34` et `page+0x48 = 1` sélectionnent le `datasource 34` (`vtable 0x01009720`).
   - Sa méthode chaîne (`0x005AE3F0`) interroge d'abord le descripteur drawable (`0x005AE480`, lié au nœud de restauration de sauvegarde) : lorsqu'un drawable de sauvegarde est actif, la chaîne retourne `""` (masquant `DÉMARRER` et gardant le bloc central centré sous le logo) ; sinon elle retombe sur `MENU_TITLE_START` (`0x317D0541` = `"DÉMARRER"`).
3. **Remplissage horizontal brun-bronze & teintes intérieures (`0x005B8E3D..0x005B8F60`, `0x005B6AB0`, `0x005B99C9..0x005B9BFB`)** :
   - Remplissage horizontal en 3 bandes sur `{B.x + 50, B.y, B.w - 100, B.h}` avec rampe de largeur `C.x` entre `0x18848035` (transparent chaud) aux extrémités et `0xDD1ABA30` (`≈ (0.3480, 0.1618, 0.0915, 0.9843 * a)` après `GetTextStyleById` `0x00579EC0`) au centre, sans fond noir uniforme.
   - Gradients intérieurs de `100` unités : chaud `{1, 1, 0.8, 0.10 * a}` en haut (`0x005B9B03`) et cyan `{0, 1, 1, 0.05 * a}` en bas (`0x005B9BF6`).
   - Bandes `menu-edge` (`0x005BB4BB..0x005BB7F3`) : teinte issue du style `0x73B75F68` à `0.5 * page_fade` (facteur RGB `0.85` sur la bande inférieure).
4. **Trois sous-cadres intérieurs (`0x005A6402`, `0x005BAFE5..0x005BB4A3`, kind `0x16` à `0x005BFC0D`)** :
   - Activés quand `(page_flags & 0x400000) == 0` (`PAGE_PROFILE` a `0x20`).
   - Géométrie exacte autour de `C = (cx, cy, cw, ch)` (`right = cx + cw`) :
     - `left    = {102,      cy + 2, cx - 124,    ch - 4}` (alpha contexte `0.5 * a * 0.75`)
     - `content = {cx + 2,   cy + 2, cw - 4,      ch - 4}` (alpha contexte `0.5 * a`)
     - `right   = {right+22, cy + 2, 1156 - right, ch - 4}` (alpha contexte `0.5 * a * 0.75`)
   - Flags `0x44` : contour seul sans remplissage, trait de `10` unités extrudé de `±5` unités sur un chemin de 12 points (`0x005B6465` / `0x005B5F4D`), couleur packée `0xB9F73E49` (`0xE4160A0A` via `0x0057A090`).

## Implémentation
- [menu_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.h) & [menu_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.cpp) : décodage de `title_datasource_arg` (`+0x48`), `column` (`+0x58`), `separator_height` (`+0x60`) ; placement 2 colonnes + séparateur dans `u2_native_ComputeMenuPageLayout` / `u2_native_ComputeMenuPageRows` ; `has_save_title_drawable` pour `datasource 34` ; helpers `u2_native_MenuDrawBoxStyleColor`, `u2_native_MenuWarmFill`, `u2_native_MenuInnerFrameColor`, `u2_native_MenuInnerFrameQuads` ; navigation horizontale hôte `move_cursor_column`.
- [title_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/title_preview.h) : passage de `m_savedata.has_campaign_save` à `u2_native_ComputeMenuPageLayout`, rendu des 3 bandes chaudes `u2_native_MenuWarmFill`, des 3 cadres intérieurs (`12` quads chacun soumis à `MenuDrawer::DrawQuad` et `SDL_RenderGeometry`), des gradients `100` unités et des bandes `menu-edge` `0x73B75F68`, plus navigation horizontale Gauche/Droite après `adjust_control`.
- [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : **+54** nouvelles assertions fonctionnelles et cas limites C108 (`1079/1079` en natif, `1059/1059` en hybride).

## Validation & Preuves visuelles
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : build `bb-probe.exe` et `uncharted2-native.exe` réussi sans avertissement ni erreur (`-Wall -Wextra -Werror`).
- `scratch/run_native_test.ps1 6` (`BB_NATIVE_CAPTURE_PAGE=PROFILE`, `BB_NATIVE_CAPTURE=scratch/c108-menu-profile.bmp`) : exit `0`, `EngineTest PASSED: 831` DC detours + `1079/1079` assertions C++23, capture `1920×1080` inspectée visuellement.
- `scratch/run_test.ps1 6` : `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` DC detours + `1059/1059` assertions C++23, zéro crash ni Guest fault.
- Preuves : [preuves_avancement.html](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-23/preuves_avancement.html#c108-menu-profile), [c108-menu-profile.png](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-23/c108-menu-profile.png), [provenance.json](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-23/provenance.json).

## Limites & Prochaine expérience
- **Limites** : la miniature/drawable de sauvegarde dans le cadre gauche (`0x005AE480`), le libellé secondaire de chapitre à droite de `Continuer` (`0x005ACB60` / `0x0057DA48`) et le basculement dynamique des prompts clavier (`[SPACE]` / `[C]`) vs `symbol3.fnt` ne sont pas encore portés ; la navigation horizontale inter-colonnes reste une politique hôte.
- **Prochaine expérience (`C109`)** : auditer et porter le sous-libellé de chapitre (`0x005ACB60`) + la ressource drawable du panneau gauche (`0x005AE480`) depuis la sauvegarde active, ainsi que les prompts clavier dynamiques `[SPACE]` / `[C]`.
