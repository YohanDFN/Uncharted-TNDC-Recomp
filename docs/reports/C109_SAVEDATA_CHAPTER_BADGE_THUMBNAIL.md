# C109 — Sauvegarde authentifiée (`SAVEDATA020`), ruban de chapitre `Par effraction` et photo Polaroid (`PAGE_PROFILE`)

Date : 2026-11-24 · Branche : `dev-native` (base `70a30db`) · Aucun code PS4 exécuté en natif.

## Hypothèse & Critère de validation
- **Hypothèse** : le déchiffrement authentifié du conteneur `SAVEDATA020/USR-DATA` (`0xEA82`), le parcours inverse du graphe `tasks.bin` (`0x6E51B48F`), la table `3.common` (`core.psarc`) et l'atlas `shot-chapters.tga` + `shot-frame.tga` dans `menu.pak` permettent de reproduire sans aucune convention arbitraire la photo Polaroid du chapitre sauvegardé dans le sous-cadre gauche et le ruban secondaire à côté de `Continuer` sur `PAGE_PROFILE` (`0x82D5C00B`).
- **Critère** : assertions unitaires C++23 synthétiques et sur vrais fichiers (`SAVEDATA020/USR-DATA`, `tasks.bin`, `3.common`, `menu.pak`) 100 % vertes, zéro régression MSYS2 / natif / hybride, et capture réelle du framebuffer Vulkan+SDL3 de `PAGE_PROFILE` inspectée et archivée.

## Preuves ELF, `USR-DATA`, `tasks.bin` & `menu.pak`
Les adresses ELF ci-dessous sont des VA (`offset fichier = VA + 0x4000`) :

1. **Déchiffrement authentifié de `SAVEDATA020/USR-DATA` (`0x00D1826D`, `0x00B89010`, `0x00CD1160`)** :
   - En-tête `0xEA82` (12 octets, version `9`), longueur chiffrée déclarée dans le dernier `uint32_t` LE (`0x39D98` sur `236 976` octets), déchiffrement Blowfish-ECB par mots LE32 (clé 20 octets à `0x00EB42A2`, tables Pi à `0x00DF2550..0x00DF3597`) et vérification HMAC-SHA1 (clé 64 octets à `0x00EB42B7`, digest vérifié `21722a481f555b3126232abaecfeef69ef87a5a5`).
   - Buffer interne à `0x58C` (`CRC32 = 0x8EAEF1A6` vérifié, version `18`), table de propriétés `{key, value}` à `+0x414` : la clé `0xE498E69A` fournit la clé globale de sauvegarde `0x2FF8A153` (`0x009F2050`).
2. **Résolution dans `tasks.bin` + `3.common` (`0x005ACB60` / `0x00A5F410` & `0x005AE480` / `0x00A5F3A0`)** :
   - Dans l'export `0x6E51B48F` de `tasks.bin`, `subnode +0x30 == 0x2FF8A153` identifie `museum-steam` (`0xA9F0`, racine `museum` `0x6577A65A`).
   - Le parcours inverse local (`0x00A5F410`) s'arrête au premier prédécesseur portant `flags & 0x40` : `museum-start` (`0xACE8`), dont `string_id = 0xFA8F9EB5` se résout dans `3.common` en **`"Par effraction "`**.
   - Le parcours inverse complet sur les racines prédécesseurs (`0x00A5F3A0`, entrée `0xB02F292D`) compte `count = 2` nœuds marqués (`museum-start` et `movie-intro-cliffhanger`), produisant `drawable_type = 0x29 + 2 = 0x2B` (`43`), soit la cellule d'atlas **`43 - 42 = 1`**.
3. **Ruban secondaire à pointes sur `Continuer` (`0x0057CD70..0x0057DCC5`, `0x0057AF60`, kind `12` à `0x005BEBE2`, `0x00CCA529`)** :
   - Ne contribue pas à `MenuButtonControl::Measure` (`0x0057DD70`). Les espaces ASCII finaux sont retirés à la mesure (`0x00CCA529..0x00CCA550`).
   - Position `Xs = primary_x + Wp + 25`, `Ys = y + (Hp - Hs) * 0.5`, échelle `0.7`, teinte RGB héritée multipliée par `(120/255, 90/255, 40/255)` sans ombre de texte.
   - Fond `kind 12` (`0x005BEBE2`) : polygone noir à 6 sommets `B = (Xs - 4, Ys, Ws + 8, Hs)` avec pointes latérales `±Hs/2` (`alpha = (a * 255) >> 8`) et ombre portée décalée de `(0, +4)` (`floor(fill * 64 / 255)`).
4. **Réservation latérale `PlaceControls` & photo Polaroid (`0x005A30CD..0x005A325F`, `0x005A3ED6..0x005A423C`, `0x005BD17C..0x005BD84D`)** :
   - Même lorsque la chaîne `datasource 34` est vide, `PlaceControls` mesure le drawable `2:1` (`T = min(1.25 * norm_scale * 409.6, 300)`), décale `content_rect.x = max(cx0, T + 180)` et élargit ainsi `left_frame_rect = (102, cy + 2, cx - 124, ch - 4)` à `>= 356` unités.
   - `DrawPage` ajuste le drawable `2:1` aligné en haut à droite dans `R = (0, cy, cx - 60, ch)`, puis soumet l'image chapitre `(x + 0.08w, y + 0.11h, 0.84w, 0.78h)` (atlas `shot-chapters.tga` `2048×8192` BC1 dans `menu.pak`, 2×16 cellules inversées verticalement, lecture bornée d'une seule cellule `1024×512` = `256 Kio` BC1, inset UV `(1/256, 1/16)`) suivie du cadre Polaroid `(x + 0.05w, y + 0.05h, 0.90w, 0.90h)` (`shot-frame.tga` BC1 + `shot-frame-alpha.tga` BC4, `1024×512`).

## Implémentation
- [menu_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.h) & [menu_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/menu_preview.cpp) : primitives hôtes Blowfish/HMAC-SHA1/CRC32 (`u2_native_DecodeSaveRestoreProperty`, `u2_native_ReadSaveRestoreProperty`), parcours inverse `tasks.bin` (`u2_native_ResolveSaveChapter`), enrichissement de `u2_native_DetectSavedataStatus`, réservation et rectangles Polaroid dans `u2_native_ComputeMenuPageLayout`, géométrie du ruban secondaire `u2_native_MenuSecondaryLabel` et `secondary_control_label`.
- [package_manager.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.h), [package_manager.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp), [texture_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/texture_preview.h) & [texture_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/texture_preview.cpp) : chargement borné d'une cellule `1024×512` de `shot-chapters.tga` (`u2_cpp_PackageMgr_LoadNativeMenuChapterShotPreview`, `u2_native_DecodeMenuChapterCell`) et de la paire `shot-frame` + `shot-frame-alpha` (`u2_cpp_PackageMgr_LoadNativeMenuShotFramePreview`).
- [title_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/title_preview.h) : création/destruction des textures SDL `m_shot_chapter` et `m_shot_frame`, rendu du Polaroid dans le panneau gauche et du ruban hexagonal ombré `Par effraction` à côté de `Continuer` avec suivi du focus et du `page_fade`.
- [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : **+55** nouvelles assertions C109 (`1134/1134` en natif, `1114/1114` en hybride) et alignement des 2 attentes C108 sur la réservation `PlaceControls` prouvée.

## Validation & Preuves visuelles
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : build `bb-probe.exe` et `uncharted2-native.exe` réussi sans erreur ni avertissement (`-Wall -Wextra -Werror`).
- `scratch/run_native_test.ps1 6` (`BB_NATIVE_CAPTURE_PAGE=PROFILE`, `BB_NATIVE_CAPTURE=scratch/c109-menu-profile.bmp`) : exit `0`, `EngineTest PASSED: 831` DC detours + `1134/1134` assertions C++23, capture `1920×1080` inspectée visuellement (musée d'Istanbul à l'endroit dans son cadre Polaroid à gauche + ruban `Par effraction` à côté de `Continuer`).
- `scratch/run_test.ps1 12` : `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` DC detours + `1114/1114` assertions C++23, zéro crash ni Guest fault.
- Preuves : [preuves_avancement.html](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-24/preuves_avancement.html#c109-menu-profile), [c109-menu-profile.png](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-24/c109-menu-profile.png), [provenance.json](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-24/provenance.json).

## Limites & Prochaine expérience
- **Limites** : les prompts touches affichent toujours les icônes PlayStation de `symbol3.fnt` sans basculer dynamiquement vers les prompts clavier `[SPACE]` / `[C]` selon le dernier périphérique d'entrée actif ; la convention `context_scale / 42 = 1` reste une normalisation hôte.
- **Prochaine expérience (`C110`)** : porter le basculement dynamique des prompts Clavier/Souris (`[SPACE]` / `[C]` alignés sur `input.ini` / `runtime_pad.c`) vs Manette (`symbol3.fnt`), ou affiner les shaders matériaux PS4 de `menu-temple` (`0x55af766b`, `0x6d84e189`, `0xf1ef5c58`).
