# Phase 4 — Extracteur Audio (`WAV`), Vidéo (`MP4`), Textes & DC (`JSON`/`PNG`)

## Objectif
Convertir l’ensemble des formats binaires hors-`.pak` d’*Uncharted 2* vers des formats standards lisibles sous Windows et exploitables pour le modding dans `extracted_assets/{text,dc,audio,movies}/`.

## Architecture (`src/u2_asset_export/`)
- `src/u2_asset_export/media_text_exporter.h` & `media_text_exporter.cpp` :
  - **Audio (`sound1/`)** :
    - `u2_export_DecodeXvagToWav` : décode les `.xvag` (ATRAC9) via `LibAtrac9` en **`.wav` PCM 16-bit**.
    - `u2_export_DecodeVagToWav` : décode les `.vag` (PS-ADPCM) en **`.wav` PCM 16-bit**.
  - **Vidéo (`movie1/ps4/*.bsf`)** :
    - `u2_export_ExtractAllMovies` : remuxe les flux H.264 Annex-B bruts (`.bsf`) vers **`.mp4`** sans ré-encodage (`ffmpeg -c:v copy`).
  - **Textes, Menus & Polices** :
    - `u2_export_ExtractTextAndDc` : exporte `menu.bin` (`menu_pages.json`), les `66` tables de localisation `text1/ps4/*` (`.json` UTF-8) et les atlas de polices (`main_00.png`, `symbol3_00.png`).
  - **DC (`dc1/`, `dc2/`)** :
    - Exporte `part-menu.json` et les en-têtes/chaînes des fichiers `DC00` (`dc1/` & `dc2/`) en `.json`.
- `src/u2_standalone/main.cpp` : option CLI `--export-phase4 [dossier]` (défaut `extracted_assets`).

## Résultats observés (`CUSA02343`)
- `[ExportPhase4] text_json=67 font_png=2 dc_json=182 xvag_wav=755 vag_wav=10 audio_fail=4 mp4=48 mp4_fail=0 out='extracted_assets'`
- Audio : `755 / 755` `.xvag` ATRAC9 (`codec=9`) encapsulés dans un conteneur `RIFF`/`WAVE` interne décodés via `LibAtrac9`, plus `10` `.vag` PS-ADPCM (`755` `.wav` valides vérifiés dans `extracted_assets/audio/`). Les `4` échecs (`audio_fail=4`) correspondent aux `4` `.xvag` `codec=6` (non-ATRAC9).
- Vidéo : `48 / 48` `.bsf` remuxés en `.mp4` valides (`mp4_fail=0`).
- Textes, polices et DC : `67` JSON de textes/menus, `2` atlas PNG, `182` JSON `dc1`/`dc2` valides.
