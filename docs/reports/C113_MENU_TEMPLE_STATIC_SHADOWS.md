# C113 — Ombres statiques et occlusion sur `menu-temple` (statue, dague phurba et feuilles)

- **Date** : 2026-11-28
- **Branche** : `dev-native` (sur `20c0525`)
- **Portée** : cascade d'ombres rapprochée (`g_tShadowMapNear`) et portage des lois d'occlusion du pixel shader PS4 `0x55af766b` (`ao` + `occ³`) dans le rendu Vulkan natif de `menu-temple`.

## Hypothèse falsifiable

Sur `menu-temple` (`C112d`), la statue en bronze, la dague phurba et le feuillage manquaient de contraste d'ombre pour deux raisons mesurables dans les preuves PS4 (`scratch/c40_shaders/55af766b.glsl` et `user/diag_projection_objects.bin`) :
1. **Résolution de shadow map insuffisante au premier plan** : une seule shadow map globale (`R = 25,98 m`, profondeur `52 m`, `2048×2048` → `~25 mm/texel`, biais `0,0025` → `~13 cm` de peter-panning) ne pouvait pas résoudre les ombres fines de la dague phurba, du visage de la statue et des feuilles, alors que `bb-probe` rend une cascade rapprochée centrée devant la caméra (`user/diag_projection_objects.bin` échantillon `308`, `pos = (-76.97, 29.78, -27.93)`, demi-étendue `~3,4 m`).
2. **Spéculaire IBL/soleil non modulé par `ao` et `occ³`** : dans `scratch/c40_shaders/55af766b.glsl` (lignes 362–365 et 488–495), `envSpec` est multiplié par `occ³` et le spéculaire total par `ao` (`prop.b`). Sur le bronze métallique de la statue (`metallic ≈ 0,8–1,0`, ~90 % d'énergie en spéculaire), l'absence de modulation maintenait les creux (yeux, bouche, gravures) et les zones ombrées artificiellement lumineux, renforcé par les planchers artificiels (`0.10` sur le diffus solaire, `0.35` sur la translucidité des feuilles).

## Modifications minimales

- [`src/u2_standalone/shaders/temple.vert`](../src/u2_standalone/shaders/temple.vert), [`src/u2_standalone/shaders/temple.frag`](../src/u2_standalone/shaders/temple.frag) (recompilés en `temple_vert.inc` / `temple_frag.inc` dans `src/u2_standalone/` et `src/u2_standalone/shaders/` via `glslc --target-env=vulkan1.0 -mfmt=c`) :
  - Extension de `ShadowUniform` (`binding = 4`, 128 octets) avec `nearLightViewProj` et ajout du sampler `g_tShadowMapNear` (`binding = 12`).
  - Échantillonnage prioritaire de `g_tShadowMapNear` (`nuv ∈ [0.02, 0.98]`, biais resserré `max(0.0012*(1 - frontSunDot), 0.00025)`) avec repli automatique sur `g_tShadowMap` pour le fond.
  - Application de la modulation `0x55af766b` : `totalLight *= ao * mix(0.25, 1.0, ssao)`, suppression des planchers artificiels (`0.90 * ndotl * shadow` et `pc.flags.w * sunTint * frontSunDot * shadow`), modulation de `envSpec` par `envOcc * ao` (`specOcc = clamp(ssao * mix(0.45, 1.0, shadow), 0, 1); envOcc = specOcc³`) et de `sunSpec` par `shadow * ao`, tout en préservant le mode diagnostique `C4` (`pc.cameraPos.w <= 0`).
- [`src/u2_standalone/vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp) :
  - Ajout de la cible profondeur `shadow_near_img` (`2048×2048`, `VK_FORMAT_D32_SFLOAT`, ajoutée après les indices fixes `0..6` de `r.images`) et du framebuffer `shadow_near_framebuffer` (détruit dans `~Renderer()`).
  - Passage du descriptor layout à 13 bindings (`binding 12 = g_tShadowMapNear`), du `shadow_ubo` à 128 octets (`light_vp` + `near_light_vp`, les particules continuant à lire les 64 premiers octets), et calcul de `near_light_vp` centré à `camera_position + cam_forward * 3.5f` (`R_near = min(R, 5.5f)` ≈ `5,4 mm/texel`, `D_near = min(R, 18.0f)`), rendu via le helper `render_shadow_cascade`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) :
  - Ajout d'une assertion fonctionnelle `C113` vérifiant que la cascade rapprochée et la modulation `ao` / `occ³` assombrissent effectivement un matériau bronze métallique ombré ou occlus (`bs < bl && ba < bl`).

## Validation

- `git diff --check` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 5` : **1164/1164** assertions C++23 réussies, code de sortie **0**, zéro crash ou erreur Vulkan.
- `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 10` : **SelfTest 887**, **EngineTest 831 DC + 1143/1143**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- **Preuve visuelle réelle** : [`c113-menu-root.png`](preuves_avancement/2026-11-28/c113-menu-root.png) (`1920×1080`, framebuffer Vulkan/SDL natif non retouché, galerie autonome [`preuves_avancement.html#c113-menu-root`](preuves_avancement/2026-11-28/preuves_avancement.html#c113-menu-root)). Les creux de la statue (yeux, narines, bouche, reliefs du bronze), l'ombre portée sur la lame de la dague phurba et les feuilles au premier plan gagnent nettement en relief et en contraste par rapport à `C112d`.

## Limites observées

- L'auto-exposition adaptative `C52` converge vers son plafond `exposure ≈ 2.85–3.00` avec les ombres plus profondes sur `menu-temple`, contre `E = 1.03694546` capturé dans `bb-probe` (à réévaluer proprement si besoin sans constante inventée).
- Le brouillard de fond (`C114`), les godrays animés (`C115`) et les animations feuilles/drapeaux/pigeons (`C116`) restent à porter dans la suite de la série arrière-plan.

## Audit de la statue au 29 novembre 2026

Sur `dev-native` à `b08106b`, le menu Vulkan reproduit l’image C115j sur le visage et le bras. Face à la référence hybride, le front et les reliefs autour des yeux sont visiblement plus lumineux. Sur des carrés de 5 × 5 pixels centrés aux mêmes coordonnées normalisées, le front vaut environ `(209,238,222)` en natif contre `(161,182,175)` en hybride, le bras `(91,67,36)` contre `(72,57,30)` et le médaillon `(103,85,39)` contre `(43,39,22)`. Ces valeurs décrivent les images finales et agrègent l’éclairage, les matériaux et le post-traitement. Les captures font respectivement 1920 × 1080 et 2560 × 1440. [Framebuffer natif](../out/test-runs/native-s2tu6zdt/framebuffer.bmp) · [Référence hybride](preuves_avancement/2026-11-13/reference-titre-hybride-2026-11-11.png)

### Masque d’ombre et éclairage

L’hypothèse testée est qu’une partie de l’écart vient de la visibilité solaire elle-même. Les lectures GPU C115j comparent l’alpha de `0x11418b0000` dans bb-probe et les deux facteurs natifs avant éclairage. Une visibilité de 1 laisse passer le terme solaire et 0 le bloque. Le diagnostic natif encode les valeurs en huit bits et aligne le X sur un groupe de six pixels. Les coordonnées désignent donc les mêmes zones, avec un décalage possible de quelques pixels. [Readback bb-probe](../scratch/c115j_gpu_readback.log) · [Readback natif](../scratch/c115j-native-readback.log) · [Échantillonnage natif](../scratch/c115j_read_diag.py)

| Zone (u, v) | bb-probe | Natif proche | Natif global | Natif retenu |
|---|---:|---:|---:|---:|
| Front (0,11 ; 0,42) | 1,000 | 1,000 | 1,000 | 1,000 |
| Bras (0,31 ; 0,78) | 0,708 | 0,224 | 0,333 | 0,224 |
| Médaillon (0,12 ; 0,49) | 0,633 | 1,000 | 1,000 | 1,000 |
| Turquoise (0,08 ; 0,90) | 0,000 | 0,000 | 0,000 | 0,000 |

Le bras reçoit trop peu de soleil dans le masque natif, tandis que le médaillon est pleinement exposé. Les deux cartes natives sous-estiment déjà la visibilité au bras et la surestiment au médaillon. Le front a une visibilité de 1 des deux côtés malgré l’écart de couleur final. Au médaillon, le `N·L` natif mesuré est d’environ 0,004, donc l’écart de masque explique peu du diffus direct à cet endroit. Aucun de ces relevés n’identifie le triangle qui projette l’ombre ni le shader opaque exact de chaque pixel.

### Chemins de rendu observés

- **bb-probe.** La passe `#11` soumet 43 draws (169 908 indices) vers le D16 de 2048². Le shader écran `#13` (`f614041e`) reconstruit la profondeur caméra, sélectionne une couche aux seuils capturés de 2,5, 5, 11,25 et 20 m, et mélange sur les 0,9 m qui suivent un seuil lorsque la branche de transition s’applique. Son biais est calculé à partir de la pente projetée et ses quatre gathers comparent les profondeurs avant de pondérer les résultats. La cible écran est relue par `#21`. Le matériau `55af766b` échantillonne son alpha et interpole avec l’attribut `attr4.w` suivant la distance œil. Le shader `#13` émet le même scalaire dans les quatre canaux, tandis que le readback C115j, plus tard dans la frame, montre un RGB nul aux repères relevés. [Trace des passes](../scratch/frame_1795861706.txt) · [Constantes du draw #300](../scratch/c115i_bbprobe_lighting.log) · [Shader de résolution](../scratch/c115g_f614041e.glsl) · [Shader matériau](../scratch/c40_shaders/55af766b.glsl)
- **Natif.** Les deux cartes orthographiques D32 de 2048² sont construites par le viewer. Il soumet la même liste de draws aux deux cartes, avec un test alpha sur la texture couleur. Chaque carte effectue neuf comparaisons sur des profondeurs filtrées linéairement avec un biais selon `frontSunDot`. Le shader prend ensuite `min(proche, globale)`. Le code qui calcule ce masque est identique à celui du diagnostic C115j. Le fondu entre 35 et 40 m intervient après le masque et les zones mesurées sont à moins de 10 m de l’œil dans le diagnostic natif. [Construction des cartes](../src/u2_standalone/vulkan_temple_renderer.cpp#L1517) · [Masque natif](../src/u2_standalone/shaders/temple.frag#L126)

### Validation et prochaine expérience

Sur le draw `55af766b` tracé en C40, le masque module un terme directionnel dont les constantes sont blanches et dont la direction pointe vers le haut. Le natif l’applique au terme solaire chaud avec `towardLight`. Il reste à relever les constantes du draw opaque qui couvre chaque zone de la statue pour chiffrer l’effet de cet écart de branchement. [Constantes C40](../scratch/c40_trace_55af766b.log) · [Application native](../src/u2_standalone/shaders/temple.frag#L167)

Le runner natif avec capture sur `menu-temple` a terminé à **1213/1213**, sortie **0**, avec le marqueur Vulkan `realtime frame=1`. Le SHA-256 de l’exécutable testé est `3dff174a205bd9ced90d417a388f4f87ff5b280cbe7e11b043c8597663777d03`. Audit documentaire, avec réemploi de la trace bb-probe et des lectures GPU C115j. [Journal](../out/test-runs/native-s2tu6zdt/runtime.log)

Pour isoler la cause, capturer au même flip bb-probe l’alpha juste après `#13`, le Z caméra, la couche, le poids de transition et les profondeurs effectivement comparées sur des voisinages du bras et du médaillon. Relever les mêmes surfaces et les deux cartes dans le natif, puis vérifier si la différence est déjà présente dans les profondeurs avant filtrage. Si les profondeurs divergent, remonter au draw qui écrit le texel pour comparer la projection, la géométrie et le test alpha. Si elles concordent après reprojection, comparer les biais et les poids du filtre. Le front sert de témoin pour l’éclairage hors masque d’ombre.

## Suite de l’audit — direction de projection

L’expérience teste si la direction utilisée pour projeter les ombres explique une partie de l’écart. Elle compare deux exécutions natives de `menu-temple` avec les mêmes meshes, les mêmes tailles de carte et le même calcul du biais. Seule la direction utilisée pour construire les matrices d’ombre change. Les images de profondeur caméra natives ont le même SHA-256 dans les deux exécutions. [Natif de base](../out/test-runs/native-tng9mwb7/runtime.log) · [Natif avec la direction de référence](../out/test-runs/native-qxls6f6a/runtime.log)

Dans `bb-probe`, la capture après le draw `f614041e` à la frame guest 828 fournit le Z caméra D32, les quatre couches D16 de 2048², la cible RGBA16F et les trois blocs de constantes. Le masque d’écriture vaut `0x8`, donc la passe écrit l’alpha seul. Les seuils de **cette frame** sont 5, 10, 22,5 et 40 m, avec une transition de 0,9 m. La reconstruction CPU de l’alpha à partir de ces entrées reproduit la sortie GPU sur quatre carrés de 9 × 9 pixels, avec une erreur absolue moyenne de 0,000066 et un maximum de 0,000514. [Capture bb-probe](../out/test-runs/hybrid-h3sz6khl/runtime.log) · [Calcul](../out/test-runs/shadow-c113/analyse.py)

Les trois lignes UVZ capturées et la base caméra donnent une direction vers la lumière proche de `(-0,00645, 0,99990, -0,01256)` dans les coordonnées du viewer. Le natif utilise `(-0,06290, 0,98274, -0,17395)` pour construire ses cartes. L’expérience reprojette les ombres natives selon la première direction, en conservant la direction utilisée pour l’éclairage des matériaux.

| Zone | Masque moyen bb-probe | Masque natif de base | Natif avec la direction bb-probe |
|---|---:|---:|---:|
| Front | 0,632 | 1,000 | 1,000 |
| Bras | 0,000 | 0,384 | 0,000 |
| Médaillon | 0,018 | 0,907–0,955 | 0,554–0,636 |
| Turquoise | 0,000 | 0,000 | 0,000 |

Les valeurs natives sont recalculées depuis les cartes D32. Les intervalles couvrent les bornes du biais shader sur chaque pixel, car le diagnostic ne lit pas `frontSunDot`. Au centre du bras, le texel indicatif est environ **9,88 m** devant le receveur dans `bb-probe`. Il passe de **0,42–0,98 m** dans les deux cartes natives à **9,76 m** après réorientation. La direction suffit donc à retrouver l’occlusion du bras sur ce carré. À atlas et projection bb-probe fixes, remplacer les poids du filtre par la moyenne uniforme la plus proche change le masque de **0,000** en moyenne absolue au bras et de **0,016** au médaillon. L’écart au médaillon reste largement présent après la rotation et le front conserve sa pleine visibilité en natif. [Mesures](../out/test-runs/shadow-c113/result.txt)

L’audit C115j avait relevé un bras partiellement éclairé dans `bb-probe`. La frame 828 montre un bras entièrement ombré et d’autres seuils de cascade, avec des caméras dont les profondeurs moyennes diffèrent de 7 mm au bras et 79 mm au médaillon sur les carrés. Les résultats de cette expérience valent pour le scénario capturé. Pour décider d’un changement durable, relever la direction et les couches sur plusieurs frames de la boucle titre et attribuer le texel du médaillon à son draw producteur sur les vues comparables.

Les captures sont des données de diagnostic locales. L’instrumentation a été retirée. Après reconstruction, le natif termine à **1213/1213** et l’hybride à **887 SelfTest**, **831 détours** et **1177/1177** assertions fonctionnelles. [Natif standard](../out/test-runs/native-d9kc4qxk/runtime.log) · [Hybride standard](../out/test-runs/hybrid-md1k0mj9/runtime.log)

## Suite de l’audit — stabilité multi-frame et attribution des draws (`f888`)

L’expérience teste deux hypothèses sur `bb-probe` : (1) si la direction de projection et les seuils de cascade varient sur la boucle titre, et (2) quel draw de la passe `#11` écrit les texels du médaillon et du bras sur la vue titre stabilisée. [Capture multi-frame](../out/test-runs/hybrid-_w8qpsae/runtime.log) · [Attribution f888](../out/test-runs/hybrid-j5y4a8ha/runtime.log) · [Script d’attribution](../out/test-runs/shadow-c113-mf/analyze_sdraws.py)

### Transition de caméra entre `f828` et `f848`

Sur 30 échantillons de `f614041e` entre les frames guest `762` et `1048`, `bb-probe` présente exactement deux régimes constants :

| Plage de frames | Seuils de cascade (m) | Limite (m) | Direction lumière en repère caméra |
|---|---|---:|---|
| `762`–`828` (pré-titre) | `[5,0 ; 10,0 ; 22,5 ; 40,0]` | `40,0` | `(+0,2230 ; -0,8668 ; +0,4461)` |
| `848`–`1048` (titre stabilisé) | `[2,5 ; 5,0 ; 11,25 ; 20,0]` | `20,0` | `(+0,1167 ; -0,9578 ; +0,2627)` |

Sur les frames stabilisées `888` et `948`, les profondeurs caméra mesurées aux quatre repères coïncident au millimètre avec `menu-camera-1` du natif (`front = 5,372 m`, `bras = 8,432 m`, `médaillon = 5,298 m`, `turquoise = 4,943 m`) et le masque GPU reproduit exactement `C115j` (`1,0000`, `0,7080`, `0,6328`, `0,0000`). L’écart de `9,86°` relevé à la frame `828` venait du mélange de la caméra pré-titre (`f828`) avec la matrice `menu-camera-1` stabilisée : il ne faut donc **pas** retenir la direction `(-0,00645, 0,99990, -0,01256)`.

En projetant les constantes `B2` de `f888` avec la base `menu-camera-1` (`75°` FOV), la direction réelle vers la lumière sur la vue titre stabilisée vaut **`(-0,10424 ; +0,98279 ; -0,15252)`** (étendues de profondeur `5,99 / 8,15 / 13,55 / 20,33 m`), contre `(-0,06290 ; +0,98274 ; -0,17395)` dans le natif : même élévation (`ΔY = 0,00005`) et seulement **`2,67°`** d’écart d’azimut dans le plan XZ.

### Attribution draw par draw de la passe `#11` sur `f888`

La passe `#11` soumet 43 draws (`5` en couche 0, `12` en couche 1, `16` en couche 2, `10` en couche 3), tous avec `vs = aab8a9a6`, `ps = 6ea82d46`, `cull = Back (2)`, `front = 0` et sans `depthBias` matériel (`bias = 0`).

| Repère (`f888`) | Couche | Texel `(x, y)` | `dz` (`sz - atlas`) | Draw producteur |
|---|---|---|---:|---|
| `front` (`5,372 m`, masque `1,000`) | L1 / L2 | `(695, 519)` / `(291, 1031)` | `+0,00020` / `+0,00047` | `draw#13` / `draw#27`, **`7707` indices** |
| `médaillon` centre (`5,298 m`, masque `0,633`) | L1 / L2 | `(712, 538)` / `(299, 1040)` | `-0,05268` / `+0,00220` | `draw#13` / `draw#27`, **`7707` indices** |
| `médaillon` bord supérieur (`up1` / `up2`) | L1 / L2 | `y-1`, `y-2` | `+0,0051..+0,0118` (`4`–`16 cm`) | `draw#13` / `draw#27`, **`7707` indices** |
| `turquoise` (`4,943 m`, masque `0,000`) | L1 | `(726, 502)` | `+0,29745` | `draw#13`, **`7707` indices** (écrase `draw#11`, `1143` indices) |
| `bras` centre (`8,432 m`, masque `0,708`) | L2 | `(731, 939)` | `+0,00126` | `draw#19`, **`8787` indices** |
| `bras` bord supérieur (`up1` / `up2`) | L2 | `(731, 938)` / `(731, 937)` | `+0,7329` (`~9,9 m`) | `draw#18`, **`672` indices** |

Sur la vue titre stabilisée, l’ombre du médaillon n’est donc pas un occludeur distant de 38 cm mais un **bord d’auto-ombrage local** (`4`–`16 cm`) produit par le même mesh statue (`7707` indices) dans les deux cascades `L1`/`L2` (transition `0,331`), et le bras se trouve à un texel du bord de l’ombre portée par le draw `672` indices. À l’inverse, la passe d’ombres native utilise actuellement `VK_CULL_MODE_NONE`, un `depthBias` matériel (`1,5` constant, `2,0` pente), une étendue de profondeur proche plus large (`36 m` vs `8,15`/`13,55 m`) et un azimut décalé de `2,67°`.

### Prochaine expérience

Tester sur le natif, à géométrie et caméra identiques, l’effet isolé du retrait du `depthBias` matériel + passage en `VK_CULL_MODE_BACK_BIT` (puis de l’azimut `(-0,10424 ; +0,98279 ; -0,15252)` et d’une étendue proche resserrée) sur les quatre repères de `f888`, en comparant aussi le rendu final (framebuffer) avant tout changement permanent.

L’instrumentation temporaire a été retirée et `bb-probe` reconstruit et validé (`887` SelfTest, `831` détours, `1177/1177` assertions fonctionnelles, `[PASS]`). [Hybride standard](../out/test-runs/hybrid-zucntpfe/runtime.log)

## Ablation native (A/B/C/D) et alignement de la passe d’ombres

L’ablation compare quatre configurations natives sur `menu-temple` contre le masque GPU de `bb-probe` à la frame stabilisée `888` ([Script de comparaison](../out/test-runs/shadow-c113-ablation/compare_ablation.py)) :

| Config | `front` 9×9 (réf. `0,988`) | `bras` 9×9 (réf. `0,617`) | `médaillon` 9×9 (réf. `0,529`) | `turquoise` 9×9 (réf. `0,000`) | RGB 5×5 `front` / `médaillon` |
|---|---|---|---|---|---|
| **A** baseline (`cull=NONE`, `depthBias=ON`) | `[1,000 ; 1,000]` (`dz=-0,144 m`) | `[0,384 ; 0,384]` | `[0,907 ; 0,955]` | `[0,000 ; 0,000]` | `(209,238,222)` / `(103,86,39)` |
| **B** `nobias` + `VK_CULL_MODE_BACK_BIT` | `[0,667 ; 1,000]` (`dz=+0,001 m`) | `[0,252 ; 0,381]` | **`[0,502 ; 0,635]`** | `[0,000 ; 0,000]` | `(199,233,214)` / `(98,81,37)` |
| **C** B + azimut `f888` (`2,67°`) | `[0,667 ; 1,000]` | **`[0,556 ; 0,889]`** | `[0,536 ; 0,686]` | `[0,000 ; 0,000]` | `(203,234,217)` / `(99,82,37)` |
| **D** C + `D_near = 8 m` | `[0,667 ; 1,000]` | `[0,556 ; 0,889]` | **`[0,498 ; 0,571]`** | `[0,000 ; 0,000]` | `(194,230,211)` / `(98,81,37)` |

### Modification appliquée et validation

- **Retenu** : la configuration **B** (`sraster.cullMode = VK_CULL_MODE_BACK_BIT; sraster.depthBiasEnable = VK_FALSE;`) dans [`src/u2_standalone/vulkan_temple_renderer.cpp`](../src/u2_standalone/vulkan_temple_renderer.cpp#L756), directement prouvée par les 43 draws de la passe `#11` de `bb-probe` (`cull = Back`, `bias = 0`), sans constante magique propre à `menu-temple`. L’azimut `f888` n’est pas codé en dur tant que sa source dans le pak/runtime n’est pas identifiée.
- **Validation** : `git diff --check` OK ; `uncharted2-native.exe` reconstruit et validé à **1213/1213** assertions, sortie `0` ([Journal](../out/test-runs/native-fdyhggyh/runtime.log)).
- **Preuve visuelle réelle** : [`c113b-menu-root.png`](preuves_avancement/2026-11-29/c113b-menu-root.png) (`1920×1080`, galerie autonome [`preuves_avancement.html#c113b-menu-root`](preuves_avancement/2026-11-29/preuves_avancement.html#c113b-menu-root), zéro acné d’ombre sur la statue et le feuillage).

### Conclusion et prochaine expérience

Même lorsque le masque d’ombre natif recoupe `bb-probe f888` sur les quatre repères (B/C/D), le front (`194–209` vs `161` hybride), le médaillon (`98` vs `43` hybride, alors que `N·L = 0,004`) et le bras (`90–146` vs `72` hybride) restent nettement plus lumineux que la référence hybride. L’écart résiduel de luminosité de la statue ne vient donc plus du masque d’ombre mais du **shading/IBL/spéculaire** ou du **post-traitement/exposition**.

### Test falsifié : suppression totale de `shSpec`

Dans `scratch/c115i_bbprobe_lighting.log`, les 8 draws `55af766b` (`#600`–`#607`) ont `fd[122] = 1` et `fd[118] = 0`, ce qui annule le terme `_880` (`shSpec`) dans `55af766b.glsl`. Le retrait pur et simple de `shSpec` dans `temple.frag` améliore les 14 zones (**MAE `26,53 → 23,37`**, `Médaillon` `(114,95,44) → (72,57,23)` vs `(45,40,22)`), mais **régresse les 7 points d’audit (`32,90 → 34,75`)** en assombrissant trop les zones à l’ombre (`Pierre turquoise` `(18,47,32) → (8,21,15)` vs `(21,40,31)`, `Reflet cuivre` `(43,31,14) → (17,12,6)` vs `(36,31,18)`) et casse l’assertion `u2_engine_tests.cpp:2366`. Modification retirée et retour validé à **1213/1213**, sortie `0` ([Journal](../out/test-runs/native-0s0m3yuf/runtime.log)).

Prochaine expérience : identifier sur `bb-probe f888` quel pixel shader et quelles constantes exactes (SH, spéculaire directionnel `N·H_sh` ou cubemap) rendent les pixels `Médaillon`, `Reflet cuivre` et `Pierre turquoise` dans la passe `#21`.

### Attribution passe `#21` sur `bb-probe f888`

L’instrumentation bornée de la passe `#21` sur `f888` ([Capture](../out/test-runs/hybrid-g14stpgq/runtime.log)) attribue les 5 repères de la statue aux deux mêmes draws que la passe d’ombres (`vs = 50411a0b`, `ps = 55af766b`), avec un flatbuffer SRT `fd[104..136]` identique :

| Repère (`f888`) | Draw `#21` | `vs` / `ps` | `indices` | Radiance HDR `color0` (`0x1135ab0000`) |
|---|---|---|---:|---|
| `bras` (`595, 842`) | `draw=26` | `50411a0b` / `55af766b` | `8787` | `(0,5088 ; 0,2996 ; 0,0895)` |
| `front` (`211, 453`) | `draw=31` | `50411a0b` / `55af766b` | `7707` | `(9,5391 ; 7,2188 ; 3,7598)` |
| `médaillon` (`230, 529`) | `draw=31` | `50411a0b` / `55af766b` | `7707` | `(0,1125 ; 0,0823 ; 0,0370)` |
| `turquoise` (`153, 972`) | `draw=31` | `50411a0b` / `55af766b` | `7707` | `(0,0816 ; 0,4058 ; 0,2411)` |
| `cuivre` (`288, 680`) | `draw=31` | `50411a0b` / `55af766b` | `7707` | `(0,2345 ; 0,1578 ; 0,0681)` |

Les deux draws confirment `fd[104..106] = (89,139 ; 69,8635 ; 46,2246)`, `fd[108..110] = (0,06432 ; -1 ; 0,17663)`, `fd[118] = 0`, `fd[122] = 1`, `fd[123] = 1`, `fd[125] = 0,5` et `fd[126..127] = (-0,2 ; 4,0)`. Le terme spéculaire d’environnement `_880` est donc **strictement nul** sur les 5 repères : toute la radiance de `turquoise` (`0,0816 ; 0,4058 ; 0,2411`) et `cuivre` (`0,2345 ; 0,1578 ; 0,0681`) dans `bb-probe` provient du terme diffus SH de `55af766b.glsl` (`10,0 * attr3 * attr4 * clamp(dot(n, dir), 0, 1)²`, lignes 198–212), calculé par le vertex shader `50411a0b` (et non d’un `shSpec` omnidirectionnel).

Prochaine expérience : inspecter le vertex shader `50411a0b` (et les valeurs d’irradiance SH produites par `evalShIrradiance` dans le natif sur `turquoise`, `cuivre` et `médaillon`) pour identifier pourquoi le diffus SH natif est ~2–3× plus faible sur les zones à l’ombre de la statue alors que `médaillon` reste trop lumineux.

### Analyse de `vs = 50411a0b` et des flux vertex de la statue dans `menu-temple.pak`

La lecture de [`scratch/c40_shaders/50411a0b.glsl`](../scratch/c40_shaders/50411a0b.glsl) et le relevé des descripteurs de flux de `menu-temple.Prototype0.Submesh4` (`bras`, `8787` indices) et `Submesh14` (`front`/`médaillon`/`turquoise`/`cuivre`, `7707` indices) ([Journal](../out/test-runs/native-thu36ojt/runtime.log)) établissent deux faits structurants :

1. **Matériau 2 couches `blend-color-bump-specular.fx` piloté par sommet (`id=4`)** : les deux sous-meshes statue possèdent 5 flux statiques dans `menu-temple.pak` : `id=0` (positions `float3`), `id=1` (UV `half2`), `id=2` (normales `half4`, `[-1, 1]`), `id=3` (tangentes `half4`, `[-1, 1]`) et **`id=4` (`0x0a080004`, `half4` dans `[0, 1]`)**. Dans `50411a0b.glsl` (lignes 333, 364), `ssbo_4.x` (`id=4`) alimente `out_attr7.x = pow(vtxBlend, fd[68])`, puis `55af766b.glsl` (lignes 150–155, 213–215) calcule `blendW = clamp((blendMask.g - ((1 + 2·s)·vtxBlend - 2·s)) / (2·s), 0, 1)` avec `s = fd[119] = 0,23`. Aujourd’hui, `geometry_preview.cpp` ignore `id=4` et `temple.frag` applique un offset uniforme sur tout le mesh.
2. **Éclairage baké par sommet (hors sondes SH)** : `50411a0b.glsl` lit trois flux d’éclairage par sommet (`ssbo_3` direction dominante `half4`, `ssbo_5` couleur + ombre bakée `half4`, `ssbo_6` radiance par sommet `float4` × `0,1` → `out_attr3`) qui ne font pas partie des 5 flux géométriques et alimentent directement `10,0 * attr3 * attr4 * clamp(dot(n, dir), 0, 1)²` dans `55af766b.glsl` (avec `_880 = 0`, aucun `shSpec`).

Prochaines étapes atomiques :
1. Décoder le flux `id=4` (`0x0a080004`) dans `geometry_preview.{h,cpp}` et l’utiliser dans `temple.vert`/`temple.frag` pour la loi exacte `blend-color-bump-specular.fx` de `55af766b.glsl`.
2. Localiser les flux d’éclairage baké par sommet (`ssbo_3`, `ssbo_5`, `ssbo_6`) dans `menu-temple.pak` afin de remplacer l’approximation SH/`shSpec` sur la géométrie statique.

### Implémentation C113c — Mélange 2 couches par sommet (`id=4`)

- **Code** : décodage optionnel de `id=4` (`0x0a080004`, `R16G16B16A16Float`, stride 8) dans [`geometry_preview.h`](../src/u2_engine/ndlib/render/ngen/geometry_preview.h) / [`geometry_preview.cpp`](../src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) ; transport dans `TempleVertex::sh[0].w` (`0` si absent, `1 + clamp(vtxBlend, 0, 1)` si présent) via [`vulkan_temple_renderer.h`](../src/u2_standalone/vulkan_temple_renderer.h) → `worldPosition.w` dans [`temple.vert`](../src/u2_standalone/shaders/temple.vert) et loi `55af766b.glsl` (`blendW = 1 - clamp((blendMask.g - ((1 + 2·s)·vtxBlend - 2·s)) / (2·s), 0, 1)`) dans [`temple.frag`](../src/u2_standalone/shaders/temple.frag) (`.inc` recompilés) ; assertion fonctionnelle ajoutée dans [`u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp).
- **Mesures contre la référence hybride** :
  - **14 zones** : MAE **26,53 → 22,61** (`Bras doré` `(93,71,38) → (68,51,29)` vs `(64,52,29)`, `Médaillon` `(114,95,44) → (70,57,24)` vs `(45,40,22)`, `Front` `(166,197,167) → (159,190,161)` vs `(134,165,147)`).
  - **7 points d’audit** : `32,90 → 33,17` (`Pierre turquoise` `(16,39,27)` vs `(21,40,31)`, `Reflet cuivre` `(48,34,16)` vs `(36,31,18)`).
- **Validation** : `git diff --check` OK ; natif **1214/1214**, sortie `0` ([Journal natif](../out/test-runs/native-45tj0tsx/runtime.log)) ; hybride **887 SelfTest**, **831 détours**, **1177/1177** (`[PASS]`, [Journal hybride](../out/test-runs/hybrid-yfbt5oe5/runtime.log)).
- **Preuve visuelle réelle** : [`c113c-menu-root.png`](preuves_avancement/2026-11-29/c113c-menu-root.png) · [Galerie autonome](preuves_avancement/2026-11-29/preuves_avancement.html#c113c-menu-root).
- **Suite** : étape 2 (localiser les flux d’éclairage baké par sommet `ssbo_3`/`ssbo_5`/`ssbo_6` dans `menu-temple.pak`).

### Capture des buffers `vs = 50411a0b` sur `bb-probe f888` (`draw=31`, `Submesh14`)

La sonde bornée sur `vs = 50411a0b` (`idx = 7707`, [Journal](../out/test-runs/hybrid-m8qqs3al/runtime.log)) identifie les 6 buffers vertex et les constantes SRT (`fd[50] = 6,99962`, `fd[68] = 0,9`) :

| Buffer VS | Adresse guest | Taille / stride | Contenu identifié |
|---|---|---:|---|
| `buf[0]` (`ssbo_2`) | `0x119ff9b900` | `28176` / `12` | `id=0` positions (`2348 × float3`) |
| `buf[1]` (`ssbo_3`) | `0x119ffa4d00` | `18784` / `8` | `id=2` normales (`2348 × half4`) |
| `buf[2]` (`ssbo_4`) | `0x119ffae100` | `18784` / `8` | `id=4` poids de mélange par sommet (`2348 × half4`, `pow(vtxBlend, 0,9)`) |
| **`buf[3]` (`ssbo_5`)** | **`0x11a000f000`** | **`18784` / `8`** | **Éclairage baké par sommet (`2348 × half4` = `RGB` + ombre bakée), situé à `+0x73700` de `buf[0]` dans la même page PAK !** |
| `buf[4]` (`ssbo_6`) | `0x119fcd8e00` | `1048560` / `16` | Constant `(1,0 ; 1,0 ; 1,0 ; 1,0)` (`0x3f800000`) |
| `buf[5]` (`ssbo_7`) | `0x119ffa2800` | `9392` / `4` | `id=1` UV (`2348 × half2`) |

Le terme diffus indirect de `55af766b.glsl` sur la statue se réduit donc exactement à **`6,99962 * buf3.rgb * clamp(dot(mapped_normal, vertex_normal), 0, 1)²`** (avec `buf3.w` comme ombre bakée au-delà de 20 m, et `_880 = 0` sans `shSpec`).

Prochaine expérience : localiser le pointeur vers `buf[3]` (`+0x73700` depuis `Submesh14` positions) dans `GEOMETRY_1` (`MeshDesc`) ou `LIGHT_TABLE_1` de `menu-temple.pak`, puis le décoder dans le natif.

### Inspection de `MeshDesc+0x2C/+0x38` et recherche dans les PAKs

- Dans `GEOMETRY_1` (`Submesh14`, `7707` indices, [Journal](../out/test-runs/native-v_w27ko_/runtime.log)), `MeshDesc+0x2C` déclare **3 flux supplémentaires** à `MeshDesc+0x38` : `extra[0]` (`def0 = 0x0a080008`, `id = 8`, `stride = 8`, `18784` B = `2348 × half4`, **rempli de zéros** sur disque dans `menu-temple.pak`), `extra[1]` (`id = 255`, `28176` B) et `extra[2]` (`id = 5`, `9392` B).
- Les octets de `buf[3]` (`0x11a000f000`, `18784` B) ne figurent pas en clair dans `menu-temple.pak` (alors que `buf[0]` positions y est bien en clair à `0x1ca2d0`), ni dans `menu-temple-ingame10.pak`, ni dans aucun `*menu*.pak` (testé en `half4`, `u16`, `RGB10A2`, `RGBA8`). Chaque composante `half` de `buf[3]` est un multiple exact de `1 / 512` (`13/512`, `38/512`, `151/512`…), multiplié ensuite par `fd[50] = 6,99962`.
- **Conclusion** : `extra[0]` (`id=8`) est le slot d’éclairage par sommet, mais son contenu (`buf[3]`) est produit ou décompressé au login/runtime par le moteur PS4 (non stocké brut dans `menu-temple.pak`).
- **Prochaine expérience** : identifier dans `eboot.elf` / `bb-probe` la fonction PS4 qui remplit le buffer `id=8` (`buf[3]`) lors du login de `menu-temple` (ou à partir de `LIGHT_TABLE_1` / `SH`).

### Localisation exacte de `buf[3]` dans la table d’instances `GEOMETRY_1` (`menu-temple.pak`)

En corrigeant l’ordre petit-boutiste de la signature `buf[3]` (`0x26802680, 0x00002300, 0x2cc02bc0, 0x00002d00`), les octets exacts de `buf[3]` sont bien présents **en clair en `half4`** dans `menu-temple.pak` à l’offset fichier `0xd7310` (`page0 + 0xcf090`). La chaîne complète de pointeurs depuis l’en-tête `GEOMETRY_1` (`page0 + 0x1e80e0`) est établie :

- `meta + 0x48` : `uint32 num_instances` (`1`) ; `meta + 0x50` : `uint64* instance_ptrs` → `0x1e6540`
- `inst + 0x20` : `uint32 num_submeshes` (`13`) ; `inst + 0x30` : `SubmeshInstance*` (`0x1e6100`, stride `0x50`, un enregistrement par sous-mesh de `menu-temple`)
- `SubmeshInstance[i]` : `+0x00` nom du sous-mesh (`menu-temple.Prototype0.Submesh14`), `+0x10` `num_streams` (`3`), `+0x18` `StreamDesc*` (`24` B chacun) contenant **`def0 = 0x0a080008` (`id = 8`, `R16G16B16A16Float`, stride `8`)**, pointant directement sur les `2348 × half4` de `buf[3]` (`RGB` baké + ombre bakée `W`).

Dans `MeshDesc` (prototype partagé), `extra[0]` (`id=8`) est à zéro ; c’est l’enregistrement **d’instance** (`meta+0x48/+0x50` → `SubmeshInstance`) qui porte le flux d’éclairage baké réel de chacun des 13 sous-meshes.

**Prochaine étape** : décoder ce flux d’instance `0x0a080008` dans `geometry_preview.{h,cpp}` (avec test unitaire dans `u2_engine_tests.cpp`) et l’appliquer dans `temple.vert`/`temple.frag` selon la loi exacte `55af766b.glsl` (`scale * baked.rgb * clamp(dot(mapped_normal, vertex_normal), 0, 1)²`, sans `shSpec` sur les meshes dotés d’un flux baké).
