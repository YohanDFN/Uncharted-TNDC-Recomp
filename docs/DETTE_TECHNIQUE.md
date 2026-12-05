# Dette technique — Port natif `uncharted2-native`

Inventaire des éléments du port natif (`src/u2_standalone/` et `src/u2_engine/`) qui reposent encore sur des **conventions du viewer**, des **captures statiques**, des **approximations** ou des **sous-systèmes absents**, par opposition aux données et comportements authentiques du binaire PS4 / `.pak`.

> Référence de suivi : [CURRENT_WORK.md](CURRENT_WORK.md) · [PREUVES_AVANCEMENT.md](PREUVES_AVANCEMENT.md) · [UNCHARTED_NATIVE_PLAN.md](UNCHARTED_NATIVE_PLAN.md).

---

## 1. Pipeline de rendu et scène 3D (`src/u2_standalone/`)

| Élément | État actuel (convention / approximation) | Cible authentique | Fichiers concernés |
| :--- | :--- | :--- | :--- |
| **Chargement de scène (`C47`)** | Viewer d'assets paramétrable par package (`menu-temple`, `con-1-start`, etc. via `BB_NATIVE_LEVEL`) mais sans streaming multi-régions ni instances dynamiques | Pipeline `Level` / `PackageMgr` complet (instances, régions, streaming) | [temple_preview.h](../src/u2_standalone/temple_preview.h), [vulkan_temple_renderer.cpp](../src/u2_standalone/vulkan_temple_renderer.cpp) |
| **Animation caméra (`C43`)** | Oscillation sinusoïdale locale (yaw/breathing) autour de `|_cam_start_1` (`temple_animated_camera_view_projection`) | Pistes d'animation de caméra extraites du `.pak` / script menu | [temple_preview.h](../src/u2_standalone/temple_preview.h) |
| **Vent sur les lianes (`C43`)** | Déplacement sinusoïdal synthétique en vertex shader | Paramètres/champs de vent et matériaux foliaires du moteur | [temple.vert](../src/u2_standalone/shaders/temple.vert), [shadow.vert](../src/u2_standalone/shaders/shadow.vert) |
| **Godrays (`C33`, `C34`, `C46`, `C51`, `C54`, `C69`)** | **`C69`** : 24 quads générés par `u2_native_BuildGodrayQuads()` (`fx_preview.h/.cpp`) depuis les 10 spawners de `menu-temple-ingame10.pak` avec repère réel `sp.orientation` et paramètres décodés depuis `dc2/part-module/part-menu.bin` (`barndoor` `8.5×16.0×2.4`, teintes RGB `1.0 / 0.897 / 0.721`) ; textures `lightshaft-color.tga` et `fog-trans.tga` depuis `chunk-21-tstrm-1.pak` | Simulateur complet d'émetteurs `dc2/part-module/*.bin` (tous niveaux) | [fx_preview.h](../src/u2_engine/ndlib/render/ngen/fx_preview.h), [fx_preview.cpp](../src/u2_engine/ndlib/render/ngen/fx_preview.cpp), [vulkan_temple_renderer.cpp](../src/u2_standalone/vulkan_temple_renderer.cpp) |
| **Particules (`C35`, `C43`, `C46`, `C51`, `C54`)** | **`C54`** : 22 quads générés par `u2_native_BuildDustParticleQuads()` (`fx_preview.h/.cpp`) depuis les 11 spawners `fx-dust-*` de `menu-temple-ingame10.pak` ; atlas `snow-fall-03-mask.tga` depuis `chunk-21-tstrm-1.pak` | Émetteurs et simulateur complet depuis `effect1/*.bin` | [fx_preview.h](../src/u2_engine/ndlib/render/ngen/fx_preview.h), [fx_preview.cpp](../src/u2_engine/ndlib/render/ngen/fx_preview.cpp), [vulkan_temple_renderer.cpp](../src/u2_standalone/vulkan_temple_renderer.cpp) |
| **Ombres** | 1 shadow map directionnelle orthogonale `2048×2048` avec biais proportionnel à la pente | Cascades / projecteurs / filtrage complets du moteur | [vulkan_temple_renderer.cpp](../src/u2_standalone/vulkan_temple_renderer.cpp), [temple.frag](../src/u2_standalone/shaders/temple.frag) |
| **SSAO (`C41`)** | Passe demi-résolution `960×540` (`R8_UNORM`, 16 échantillons Vogel en espace monde, rayon `0.75 m`) + flou bilatéral `3×3` | Reproduction exacte du shader SSAO PS4 désassemblé | [ssao.frag](../src/u2_standalone/shaders/ssao.frag), [ssao_blur.frag](../src/u2_standalone/shaders/ssao_blur.frag) |
| **Irradiance SH** | Interpolation `K=4` inverse-distance par sommet sur `LIGHT_TABLE_1` | Volumes / grilles d'irradiance du moteur | [temple_preview.h](../src/u2_standalone/temple_preview.h) |
| **Exposition & Bloom (`C38`, `C52`)** | Auto-exposition adaptative multi-frame par luminance log-moyenne HDR (`1920×1080 → 16×16 RGBA16F`, `kTargetKey=0.194` donnant `~1.04` sur `menu-temple`, `BB_NATIVE_FIXED_EXPOSURE=1` en opt-out) ; bloom à seuil `0.65`, `C23=2.5`, `C27=1.2` | Histogramme / shader compute d'adaptation luminance et pyramide GPU originale | [post.frag](../src/u2_standalone/shaders/post.frag), [bloom.frag](../src/u2_standalone/shaders/bloom.frag), [vulkan_temple_renderer.cpp](../src/u2_standalone/vulkan_temple_renderer.cpp) |
| **Brouillard (`C36`, `C56`, `C80`)** | **`C56`/`C80`** : exponentielles hauteur/profondeur issues du PS `0x84adaaea` avec modulation volumétrique 10 pas (`g_tShadowMap`) + branche ciel `d >= 1.0` dans `post.frag` lorsque `LIGHT_TABLE_1` est actif ; reste l'absence de passe dédiée `480×270` | Passe plein écran dédiée `e743d3d2` + `0x84adaaea` (`ssbo_1[43]` GPU) | [temple.vert](../src/u2_standalone/shaders/temple.vert), [temple.frag](../src/u2_standalone/shaders/temple.frag), [post.frag](../src/u2_standalone/shaders/post.frag) |
| **Fallback matériaux / alpha (`C55`)** | **`C55`** : injection alpha `-trans`, scalaires matériaux (`translucency`, `blend_softness/offset/uv_scale`) et détection `double_sided` par métadonnées `.pak` (`u2_native_ApplyAlphaCutoutToTexture`, `u2_native_MaterialIsDoubleSided`, `u2_native_ExtractMaterialScalars` dans `material_preview.h/.cpp`) ; reste le fallback Gouraud (`ambient=0.22`, `diffuse=0.78`) uniquement si `LIGHT_TABLE_1` est absent | Binding matériel complet piloté par `EFFECT_TABLE` / shaders jeu | [material_preview.h](../src/u2_engine/ndlib/render/ngen/material_preview.h), [material_preview.cpp](../src/u2_engine/ndlib/render/ngen/material_preview.cpp), [temple_preview.h](../src/u2_standalone/temple_preview.h) |

---

## 2. Menu titre & Interface (`title_preview.h`, `menu_preview.h`, `engine_context.h`)

| Élément | État actuel | Cible authentique | Fichiers concernés |
| :--- | :--- | :--- | :--- |
| **Machine à états menu** | State machine C++ hôte calquée sur les IDs, ancres et textes extraits | Exécution des scripts `dc` / `ScriptMgr` originaux | [menu_preview.h](../src/u2_engine/ndlib/render/ngen/menu_preview.h), [title_preview.h](../src/u2_standalone/title_preview.h) |
| **Fit texte & hitboxes souris** | **`C53`** : scroll, split 62%/38% et style d'en-tête (`u2_native_MenuStyleHeaderColor()`, `u2_native_ComputeMenuPageRows()`) déplacés dans `menu_preview.h/.cpp` ; le fit métrique (`main.fnt`/`symbol3.fnt`) et les hitboxes souris restent dans `title_preview.h` | Layout UI natif complet depuis scripts `dc` / tables ELF | [menu_preview.h](../src/u2_engine/ndlib/render/ngen/menu_preview.h), [menu_preview.cpp](../src/u2_engine/ndlib/render/ngen/menu_preview.cpp), [title_preview.h](../src/u2_standalone/title_preview.h) |
| **Actions finales de campagne** | **`C74`/`C75`** : `Continuer`, `Nouvelle partie` lancent `con-1-start` et `PAGE_CHAPTERS` sélectionne parmi 5 niveaux (`con-1-start`, `con-2-mid`, `museum-courtyard-1`, `gompa-entrance`, `dig-01-approach`) avec retour `F3`/`Backspace` vers `menu-temple` ; `Charger partie` reste différé | Lecture `/savedata0` et liste complète de tous les chapitres | [engine_context.h](../src/u2_standalone/engine_context.h), [menu_preview.h](../src/u2_engine/ndlib/render/ngen/menu_preview.h), [title_preview.h](../src/u2_standalone/title_preview.h) |
| **Splash de secours** | `create_procedural_splash()` si `pic1.png` est absent | Asset `pic1.png` uniquement | [engine_context.h](../src/u2_standalone/engine_context.h) |

---

## 3. Sous-systèmes moteur encore absents ou partiels en natif

- **VM de scripts `dc` (`ExecuteScriptCode`, `EvalEx`, `Run`)** : **`C57`–`C62`** — activée par défaut en `NATIVE_C` (`bb-probe`), chargeur `DC00` (`dc_script_loader.h/.cpp`) et annuaire autonome `dc_symbol_registry.h/.cpp` (`832` `sym_hash` C + `156` `ScriptCode` chargés automatiquement au boot de `uncharted2-native.exe` depuis `script-funcs.bin`, `script-user-funcs.bin`, `anim-defuns.bin`) ; reste le déclenchement des scripts gameplay/événements en jeu.
- **Streaming de niveaux & entités dynamiques** : les `.pak` multi-pages dont `entry+8 & 0xFFu == 0` (`con-1-start`, `con-2-mid`, `gompa-entrance`, `dig-01-approach`), les `.pak` personnages `actor27/ps4/*.pak` (`C77`, ex. `costume-hero-flynn-heist.pak` à 3 pages / 17 skinned meshes en bind-pose), les `SimpleActor` de `<package>-ingame10.pak` (`C48`–`C49`) et une caméra de secours `scene_center` + caméra libre `F2` (`C50`) sont désormais opérationnels en Vulkan ; restent absents la lecture `/savedata0` pour `Charger partie`, le streaming multi-régions et l'animation squelettique / skinning GPU.
- **Audio** : aucun backend audio branché dans `uncharted2-native.exe` (pas de musique de menu ni d'effets sonores).
- **Physique Havok** : `COLLISION_DATA_HAVOK_BG` est décodé et audité, mais non connecté à une simulation physique active.
- **Sauvegardes & trophées** : aucun branchement natif vers `/savedata0` depuis le menu titre.

---

## 4. Priorités de résorption suggérées

1. **Débloquer la boucle de jeu** : chargement d'un premier niveau jouable hors `menu.pak` depuis `Continuer` / `Chapitres` (`PackageMgr` + scène Vulkan).
2. **Audio du menu** : brancher `SDL3 Audio` sur les banques sonores du jeu pour le thème et la navigation.
3. **Remplacer les captures statiques** : extraire les paramètres/géométries de godrays et particules directement depuis les tables du `.pak` plutôt que `godrays_data.h` / `particles_data.h`.
