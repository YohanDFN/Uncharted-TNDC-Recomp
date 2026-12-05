# C116m — Passe bruit de brouillard PS4 `#24` (`0xe743d3d2`, `480×270`) raccordée à `#29` (`0x84adaaea`) (ADR-007 Palier 2)

## Hypothèse et critère de validation
- **Hypothèse** : le shader PS4 `#24` (`0xe743d3d2`, 1152 octets dans `bin.psarc`) partage la même disposition SRT 16 dwords sur `s[12:13]` que `#29` (`0x84adaaea`) (profondeur directe `s[0:7]`, sampler point `s[8:11]`, et dans la SRT : texture bruit R8 `512×512`, sampler linéaire repeat, V# 192 B = 48 dwords C114) et peut alimenter `fs_img1` de `#29` à `480×270` (`R16G16B16A16_SFLOAT`) sous `BB_ADR007_TONEMAP=1`.
- **Critère** : extraction + recompilation SPIR-V 1.5 (`1152 B`, `1 buffer, 2 images, 2 samplers`), **0 VUID / 0 erreur Khronos**, **1219/1219 PASS**, texture directe SDL conservée, aucune régression en mode standard.

## Modifications
- `src/u2_standalone/ps4_shader_bridge.{h,cpp}` : ajout de `u2_native_BuildPs4FogNoiseE743d3d2Desc` (SRT 16 dwords, zéro fichier `scratch/` requis).
- `src/u2_standalone/vulkan_temple_renderer.cpp` :
  - Paramètres optionnels `extent` et `second_sampler` sur `create_ps4_post_pipeline` / `create_ps4_post_stage` pour exécuter `#24` à `480×270` avec `r.sampler` (`REPEAT + LINEAR`) sur le bruit `512×512`.
  - Ajout de l'étape `ps4_fog_noise` (`0xe743d3d2`, 48 dwords capturés C114 dans `scratch/c114_e743d3d2.log`, cible `480×270` `R16G16B16A16_SFLOAT` sur `r.bloom_clear_pass`) raccordée à `fs_img1` de `ps4_fog` (`0x84adaaea`).
- `src/u2_engine/u2_engine_tests.cpp` : assertion fonctionnelle sur `0xe743d3d2` (`1152 B`, `1 buffer, 2 images, 2 samplers`).

## Validation
- Build MSYS2 `-Target Native` (`-Wall -Wextra -Werror`) et `git diff --check` : **PASS**.
- Opt-in Khronos (`VK_LAYER_KHRONOS_validation`, `BB_ADR007_TONEMAP=1`, [native-sppx0p7i/runtime.log](../out/test-runs/native-sppx0p7i/runtime.log)) :
  - **0 VUID / 0 erreur Khronos**, **1219/1219 PASS**, `ADR-007 PS4 #24 -> #29 fog rendered (480x270 -> 1920x1080)`, `ADR-007 PS4 #48 -> #51 -> #52 -> #53 FXAA rendered (1920x1080)`, `zero-readback direct texture active`, sortie 0.
  - Preuve visuelle `1920×1080` : [c116m-adr007-ps4-fog-24-29.png](preuves_avancement/2026-11-30/c116m-adr007-ps4-fog-24-29.png) (intégrée dans [preuves_avancement.html](preuves_avancement/2026-11-30/preuves_avancement.html#c116m-adr007-ps4-fog-24-29)) : **MAE 1,61/255** vs C116l, **1,41/255** vs C116k.
- Natif standard ([native-owiste7r/runtime.log](../out/test-runs/native-owiste7r/runtime.log)) : **1214/1214 PASS**, sortie 0.

## Limites et prochaine étape
- **6 shaders PS4 recompilés** tournent désormais en direct (`#24 → #29` brouillard + `#48 → #51 → #52 → #53 FXAA`). `#24` réutilise la texture bruit R8 `512×512` des godrays.
- Prochaine étape : **Palier 3 ADR-007 / matériaux `#21`** — éclairage baké par sommet `id=8` (`buf[3]`, `2348 × half4` déjà localisé dans `menu-temple.pak`) sur la statue et shader matériau des feuilles `title-vine-d`, afin de résorber les derniers écarts visuels vs `bb-probe`.
