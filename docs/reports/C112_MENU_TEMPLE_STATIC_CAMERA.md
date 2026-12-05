# Chantier C112 — Caméra `menu-temple` : position de départ exacte & mode statique par défaut

Date : 2026-11-28  
Branche : `dev-native` (base `9162244`)

## 1. Hypothèse falsifiable

Le décalage de cadrage et le mouvement continu de la caméra observés sur `menu-temple` ne provenaient pas d'une erreur de décodage de `CAMERA_TABLE_1` (`|_cam_start_1`) ni de `RenderCamera`, mais de la respiration synthétique viewer (`temple_animated_camera_view_projection`) activée par défaut depuis `C43`. En rendant la caméra `menu-temple` statique par défaut sur la pose exacte de `CAMERA_TABLE_1`, le cadrage géométrique doit s'aligner au pixel près sur `reference-titre-hybride-2026-11-11.png` (`bb-probe.exe`) sans figer la boucle temps réel Vulkan.

## 2. Preuves binaires & comparaison `bb-probe`

- Constantes Vertex Shader capturées sur `bb-probe.exe` (`scratch/c27-vs-constants-table.md`, indices `38..63`) :
  - Rotation View : `R0.z = -0.456958413`, `R1 = (-0.195780903, 0.903568566, -0.38109535)`, `R2 = (0.412893295, 0.428443491, 0.803713381)` — identique à 6 chiffres significatifs à la base reconstruite depuis le quaternion `(-0.213427931, 0.229328841, 0.051615912, 0.948257685)` de `CAMERA_TABLE_1`.
  - Translation View : `t = (56.1831169, -50.9424477, 44.6532555)` → `eye_ref = (-78.384789, 26.898606, -29.629021)` contre `eye_pak = (-78.384804, 26.898600, -29.629000)` (`||diff|| = 2.7e-5 m`).
  - Projection : `(-1.3032254, 2.31684518, 1.00004804, -0.240011528)` — identique bit-pour-bit à `u2_native_BuildCenteredPerspective({1080/1920, 1.3032253980636597f, 0.24f, 5000})`.
- À `t = 1,8 s`, `temple_animated_camera_view_projection` ajoutait `+23,8 cm` en X, `+15,0 cm` en Y et `+0,82°` en lacet, décalant la statue située à ~`1,5 m` d'environ `16 %` de la largeur écran par parallaxe.

## 3. Modifications

- `src/u2_standalone/temple_preview.h` : ajout de `temple_resolve_static_camera(const char *env_value)` retournant `true` par défaut (sauf `BB_NATIVE_STATIC_CAMERA=0`), utilisé dans `TemplePreview::commit_prepared_level`, avec initialisation par défaut `m_static_camera{true}`. La boucle temps réel Vulkan reste active via `animate_noise` pour l'exposition adaptative et les effets de scène.
- `src/u2_engine/u2_engine_tests.cpp` : ajout des assertions `C112` sur `temple_resolve_static_camera` et sur la correspondance exacte (`< 1e-4` rotation, `< 1e-3` translation) de la matrice View+Proj de `|_cam_start_1` à `t = 1,8 s` face à `c27-vs-constants-table.md`.

## 4. Validation & Preuves visuelles

- `git diff --check` et `scratch/build_msys2.ps1` : OK.
- `scratch/run_native_test.ps1 6` : exit `0`, `831` détours DC + **`1159/1159`** assertions C++23.
- `scratch/run_test.ps1 12` : `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` + **`1139/1139`** assertions C++23, aucun crash ni `Guest fault`.
- Confrontation visuelle (`docs/preuves_avancement/2026-11-28/c112-menu-root.png` vs `docs/preuves_avancement/2026-11-13/reference-titre-hybride-2026-11-11.png`) : suppression de la dérive synthétique, mais un léger écart résiduel (~3–4 %) persistait sur la statue proche de la lentille.

## 5. Correctif `C112b` — Spawner actif `menu-camera-1` (`menu-temple-ingame10.pak`)

- **Preuve binaire** : dans les dumps runtime `RenderCamera` stabilisés de `bb-probe.exe` (`user/diag_projection_objects.bin` `#307` et `user/diag_projection_final.bin` `#260, #273, #319, #324`, `0,000000 m` de dérive sur `3,22 s`), la caméra active n'est plus `CAMERA_TABLE_1 |_cam_start_1`, mais le spawner **`menu-camera-1`** (enregistrement `[0]` de `SPAWNER_GROUP`, classe `0x738BF818`) dans `menu-temple-ingame10.pak` :
  - Position `+0x00` : `(-78.266701, 26.894699, -29.700500)` (`+13,8 cm` latéral par rapport à `|_cam_start_1`, bit-à-bit identique à `bb-probe`).
  - Quaternion `+0x10` : `(-0.220124, 0.228867, 0.053213, 0.946749)` → base 3×3 (`pitch = 26,18°`, `+0,81°` vs `|_cam_start_1`) identique à `bb-probe` à `3×10⁻⁷`.
  - Propriété `+0x68` (`0x6FBD6D25`, `kind=4`) : **`75.0f`** (FOV horizontal en degrés → `zoom = 1.3032254`).
- **Modifications** :
  - `src/u2_engine/ndlib/io/package_manager.{h,cpp}` : ajout de `U2NativeSpawnerCameraPreview` et `u2_native_LoadLevelSpawnerCamera(package_name, out)` lisant le spawner `0x738BF818` et sa propriété FOV `0x6FBD6D25` dans `<package>-ingame10.pak` (avec `LEVEL_OFFSET_1`, validations bornées et refus atomiques).
  - `src/u2_standalone/temple_preview.h` : utilisation prioritaire de `u2_native_LoadLevelSpawnerCamera("menu-temple", ...)` et `u2_native_PerspectiveFromHorizontalFov` sur `menu-temple`, avec repli conservé sur `CAMERA_TABLE_1 |_cam_start_1`.
  - `src/u2_engine/u2_engine_tests.cpp` : assertions `C112b` vérifiant `menu-camera-1` (position, base 3×3, translation vue, FOV `75°`, refus atomiques).
- **Validation `C112b`** : `git diff --check` + `build_msys2.ps1` OK ; natif `run_native_test.ps1 5` exit `0` (`831` DC + **`1161/1161`** assertions C++23) ; hybride `run_test.ps1 10` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` + **`1141/1141`** assertions C++23. Capture réelle : `docs/preuves_avancement/2026-11-28/c112b-menu-root.png` (3ᵉ œil de la statue sous le `C` de `UNCHARTED`, joyau vert sous la barre orange, pointe de la dague phurba sur `"pour"`, main basse, plafond et lianes alignés au pixel près sur `reference-titre-hybride-2026-11-11.png`).

## 6. Correctif `C112c` — Alignement `PAGE_ROOT_MAIN` (`PlaceControls 480/610`, icône `symbol3.fnt` `1.0×` & copyright ELF)

- **Preuves ELF** :
  - `PlaceControls` (`0x005A2E65..0x005A2E9C`, `0xE61B28 = 480.0f`, `0xE61B2C = 610.0f`) : `top = min(480.0f - content_h * 0.5f, 610.0f - content_h)` (remplace `469.5f`/`649.5f` inexistantes dans l'ELF qui plaçaient `"Appuyer sur (X) pour commencer"` `17 px` trop haut en 1080p par rapport à la pointe de la dague).
  - `Font` (`0x00CCC14D..0x00CCC165`, `0x00CCC438..0x00CCC487`, `0xE68D24 = 1.0f`) : les icônes inline `symbol3.fnt` utilisent directement le `scale` du texte actif (`pixel_height / main_font.line_height`), sans `1.15f` ni division par `symbol_font->line_height` → quad `51.2×51.2` (`38.4` cercle bleu en 720p, contre `38.7` sur `bb-probe`).
  - `MenuPage::Draw` (`0x005A4272..0x005A4333`) + `Font::MeasureString` (`0x00CC9EC4..0x00CC9EDE`) : bloc légal dans `rect = {80, 0, 1120, 640}` (`copyright_bottom_y = 640.0f`), `step = copyright_height` (`21.84`, sans `+4.0f`), `alpha = 0.65f` (`166/255`), `shadow = 2.0f`, espaces d'origine préservés.
- **Validation `C112c`** : `git diff --check` + `build_msys2.ps1` OK ; natif `run_native_test.ps1 5` exit `0` (`831` DC + **`1162/1162`** assertions C++23) ; hybride `run_test.ps1 10` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` + **`1142/1142`** assertions C++23. Capture réelle : `docs/preuves_avancement/2026-11-28/c112c-menu-root.png`.
- **Limite restante** : résolue immédiatement par `C112d` ci-dessous.

## 7. Correctif `C112d` — `Font::Load` `xadvance + 1` (`0x00CC1E4C` + `0x00CC22C4`) → copyright exact sur 3 lignes

- **Preuve ELF** : `Font::Load` (`0x00CC1B90`, appelé pour `main.fnt` à `0x003F6D13` avec `arg3 = 0`) calcule `pad = (uint8_t)arg3 + 1` (`0x00CC1E45..0x00CC1E4E`) et stocke `glyph.xadvance = parsed_xadvance + 1` (`0x00CC22C0..0x00CC22C8`) pour chaque glyphe.
- **Modifications** : `g.advance += 1` dans `read_font` ([font_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/font_preview.cpp)) + assertions `C112d` dans `u2_engine_tests.cpp` vérifiant que `MENU_LEGAL_COPYRIGHT` de `3.common` se découpe exactement en **3 lignes** se terminant par `"rights reserved."` dans `1120.0f` à `21.84f`.
- **Validation `C112d`** : `git diff --check` + `build_msys2.ps1` OK ; natif `run_native_test.ps1 5` exit `0` (`831` DC + **`1163/1163`** assertions C++23) ; hybride `run_test.ps1 10` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` + **`1143/1143`** assertions C++23. Capture réelle : `docs/preuves_avancement/2026-11-28/c112d-menu-root.png` (3 lignes identiques mot pour mot à `reference-titre-hybride-2026-11-11.png`).

## 8. Limites & Prochaine expérience (`C113`)

- Les écarts restants de l'arrière-plan relèvent des 4 chantiers suivants de la série `menu-temple` (`C113` ombres statiques/directionnelles statue/dague/feuilles, `C114` brouillard de fond, `C115` godrays animés, `C116` animations feuilles/drapeaux/pigeons).
- Prochaine expérience (`C113`) : cadrage Phase 1 sur les ombres statiques/directionnelles sur la statue, la dague phurba et les feuilles (`temple.frag`, shadow map, cutout feuillage et shaders PS4 de `menu-temple`).
