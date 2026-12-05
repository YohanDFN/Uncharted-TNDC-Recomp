# Phase 2 — Décodage BC3 & Extracteur de Textures (`src/u2_asset_export/`)

## Objectif
Décoder les formats de textures manquants (notamment **BC3 `77/78`** et **BC4 `0x010F0000`**), dé-swizzler les tuiles GCN Thin en ordre linéaire, et exporter les textures du jeu dans un dossier séparé (`extracted_assets/textures/`, ignoré par Git) aux formats **PNG** (lisible Windows) et **DDS DX10** (sans perte pour le modding).

## Architecture (dossier dédié `src/u2_asset_export/`)
- `src/u2_asset_export/texture_exporter.h` & `texture_exporter.cpp` :
  - `u2_export_WritePngRgba` : encodage PNG RGBA8 compressé zlib via `miniz`.
  - `u2_export_WriteDds` : en-tête DDS + DX10 + blocs dé-swizzlés linéaires (`u2_native_UnswizzleThinToLinear`).
  - `u2_export_ExtractPakTextures` & `u2_export_ExtractAllTextures` : extraction par `.pak` avec upgrade automatique depuis `texturedict1/ps4/*.pak` et réinitialisation périodique du registre `s_requests`.
- `src/u2_engine/ndlib/render/ngen/texture_preview.cpp` :
  - Ajout de `u2_native_DecodeThinBc3Preview` (`format == 77/78`), `u2_native_UnswizzleThinToLinear`, et prise en charge BC3 / BC4 `0x010F0000` dans `u2_native_DecodeTextureMipChain`, `u2_native_ReadTextureTablePreview`, et `u2_native_FindDictionaryTextureDescriptor`.
- `src/u2_standalone/main.cpp` :
  - Option CLI `--export-textures [dossier]` (défaut `extracted_assets/textures`).
