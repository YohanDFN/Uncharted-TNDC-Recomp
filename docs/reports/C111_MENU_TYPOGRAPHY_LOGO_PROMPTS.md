# Chantier C111 — Cadrage du logo `UNCHARTED 2`, placement des prompts, couleurs `GetTextStyleById` et ombres verticales de la police

Date : 2026-11-25  
Branche : `dev-native` (base `bbd0c69`)

## 1. Hypothèse falsifiable

Les quatre écarts visuels observés après `C110` sur l'écran titre (`PAGE_ROOT_MAIN`) et le menu principal (`PAGE_PROFILE`) — boutons `(X) SÉLECTIONNER` / `(O) RETOUR` collés à la bordure basse du bandeau, logo `UNCHARTED 2 AMONG THIEVES` placé trop haut, teinte beige uniforme à faible contraste des options du menu, et ombres de texte diagonales opaques présentes même sur les lignes non sélectionnées — proviennent de constantes provisoires héritées de `C84`/`C85` qui divergeaient de `out/big2/eboot.elf`. En portant intégralement les constantes et formules binaires de `MenuDrawer` et `MenuControl`, le rendu natif doit s'aligner sur la référence `bb-probe` sans régression des suites `SelfTest` / `EngineTest`.

## 2. Preuves binaires (`out/big2/eboot.elf`)

1. **Placement du logo `UNCHARTED 2` (`0x005A6180..0x005A628B`, `0x005BC6B6`, `0x005BE953`)** :
   - `MenuHost::Draw` (`0x005CE921`) initialise le viewport `context+0x30` depuis `0x00E34270 = {0.0f, 0.0f, 1280.0f, 720.0f}`.
   - `MenuDrawer::MeasureDrawable` (`kind = 8`, `0x005BC6B6`) fixe les dimensions logiques à `{1024.0f, 256.0f}`.
   - `MenuPage::Draw` (`0x005A6265..0x005A6286`) et `MenuHost::DrawTransition` (`0x005A69E3..0x005A6A12`) appellent `DrawMeasuredDrawable` avec `h_align = 1` (`x = 128.0f`) et `v_align = 0` (`y = 0.0f`).
   - `MenuDrawer::DrawDrawable` (`kind = 8`, `0x005BE953`) ajoute `0x00E61F38 = +80.0f` à `pos.y`, produisant `logo_rect = {128.0f, 80.0f, 1024.0f, 256.0f}` (au lieu de `y = 25.0f`).

2. **Placement des prompts `(X) SÉLECTIONNER` / `(O) RETOUR` (`0x005A65C7`, `0x005A50E0..0x005A5328`)** :
   - `MenuPage::Draw` (`0x005A65C7`) transmet en `%r8` le rectangle paddé `page_box_rect` (`B`, `-0x1b0(%rbp)`) à `MenuPage::DrawPrompts` (`0x005A4F10`), et non `panel_rect`.
   - Sur une page standard (`!(page_flags & 0x800)`), `B = {panel.x, panel.y - 10.0f, panel.w, panel.h + 20.0f}`, soit `B.y + B.h = panel.y + panel.h + 10.0f`. `DrawPrompts` (`0x005A5115..0x005A5147`) construit `prompts_rect = {B.x + 100.0f, B.y + B.h + 15.0f, B.w - 200.0f, 100.0f}` (`0x00E61BE4 = 15.0f`, `0x00E61BE8 = 100.0f`, `0x00E61BEC = -200.0f`), plaçant `prompts_y` à `panel.y + panel.h + 25.0f` (`611.0` en 720p au lieu de `601.0`).
   - Sur une popup `page_flags & 0x800` (`0x005A50F7..0x005A5113`), `prompts_rect = {B.x + 20.0f, B.y + B.h - 35.0f, B.w - 40.0f, 100.0f}` (`panel.y + panel.h - 25.0f`). Après tracé de `|C| RETOUR`, la largeur disponible est réduite de `back_advance + 50.0f` (`0x00E61BF0 = -50.0f` à `0x005A52FC..0x005A5320`).

3. **Couleurs `GetTextStyleById` (`0x005796B0`, `0x00579EC0`, vtables `DT_SCE_RELA` `0x1006D70..0x1007C48`)** :
   - Les 32 vtables des sous-classes de `MenuControl` référencent `MenuControl::GetSelectedStyle` (`0x0057ACB0` → `0x6DA14938` à `alpha = 1.0f`, blanc pur `{1.0f, 1.0f, 1.0f, 1.0f}`, `shadow_offset = 3.0f`) et `MenuControl::GetUnselectedStyle` (`0x0057AD30` → `0x0CFEEAFC` à `alpha = 1.0f`, RGB constructeur `{0.56050f, 0.42591f, 0.30213f}` + `a = 0.74510f` transformés par `0x00579EC0` en `{0.65601f, 0.46209f, 0.27519f, 0.74510f}`, `shadow_offset = 0.0f`).
   - `MenuLabelControl::GetStyle` (`0x0057C150..0x0057C2B7`) sélectionne `0xA1BEC40A` (`shadow_offset = 3.0f`) par défaut / bit `0x01`, ou les overrides packés `0xB0B0B0B0` (`0x02`), `0xD0D2C095` (`0x04`) et `0x0CFEEAFC` packé via `0x0057A090` (`0x20`, `0xBE8E6C4D`).
   - `MenuPage::DrawContent` (`0x005A48AF..0x005A4DC8`) utilise `0x63DF88E4` (`scale = 1.75f`, `shadow_offset = 4.0f`) pour les bannières `0x2000` hors `0x800`, et `0x8736FC45` (`scale = 1.25f`, `shadow_offset = 0.0f`, alignement haut sur les titres latéraux et bas dans `{panel.x, panel.y - 10, panel.w, 50}` sur `0x800`).

4. **Modèle d'ombre de texte (`0x005B580E..0x005B585E` & `0x005C3A4B`)** :
   - `MenuStyle::Eval` (`0x005C3A4B`) interpole `shadow_offset` de `0.0f` (non sélectionné) à `3.0f` (sélectionné) selon la courbe `Cosine` du focus.
   - `MenuDrawer::DrawMeasuredDrawable` (`0x005B580E`) omet toute passe d'ombre lorsque `shadow_offset <= 0.001f` (`0x00E61CC4`). Sinon, le décalage est strictement vertical (`dx = 0.0f`, `dy = float(int(shadow_offset + 0.5f))`), et l'alpha vaut `int((0.5f * a) * min(0.5f * shadow_offset, 1.0f) * dark_mul * 255.0f)` avec `dark_mul = 0.5f` si `r, g, b < 0.15f` (`1.0f` sinon).

## 3. Modifications réalisées

- `src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}` :
  - `logo_rect = {128.0f, 80.0f, 1024.0f, 256.0f}`, `control_shadow_offset = 3.0f`, `prompts_rect` ancré sur `page_box_rect` avec hauteur `100.0f`.
  - Ajout des entrées `0x6DA14938`, `0x0CFEEAFC`, `0x8736FC45`, `0x63DF88E4`, `0xA1BEC40A` dans `u2_native_MenuDrawBoxStyleColor`.
  - Implémentation de `u2_native_MenuStyleUnselectedColor()`, `u2_native_MenuStyleHeaderColor()`, `u2_native_MenuLabelControlStyle()`, `u2_native_MenuPageTitleStyle()`, `u2_native_EvalMenuTextShadow()` et `u2_native_InterpolateMenuScalar()`.
  - Attribution par ligne dans `u2_native_ComputeMenuPageRows` (`shadow_offset = 3.0f` sélectionné, `0.0f` non sélectionné).
- `src/u2_standalone/title_preview.h` :
  - Interpolation dynamique de `shadow_offset` (`0.0f -> 3.0f`) par contrôle selon `focus`, rendu de l'ombre via `u2_native_EvalMenuTextShadow` (`dx = 0`, suppression si `!sh.visible`), styles et alignements verticaux des titres de pages, et réduction progressive de `avail_w` entre les prompts `|C|` et `|X|`.
- `src/u2_engine/u2_engine_tests.cpp` :
  - Mise à jour des assertions géométriques `C84`/`C85` obsolètes et ajout du bloc `C111` (couleurs exactes, sous-types `MenuLabelControl`, styles de titres, formule d'ombre verticale / cas limites, et décompte exact des passes d'ombre sur `PAGE_PROFILE`).

## 4. Validation & Confrontation visuelle

- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe` compilés sans avertissement).
- `scratch/run_native_test.ps1 6` : code de sortie `0`, `831` détours DC + `1157/1157` assertions fonctionnelles C++23.
- `scratch/run_test.ps1 12` : `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` + `1137/1137` assertions C++23, aucun crash ni `Guest fault`.
- Confrontation pixel Référence (`docs/preuves_avancement/2026-11-13/reference-titre-hybride-2026-11-11.png`, `2560×1440`) vs Natif (`docs/preuves_avancement/2026-11-25/c111-menu-root.png` & `c111-menu-profile.png`, `1920×1080`) :
  - Encre blanche `UNCHARTED` en espace 720p : `x = [143.3..759.3]`, `y = [122.0..234.7]` en natif contre `x = [143.5..759.5]`, `y = [123.0..240.5]` sur `bb-probe`.
  - Encre blanche des prompts `(X) SÉLECTIONNER` / `(O) RETOUR` sur `PAGE_PROFILE` : `y = [609.3..628.7]` en 720p, entièrement dégagée sous `page_box_rect.bottom = 596.0` et le liseré externe `601.0`.

## 5. Limites connues & Prochaine expérience (`C112`)

- Le paramètre de netteté SDF transmis au shader police PS4 (`0.0f` pour l'ombre contre `0.85f` pour le glyphe à `0x005B5867`/`0x005B58D8`) n'est pas applicable aux plans bitmap RGBA2D rendus par `SDL_RenderTexture` dans le viewer.
- `anim_phase` (`param+0x24` de `DrawBox`) reste évalué à `0.0f` à l'état stabilisé, et les prompts utilisent `symbol3.fnt` sans basculement dynamique Clavier/Souris (`[SPACE]` / `[C]`).
- Prochaine expérience (`C112`) : porter le basculement dynamique des prompts Clavier/Souris (`[SPACE]` / `[C]`) face à `symbol3.fnt` d'après `0x005A4F87..0x005A5530`, ou animer `anim_phase` dans `DrawBox` et spécialiser les shaders matériaux PS4 de `menu-temple`.
