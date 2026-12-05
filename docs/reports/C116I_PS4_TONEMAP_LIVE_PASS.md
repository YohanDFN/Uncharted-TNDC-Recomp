# C116i — Passe post-process temps réel `1920×1080` par le shader PS4 `#48` (`0x3371ae8d`) recompilé (ADR-007 Palier 1)

## Hypothèse et critère de validation
- **Hypothèse** : brancher le shader PS4 `#48` (`0x3371ae8d`) extrait de `bin.psarc` et recompilé SPIR-V 1.5 par `bbgpu` directement dans la passe `post_pass` (`1920×1080`) derrière `BB_ADR007_TONEMAP=1` (avec fallback automatique vers `post.frag` lorsque `sun_scale <= 0` ou si Vulkan 1.2 / SPIR-V 1.5 / `#48` est indisponible) exécute le bloom cubique, le DoF, l'exposition temps réel, le tonemap filmique et le gamma 1/2.2 de la PS4 sur `menu-temple` en temps réel.
- **Critère** : **0 VUID / 0 erreur Khronos**, `1214/1214 PASS` en opt-in et en standard, texture directe SDL conservée, capture `1920×1080` réelle cohérente avec `post.frag`.

## Raccordement des 10 descripteurs de `#48` (`0x3371ae8d`)
| Binding | Ressource `#48` | Raccordement natif (`VulkanTempleSession`) |
| --- | --- | --- |
| `0` (`SSBO`) | `ssbo_1` (448 B) | Constantes C36 (`C0..C6`, `C21=120`, `C22=67`, `C23=2.5`, `C25=1`, `C27=1.2`, `C36..38=1`, `flags = 1 \| 2 \| 4 = 7`) |
| `1` (`SSBO`) | `ssbo_2` (16 B) | `active_exposure` mis à jour par frame (`HOST_VISIBLE \| HOST_COHERENT`) |
| `2` (`2D`) | `fs_img0` | `hdr_target` (`1920×1080`, `R16G16B16A16_SFLOAT`) |
| `3` (`2D`) | `fs_img1` | `dof_b` (`480×270`, blur prémultiplié RGBA) |
| `4` (`2D`) | `fs_img2` | Vue swizzlée `R <- A` sur `dof_a` (`480×270`, CoC dans `.r`) |
| `5` (`2D`) | `fs_img3` | `bloom_c` (`120×67`, `textureLod(..., 2)` clampé au mip 0 par `clamp_sampler`) |
| `6` (`3D`) | `fs_img4` | LUT 3D `1×1×1` neutre (`C76 = 0`, branche inactive) |
| `7` (`2D`) | `fs_img5` | Overlay `1×1` neutre (`C108 = 0`, branche inactive) |
| `8, 9` (`Sampler`) | `fs_samp0`, `fs_samp1` | `clamp_sampler` (`LINEAR`, `CLAMP_TO_EDGE`, `maxLod = 0`) |

## Modifications
- `src/u2_standalone/engine_context.h` : `BB_ADR007_TONEMAP=1` active aussi `VulkanSdlPresenterDevice` (Vulkan 1.2 + SPIR-V 1.5 + barycentriques, avec fallback SDL standard).
- `src/u2_standalone/vulkan_temple_renderer.cpp` :
  - Ajout du pipeline `ps4_post_pipeline` (`ps4_fullscreen.vert` + SPIR-V recompilé de `0x3371ae8d`), du descripteur 10 bindings, de la vue CoC swizzlée `ps4_dof_coc_view` (`dof_a.a -> .r`) et de la transition initiale de `dof_a` vers `SHADER_READ_ONLY_OPTIMAL`.
  - Dans `render_frame`, lorsque `ps4_post_active && sun_scale > 0.f`, écriture de `active_exposure` dans `ps4_post_ssbo2` et exécution de `ps4_post_pipeline` ; fallback `post_pipeline` (`post.frag`) sinon.

## Validation
- Build MSYS2 `-Target Native` (`-Wall -Wextra -Werror`) et `git diff --check` : **PASS**.
- Opt-in Khronos (`VK_LAYER_KHRONOS_validation`, `BB_ADR007_TONEMAP=1`, [native-4r8z_539/runtime.log](../out/test-runs/native-4r8z_539/runtime.log)) :
  - **0 VUID / 0 erreur Khronos**, **1214/1214 PASS**, sortie 0.
  - `ADR-007 PS4 #48 (0x3371ae8d) live post-process pipeline active (1920x1080, device=000000001A7700D0)` et `zero-readback direct texture active (Presenter: vulkan)`.
  - Capture réelle `1920×1080` : [c116i-adr007-ps4-tonemap.png](preuves_avancement/2026-11-29/c116i-adr007-ps4-tonemap.png) (intégrée dans [preuves_avancement.html](preuves_avancement/2026-11-29/preuves_avancement.html#c116i-adr007-ps4-tonemap)), écart plein écran vs `post.frag` (`c113c`) : **MAE 4,38 / 255**.
- Natif standard ([native-09x7oxxx/runtime.log](../out/test-runs/native-09x7oxxx/runtime.log)) : **1214/1214 PASS**, sortie 0.

## Limites et prochaine étape
- `#48` écrit `gamma 1/2.2` avec `alpha = 0` : la passe `#51` (conversion gamma 2.2 → sRGB + luma alpha pour FXAA `#52`) et la passe brouillard ciel `#29` (`0x84adaaea`) restent à raccorder (ADR-007 Palier 2).
- La compilation de `#48` lit encore les 52 dwords SRT (sans adresses GPU) depuis `scratch/c116d_3371ae8d_srt.bin` : prochaine étape propre, embarquer les métadonnées constantes de format T#/S#/V# en hôte (zéro fichier `scratch/` requis) et attaquer la première passe du Palier 2 (`#51` ou `#29` `0x84adaaea`).
