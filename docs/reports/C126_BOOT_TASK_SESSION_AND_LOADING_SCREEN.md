# C126 — Boot piloté par `U2NativeTaskGraph` et écran de chargement `bin.psarc` (Palier 2)

## Objectif & hypothèse
Relier le démarrage du port natif au graphe de tasks extrait en `C125` (`tasks.bin`) afin que la séquence d'initialisation traverse réellement `pre-game/introduction` → `main-menu/ndi` → `main-menu/menu` (sans noms de niveaux hardcodés), et décoder les vrais assets d'écran de chargement PS4 présents dans `/app0/u2data/build/main/bin.psarc` (`boot1/coin.dds` 4096×128 DXT1 = 32 frames 128×128 de la pièce/dague tournante, `boot1/j1hd.dds` 1280×720 DXT1).

## Preuves binaires (`bin.psarc` & `movie1/ps4/`)
- `bin.psarc` (`PSAR v1.4`, `zlib`, `641` entrées, `block_sz=65536`) :
  - `boot1/coin.dds` (`262 272 B`, `DDS 4096×128 DXT1` → 32 frames 128×128).
  - `boot1/j1hd.dds`..`boot1/j4hd.dds` (`460 928 B`, `DDS 1280×720 DXT1`).
  - `boot1/cont.<lang>.dds` (`460 928 B`, `DDS 1280×720 DXT1`).
- `movie1/ps4/*.bsf` : 47 cinématiques H.264 `.bsf` correspondant aux nœuds `movie-*` de `tasks.bin` (ex. `movie-intro-cliffhanger` → `/app0/u2data/build/main/movie1/ps4/intro-cliffhanger.bsf`).

## Implémentation
- [src/u2_engine/ndlib/script/dc_task_graph.h](../../src/u2_engine/ndlib/script/dc_task_graph.h) / [dc_task_graph.cpp](../../src/u2_engine/ndlib/script/dc_task_graph.cpp) :
  - `U2NativeTaskKind` (`Intro`, `Menu`, `Movie`, `Level`, `Other`), `U2NativeTaskCursor`, `U2NativeTaskSession` (`init`, `advance`, `jump_to_root`, `jump_to_task`, `jump_to_chapter`, `jump_to_restore_key`, `resolve_movie_virtual_path`).
- [src/u2_standalone/boot_screen.h](../../src/u2_standalone/boot_screen.h) :
  - `u2_native_ExtractPsarcEntry` (extracteur PSARC v1.4 zlib/brut via `miniz`), `u2_native_DecodeDdsDxt1ToRgba` (décodeur DDS DXT1/BC1 → RGBA32), `U2NativeLoadingScreen` (rendu SDL3 de la pièce animée 32 frames à 24 fps + fond journal optionnel).
- [src/u2_standalone/engine_context.h](../../src/u2_standalone/engine_context.h) :
  - Au boot (`initialize()`), charge `tasks.bin` dans `m_task_session`, traverse les intros jusqu'au nœud `Menu` et charge `m_loading_screen` depuis `bin.psarc`.
  - Pendant `m_async_level_loading`, rend l'indicateur animé `boot1/coin.dds` sans altérer le rendu `menu-temple` au repos.
- [src/u2_engine/u2_engine_tests.cpp](../../src/u2_engine/u2_engine_tests.cpp) : 4 assertions fonctionnelles C126 (`U2NativeTaskSession` boot path + sauts chapitres/movies + rejet entrées invalides ; extraction/décodage réel `boot1/coin.dds` et `boot1/j1hd.dds` depuis `bin.psarc`).

## Validation
- `git diff --check` : OK.
- `.\scratch\build_msys2.ps1 -Target Native -Deploy` (`-Wall -Wextra -Werror`) : OK.
- `.\scratch\run_native_test.ps1` (`out/test-runs/native-ejbs4jud/runtime.log`) : **`1250/1250 PASS`**, sortie 0.
- Marqueurs observés au boot réel :
  - `[U2 Native TaskGraph] loaded 24 roots, 26 chapters, 43 movies; boot: pre-game/introduction -> main-menu/ndi -> main-menu/menu`
  - `[U2 Native Boot] Loaded bin.psarc boot1/coin.dds (32 frames)`

## Mise à jour `C126b` — Intro `sce-ndi-logos.bsf` + écran de chargement initial asynchrone
- **Assets réels identifiés dans `shareddata/`** :
  - `/app0/shareddata/movies/ps4/sce-ndi-logos.bsf` (0,12 Mo, H.264 `.bsf` des logos SCE + Naughty Dog)
  - `/app0/shareddata/sound/sce-ndi-logos.xvag` (0,50 Mo, piste audio associée)
- **Intégration interactive (`engine_context.h`)** :
  - En lancement interactif (hors runs automatisés/captures), `menu-temple` charge désormais en **asynchrone** sur `JobLane::IoStreaming` dès l'ouverture de la fenêtre.
  - En parallèle, `main-menu/ndi` joue réellement `sce-ndi-logos.bsf` + `sce-ndi-logos.xvag` en plein écran (skippable à tout moment).
  - Si `menu-temple` charge encore après/sans la vidéo d'intro, la fenêtre affiche immédiatement le vrai écran de chargement PS4 (`boot1/j1hd.dds` + `boot1/coin.dds` 32 frames tournant en bas à droite), puis bascule automatiquement vers `main-menu/menu` une fois prêt.
- **Validation `C126b`** :
  - `.\scratch\build_msys2.ps1 -Target Native -Deploy` (`-Wall -Wextra -Werror`) : OK.
  - `.\scratch\run_native_test.ps1` (`out/test-runs/native-h5toci3r/runtime.log`) : **`1251/1251 PASS`** (dont décodage réel `sce-ndi-logos.bsf` + `sce-ndi-logos.xvag`).

## Prochaine étape
- **Palier 3 (`C127`)** : scène multi-PAK générique (`GenericLevelScene`) et cycle de vie VRAM Vulkan propre pour charger n'importe quelle zone référencée par `U2NativeTaskGraph` (pas seulement `menu-temple`).
