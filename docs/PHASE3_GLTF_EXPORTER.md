# Phase 3 — Extracteur 3D glTF 2.0 (`.glb`) & Métadonnées Niveaux (`.json`)

## Objectif
Exporter les acteurs, personnages, trésors et niveaux complets d’*Uncharted 2* au format standard **glTF 2.0 binaire (`.glb`)** — lisible directement dans **Blender** et la **Visionneuse 3D Windows** — avec textures PNG embarquées, squelette (`JOINT_HIERARCHY`), poids LBS (`JOINTS_0` / `WEIGHTS_0`) et piste d’animation (`ANIM`), ainsi que les métadonnées de niveau en `.json`.

## Architecture (`src/u2_asset_export/`)
- `src/u2_asset_export/gltf_exporter.h` & `gltf_exporter.cpp` :
  - `u2_export_WriteGlb` : génère un `.glb` glTF 2.0 autonome (`POSITION`, `NORMAL`, `TEXCOORD_0`, `JOINTS_0`, `WEIGHTS_0`, `inverseBindMatrices`, matériaux PBR + textures PNG embarquées, et piste `ANIM`).
  - `u2_export_WriteLevelJson` : écrit `level_offset`, `cameras`, `light_probes`, `dynamic_lights`, `sun_direction`, `effects`, `actors` (`SimpleActor`).
  - `u2_export_ExtractPakGlb` & `u2_export_ExtractAllGlb` : exporte tous les acteurs (`actor27/ps4/*.pak` → `extracted_assets/models/actors/<name>.glb`) et niveaux (`pak22/ps4/*.pak` + `SimpleActor` + `start_chars` → `extracted_assets/models/levels/<name>.{glb,json}`).
- `src/u2_asset_export/texture_exporter.{h,cpp}` : ajout de `u2_export_EncodePngRgba` (`MZ_BEST_SPEED`) pour embarquer les PNG directement dans le chunk `BIN` du `.glb`.
- `src/u2_standalone/main.cpp` : option CLI `--export-glb [dossier]` (défaut `extracted_assets/models`).

## Vérifications & Preuves
- **Phase 2 (`extracted_assets/textures/`)** : `1 438` dossiers, **`66 319` PNG (`0` corrompu) + `66 319` DDS (`0` corrompu)**, `109 487,9 Mio` (`~106,9 Gio`).
- **Phase 3 (`--export-glb` sur `2 065` `.pak`, `failed=0`)** :
  - **`1 435` fichiers `.glb` valides (`GLB_BAD=0`)** + **`333` fichiers `.json` valides (`JSON_BAD=0`)** (`2 407,8 Mio`), `56 100` maillages, `919` squelettes/skins, `425` animations, dont **`102 / 102` trésors `u2t-*`**.
  - Échantillons vérifiés : `actors/costume-hero-heist.glb` (`16` maillages, `26` PNG), `actors/u2t-antique-pocket-watch.glb` (`2` maillages, `1` skin, `2` PNG), `levels/menu-temple.glb` (`47` maillages, `31` PNG), `levels/museum-courtyard-1.glb` (`598` maillages, `290` PNG).
- **Tests moteur** : `git diff --check` OK ; `build_msys2.ps1` OK ; `run_native_test.ps1 6` exit `0` (`1012/1012`) ; `run_test.ps1 18` `SelfTest 887 OK`, `EngineTest 831 DC + 992/992 OK`, `STOPPED_AFTER_TIMEOUT`.
