# C110 — Portage complet (13/13 familles) de `MenuDrawer::DrawBox`, textures `hud.pak` et alignement `MenuButtonControl`

## Objectif & Cadrage
Suite à l'audit visuel de `c109-menu-profile.png`, le bandeau de `PAGE_PROFILE` (`0x82D5C00B`) dans `uncharted2-native.exe` présentait quatre écarts structurels vis-à-vis de `out/big2/eboot.elf` :
1. **Passes `DrawBox` incomplètes** : seules 5 passes partielles sur 13 étaient soumises, sans l'enveloppe trapézoïdale horizontale `0x005B7140` et avec un facteur `box_alpha = 0.65f` issu à tort de la branche `alt_exterior_fade` (`0x005B87C6`) au lieu de `param+0x28 = page_fade` (`1.0f` stabilisé à `0x005A7958`).
2. **Textures `hud.pak` absentes et confusion de sélecteurs** : `paper-grime` (sélecteur `3`) et `paint-strip-thin` (sélecteur `13`) n'étaient pas chargées depuis `hud.pak`, et les bandes extérieures de la famille #13 utilisaient par erreur `m_edge` (`edge-shadow.tga` noir) au lieu de `paint-strip-thin` blanc teinté par `0x73B75F68`.
3. **Padding `B` et `C` de `DrawBox`** : `MenuPage::Draw` (`0x005A63BA..0x005A664F`) et `MenuHost` (`0x005A78D0..0x005A7B18`) passent `B = (0, qy - 35, 1280, qh + 72)` (`panel + (0, -10, 0, +20)`) et `C = (qx - 25, qy - 10, qw + 50, qh + 20)` (`Q + 0x00E33D80`), sur lequel sont construits les trois cadres intérieurs (`0x005BB003..0x005BB494`).
4. **Alignement `MenuButtonControl`** : `0x0057D999` extrait le bit 1 de `control+0xB0` (`menu.bin` `+0x14`) via `bextrl $0x101` (`0` = gauche sur `PAGE_PROFILE`, `1` = centré sur `PAGE_ROOT_MAIN` / `PAGE_NEWPROFILE`).

## Preuves Binaires (`out/big2/eboot.elf` & `.pak`)
- **Appelants `DrawBox`** (`0x005A636C..0x005A664F`, `0x005A78D0..0x005A7B18`) :
  - Pages `0x800` : appellent `0x005BB830` avec `panel + (-25, -10, +50, +20)`.
  - Pages standard hors `0x400000` (`PAGE_PROFILE`, `flags = 0x20`) : `B = panel + (0, -10, 0, +20)`, `C = Q + (-25, -10, +50, +20)`, `param+0x20 = 0`, `param+0x24 = 0` (stabilisé), `param+0x28 = 1.0f * page_fade`, `param+0x2c = 0`.
- **Enveloppe horizontale `0x005B7140`** (`0x00E61CF8..0x00E61D08`, `0x00DEF0E0`) :
  - Découpe chaque quad sur `[0.1*ramp, ramp]` (poids `0 -> 1`), `[ramp, max(1280+shift-ramp, ramp+1)]` (`1 -> 1`), `[max(1280+shift-ramp, ramp+1), max(1280+shift-0.1*ramp, ramp+1)]` (`1 -> 0`) en interpolant position, UV et couleur et en multipliant l'alpha des sommets.
- **Inventaire exhaustif des 13 familles de `0x005B8710..0x005BB800`** :
  1. `0x005B8BC8..0x005B8DCE` (`ramp = (1-a)*cx`, sélecteur `1` `menu-edge`) : ombres externes haut (`by-24..by-4`, V `0.25->0`) et bas (`bb+4..bb+44`, V `0->0.25`).
  2. `0x005B8E3D..0x005B8F3D` (`ramp = cx`, sélecteur `10`) : 3 bandes chaudes `0x18848035 <-> 0xDD1ABA30` sur `(bx+50, by, bw-100, bh)`.
  3. `0x005B8FD0..0x005B99C4` (`ramp = cx`, sélecteur `3` `paper-grime`) : 6 bandes de marges et gouttières (`0xF1AF1CF1` à `0.95f * a`, échelle UV `9/640`).
  4. `0x005B99C9..0x005B9BF6` (`ramp = cx`, sélecteur `10`) : dégradés verticaux `100u` chaud haut `(1, 1, 0.8, 0.10a)` et cyan bas `(0, 1, 1, 0.05a)`.
  5. `0x005B9BFB..0x005BA05A` (`ramp = cx`, sélecteur `10`) : 4 reflets latéraux cyan `(0, 1, 1, 0.08a)` hors `C`.
  6. `0x005BA05F..0x005BA581` (`ramp = 0.4*cx`, sélecteur `3` `paper-grime`) : 3 lavis parchemin `0xFCEC3A28` (`1/256`).
  7. `0x005BA586..0x005BA8CB` (`ramp = 0.4*cx`, sélecteur `3` `paper-grime`) : 2 lavis latéraux `500u` `0xF82D279F` (`1/512`).
  8. `0x005BA8D0..0x005BAC2D` (`ramp = 0.4*cx`, sélecteur `3` `paper-grime`) : 2 lavis haut/bas `0xF56E0146` (`7/1280`).
  9. `0x005BAC32..0x005BAEE4` (`ramp = cx`, sélecteur `10`) : 2 fondus latéraux `300u` `0x6E77EFC9`.
  10. `0x005BAEE9..0x005BAF87` -> `0x005B7F60` (`ramp = cx`, sélecteur `10`) : ombre portée externe 8 quads autour de `C` (`reach = 5.0` à `t = 0`, alpha `0.25a`).
  11. `0x005BAF8C..0x005BAFE0` -> `0x005B78C0` (`ramp = cx`, sélecteur `3` `paper-grime`) : biseau intérieur 4 trapèzes `20u` dans `C` (`(1, 0.8, 0.8, 0.025a)`, `1/128`).
  12. `0x005BAFE5..0x005BB494` -> `0x005C03A0` -> `0x005B5DE0` (soumission directe `0x00BDD130`, sélecteur `13` `paint-strip-thin`) : 3 cadres extrudés de 12 segments (`10u`, `0xB9F73E49`, `u0 = x*y*7.8125e-6f`, `u_scale = 7/4096`, `V = 0..1`).
  13. `0x005BB4A3..0x005BB7F8` (`ramp = 0.5*cx`, sélecteur `13` `paint-strip-thin`) : 2 bandes peintes haut (`0..2.1875`) et bas (`0.5..2.6875`, RGB `* 0.85f`, V inversé) en `0x73B75F68` (`0.5a`).
- **Textures `hud.pak` & `EFFECT_TABLE`** :
  - Techniques `hud/textured-2d.fx` (`937E333BDE859B98`) : `SrcAlpha / OneMinusSrcAlpha` (`SDL_BLENDMODE_BLEND`) + adressage `WRAP` (`SDL_SetRenderTextureAddressMode`).
  - Sélecteur `3` : `white-color.tga/CB776F0040259656.ndb` (`2×2` BC1) + `paper-grime.tga/71EFEB2592CA7E9D.ndb` (`512×512` BC4) -> `512×512` RGBA32.
  - Sélecteur `13` : `paint-strip-thin.tga/B717F35770429F23.ndb` (`2048×32` BC1) + `232645102E2E3AF6.ndb` (`2048×32` BC1) -> `2048×32` RGBA32.

## Modifications C++23
- `src/u2_engine/ndlib/render/ngen/texture_preview.{h,cpp}` : ajout de `u2_native_BuildColorAlphaPreview` (combinaison atomique BC1 tuilé/identique + masque BC1/BC4).
- `src/u2_engine/ndlib/io/package_manager.{h,cpp}` : ajout de `u2_cpp_PackageMgr_LoadNativeHudPaperGrimePreview` et `u2_cpp_PackageMgr_LoadNativeHudPaintStripThinPreview` via lecture bornée des descripteurs `TEXTURE_TABLE` de `hud.pak` sans allouer les `22,7 Mio` de VRAM.
- `src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}` : ajout de `draw_content_rect` (`C`), correction de `page_box_rect` (`B`) et des 3 sous-cadres sur `C`, alignement `MenuButtonControl` (`(subtype >> 1) & 1`), ajout des 6 styles `GetTextStyleById` manquants et de `u2_native_BuildMenuDrawBoxQuads` (13/13 familles + `0x005B7140`).
- `src/u2_standalone/title_preview.h` : chargement SDL3 de `m_paper_grime` et `m_paint_strip_thin`, activation temporaire de `SDL_TEXTURE_ADDRESS_WRAP`, soumission géométrique unifiée et enregistrement `u2_cpp_MenuDrawer_DrawQuad`.
- `src/u2_engine/u2_engine_tests.cpp` : assertions C110 couvrant les styles, l'alignement bouton, les cas invalides, la présence ordonnée des 13/13 familles, l'enveloppe `0x005B7140`, le décodage réel `hud.pak` et le compte déterministe de quads sur `PAGE_PROFILE`.

## Validation & Preuves
- `git diff --check` : propre (code `0`).
- `scratch/build_msys2.ps1` : `bb-probe.exe` et `uncharted2-native.exe` compilés et liés sans erreur (`0`).
- `scratch/run_native_test.ps1 6` (`BB_NATIVE_CAPTURE_PAGE=PROFILE`, `BB_NATIVE_CAPTURE=scratch/c110-menu-profile.bmp`) : code de sortie `0`, `831` détours DC + `1148/1148` assertions C++23 vérifiées, capture convertie sans retouche vers `docs/preuves_avancement/2026-11-25/c110-menu-profile.png` (`preuves_avancement.html`, `provenance.json`).
- `scratch/run_test.ps1 12` : `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` DC + `1128/1128` assertions C++23, aucun crash ni faute guest.

## Limites connues
- `anim_phase` (`param+0x24`) est évalué à `0.0f` pour l'état stabilisé (`0x005A63E2`) ; le décalage d'animation pendant les `0,2 s` de transition latérale entre pages reste simplifié au fondu `page_fade`.
- Le basculement dynamique des prompts clavier/souris (`[SPACE]` / `[C]`) vs manette (`symbol3.fnt`) n'est pas encore porté.
