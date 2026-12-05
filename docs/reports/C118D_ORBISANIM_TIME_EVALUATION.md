# C118d — Évaluation temporelle multi-frames & sous-frames `orbisanim`

## Hypothèse
Dans le décodeur `orbisanim` multi-frames porté en C118b/C118c (`0x060B`, `0x041B`, `0x041D`, `0x041E`, `0x040F`, `0x0410`), le champ `words[6]` (`at + 12`) du descripteur `0x060B` donne exactement le pas en octets par frame (`frame_stride`), permettant d'évaluer une pose arbitraire `(frameA, frameB, frac)` à tout instant `time_sec` (boucle modulo `frame_count` à `fps = 30.0`, interpolation linéaire `0x040F` et NLERP quaternion plus court arc `0x0410`) sans ré-exécuter de code PS4.

## Preuves
- **Vérification du pas `words[6]` (`frame_stride`) sur les 3 PAKs réels** :
  - `anim-menu.pak` (`menu-page-sit`, `816` frames) : `frame_stride = 37` octets/frame (`frame_off + 816 * 37` exactement borné par `blob_bytes`).
  - `temple-cloth-banner-single.pak` (`201` frames) : `frame_stride = 175` octets/frame.
  - `title-vine-d.pak` (`26` frames) : `frame_stride = 14` octets/frame.
- **Implémentation** :
  - `src/u2_engine/ndlib/render/ngen/geometry_preview.h` et `src/u2_engine/ndlib/render/ngen/geometry_preview.cpp` : ajout de `u2_native_ReadAnimFrameMulti(..., uint32_t frame_index, float frac)` avec double slot `kc_raw[2]` / `kc_vec[2]` pour `frameA` et `frameB`, interpolation LERP `0x040F` (`(1 - frac) * a + frac * b`) et NLERP quaternion plus court arc `0x0410` (`dot(a, b) < 0 ? -b : b`, puis normalisation). `u2_native_ReadAnimPreviewMulti` délègue directement à `frame_index = 0, frac = 0.0f`.
  - `src/u2_engine/ndlib/io/package_manager.h` et `src/u2_engine/ndlib/io/package_manager.cpp` : indexation des emplacements de clips `anim_clip_locs` (`{page_index, metadata}`) dans `NativePackageRequest` et exposition de `extern "C" bool u2_cpp_PackageMgr_EvaluateNativeAnimAtTime(const char *package, const char *anim_name, float time_sec, U2NativeAnimClipPreview *out)` (boucle `fmodf`, rejet propre de `nullptr`, `NaN`, ou clip inexistant).
  - `src/u2_engine/u2_engine_tests.cpp` : assertion fonctionnelle `C118d` vérifiant :
    1. L'interpolation exacte à mi-frame (`0.5 / 30.0 s`) entre `frame 0` et `frame 1` sur `anim-menu` (`menu-page-sit`) à `1e-4` près sur la translation racine.
    2. La norme unitaire (`|q| ≈ 1.0 ± 1e-3`, finie) de tous les quaternions interpolés en sous-frame.
    3. Le mouvement réel à `t = 1.0 s` par rapport à `t = 0.0 s` sur `temple-cloth-banner-single` et `title-vine-d`.
    4. Le rejet des entrées invalides (`package == nullptr`, `time_sec == NaN`, clip inexistant).

## Validation
- `git diff --check` : propre (code 0).
- Build `-Target Native` (`.\scratch\build_msys2.ps1 -Target Native`, `-Wall -Wextra -Werror`) : PASS, 0 avertissement.
- Validation Khronos ADR-007 (`BB_ADR007_TONEMAP=1`, `VK_LAYER_KHRONOS_validation`, `out/test-runs/native-b8i3vlgv/runtime.log`) : **0 VUID / 0 erreur**, **1232/1232 PASS**, sortie `0`.
- Natif standard (`out/test-runs/native-36apvf1g/runtime.log`) : **1227/1227 PASS**, sortie `0`.
- Pas d'évolution visuelle du framebuffer sur ce jalon (le rendu reste en pose initiale tant que le re-skinning temps réel par frame dans la boucle Vulkan n'est pas branché en C118e).

## Limites et prochaine expérience
- `u2_cpp_PackageMgr_EvaluateNativeAnimAtTime` n'est pas encore appelée par la boucle de rendu Vulkan (`src/u2_standalone/vulkan_temple_renderer.cpp`) : les 23 `SimpleActor` de `menu-temple` sont encore skinnés une seule fois au chargement (`t = 0`).
- **Prochaine expérience (C118e)** : brancher le re-skinning CPU/GPU temps réel dans la boucle Vulkan de `menu-temple` (pigeons, bannières et saule animés en boucle à `t`), **ou** Piste B (audit du sur-éclat `Ceiling_Godrays` `+30` / volume `#14 43b8ee5e` / Palier 3 ADR-007 `#21`).
