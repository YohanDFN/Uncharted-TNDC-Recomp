# C33 étape 1 — trace des god rays PS 0x1316fb95

Clôture UTC : 2026-11-14T23:39:42.648724+00:00. Branche `dev-native`, HEAD `98aa945a4560810b3702189dcfbd338d8b091a10`. Aucun commit effectué.

## Hypothèse et résultat

Hypothèse falsifiable : dans la frame menu-temple `Flip 828 → 829`, le couple VS `0x20e80630` / PS `0x1316fb95` expose 24 quads à six indices, dont les attributs et constantes sont accessibles par les descripteurs résolus ; le mip0 de `fs_img1` peut être copié sans écriture guest.

Confirmé pour les 24 draws bornés : `draw_idx=0..23`, ordres globaux **84..107**, au sein de **142 draws**. Chaque draw : indices uint16 `0,1,2,0,2,3`, `num_indices=6`, quatre sommets uniques, `first_vertex=0`, `index_offset=0`, blend activé One/One, `depth_write=0`. Soit **144 indices et 96 enregistrements de sommets**. La clôture est observée au Flip 829. Le plafond empêche toute capture supplémentaire ; l'inventaire exhaustif C31 reste la preuve du nombre total de draws de ce couple.

Preuves : [trace complète](../scratch/c33_godrays.log), [dump mip0](../scratch/c33_img1.bin), [analyse structurée](../scratch/c33-analysis.json), [validateur](../scratch/c33_analyze.py), [patch temporaire retiré](../scratch/c33-diagnostic.patch), [intégrité](../scratch/c33-sha256.json). Références réutilisées : [C28](C28_ECD20BDD_GEOMETRY.md), [C31](C31_FULL_FRAME_SHADERS.md), GLSL VS/PS déjà fournis sous `scratch/c32_ps/`. Aucune redécompilation.

## Lectures et disposition des sommets

La source réelle de ce checkout est `gpu/shadps4/video_core/renderer_vulkan/vk_rasterizer.cpp` ; le chemin `gpu/src/vulkan/vk_rasterizer.cpp` n'existe pas. Instrumentation au hook DrawRecord, condition PS + frame 828, compteur maximal 24, sérialisation avec le hook OnGuestFlip et fermeture du fichier après chaque draw. Aucun code temporaire dans `src/`.

Le helper C28 est réutilisé : type d'index, plage guest 40 bits, alignement, VMA `ClampRangeSize`, mapping GPU et longueur de `ReadProcessMemory` vérifiés. Copie immédiatement consommée, sans pointeur conservé, sans écriture guest ni changement de protection. Les lectures d'images sont plafonnées à 16 Mio ; les lectures de sommets sont en outre bornées par les V# (96 octets, quatre records, stride 24, sans swizzle). Tous les sommets donnent `readable=1,1,1` et tous les index buffers `readable=1`. Les bits half sont enregistrés puis reconvertis indépendamment par Python `<e>`.

L'ordre physique observé est **position à +0, UV à +12, attr1 à +16**, dans un record de 24 octets. Il ne faut pas déduire l'ordre physique de la liste des attributs dans le cadrage. Les ressources VS non spéciales 0/1/2 pointent respectivement vers position/attr1/UV : sharp offsets `[16..19]`, `[24..27]`, `[20..23]`. Au draw 0, bases `0x101e11e9c0`, `0x101e11e9d0`, `0x101e11e9cc`. Cet ordre correspond aux bindings SSBO 2/3/4 du GLSL et à l'itération de `EmitContext::DefineBuffers`. Aucun offset guest déduit du seul nom.

Les UV sont identiques sur tous les quads : sommets 0/1/2/3 = `(0,1)`, `(0,0)`, `(1,0)`, `(1,1)`. Chaque quad utilise donc toute la texture, sans cellule d'atlas observée. `attr1` est constant aux quatre sommets de chaque draw. RGB : draws 0..11 `(1,0.896972656,0.79296875)` ; draws 12..23 `(1,0.896972656,0.720703125)`. Le quatrième composant varie par draw et dépasse parfois 1 : il s'agit d'un facteur shader, pas d'une opacité déjà clampée.

## Géométrie et structure spatiale

Les trois lignes de la transformation VS `[37..48]` forment ici une matrice affine identité 3×4 : les positions d'entrée et les positions intermédiaires `q=out_attr2.xyz` coïncident. On peut les conserver dans le même repère temple pour une reproduction ultérieure. Cela n'identifie pas encore le propriétaire original du mesh ni une convention d'axes du viewer.

Bornes de tous les sommets dans ce repère : X `[-79.8891296,-69.8792267]`, Y `[19.783556,41.0904999]`, Z `[-32.8176575,-11.3339272]`. Les quads 0..3 et 14..17 ont une largeur de 8,5 ; les seize autres sont plus étroits (environ 0,488 à 1,524). Longueurs des côtés 0→1 : environ 9,61 à 16,93. Les centres voisins 4/5, 6/7, 8/9, 10/11, 12/13, 18/19, 20/21 et 22/23 suggèrent des couches associées. Cette proximité est une observation ; le nombre d'objets/faisceaux logiques ne se déduit pas avec certitude du seul nombre de draws. Ce sont 24 quads soumis séparément, pas une preuve de 24 objets instanciés indépendants.

Centres = moyenne des quatre positions ; largeur = distance 0→3 ; longueur = distance 0→1. Mesures en unités du repère capturé.

| Draw / ordre | Centre q | Largeur | Longueur | attr1.w |
|---|---|---:|---:|---:|
| 0 / 84 | -74.9606285, 32.53051, -18.6803455 | 8.5 | 15.9409 | 0.0999755859 |
| 1 / 85 | -74.9176483, 31.4347382, -16.4892969 | 8.5 | 16.9273 | 0.0999755859 |
| 2 / 86 | -73.7302513, 31.9350939, -17.597559 | 8.5 | 16.7429 | 0.0999755859 |
| 3 / 87 | -76.1743889, 32.3212395, -17.4940913 | 8.5 | 15.5204 | 0.0552368164 |
| 4 / 88 | -72.7360153, 33.1752586, -18.2795267 | 0.675608 | 10.6942 | 0.921875 |
| 5 / 89 | -72.7378197, 33.1934738, -18.2760343 | 0.833686 | 10.6571 | 0.673828125 |
| 6 / 90 | -74.2437019, 31.3946943, -19.236414 | 0.75697 | 10.2667 | 0.595703125 |
| 7 / 91 | -74.2689247, 31.6598644, -19.1654148 | 0.814495 | 9.71535 | 0.421875 |
| 8 / 92 | -74.9709244, 32.2554894, -19.5645733 | 0.666777 | 9.6107 | 0.690917969 |
| 9 / 93 | -74.9011879, 31.5039596, -19.7619229 | 0.708512 | 11.1709 | 0.604980469 |
| 10 / 94 | -76.1087646, 31.3424807, -19.1818256 | 0.687626 | 10.5108 | 1.12597656 |
| 11 / 95 | -76.0724678, 30.9143581, -19.2907371 | 0.927389 | 11.3973 | 0.753417969 |
| 12 / 96 | -73.4739494, 31.6673222, -24.6385984 | 0.549038 | 11.847 | 0.782226562 |
| 13 / 97 | -73.5036697, 31.9154511, -24.5694484 | 0.488142 | 11.3286 | 1.24707031 |
| 14 / 98 | -74.8459206, 28.2765246, -27.973854 | 8.5 | 16.8174 | 0.134277344 |
| 15 / 99 | -74.923603, 28.5130119, -25.425827 | 8.5 | 15.0348 | 0.599609375 |
| 16 / 100 | -73.7001038, 28.6146965, -26.6409111 | 8.5 | 15.679 | 0.599609375 |
| 17 / 101 | -76.0916214, 28.4198675, -26.6931162 | 8.5 | 15.664 | 0.599609375 |
| 18 / 102 | -75.802887, 29.7109451, -25.3552522 | 1.52431 | 11.4554 | 0.463623047 |
| 19 / 103 | -75.7872696, 29.5505524, -25.3979883 | 1.0263 | 11.7888 | 0.363525391 |
| 20 / 104 | -75.0920677, 29.8149052, -25.9547835 | 1.16658 | 11.1309 | 0.79296875 |
| 21 / 105 | -75.1432952, 30.3626461, -25.8108711 | 0.746236 | 9.99367 | 0.516601562 |
| 22 / 106 | -74.425869, 29.9735947, -26.8158074 | 1.22212 | 10.5221 | 0.632324219 |
| 23 / 107 | -74.4413071, 30.1126251, -26.7792187 | 1.16729 | 10.233 | 0.573242188 |

Positions des quatre sommets de chaque quad (local = q dans cette frame) ; UV et RGB décrits ci-dessus, `attr1.w` dans le tableau précédent. Les valeurs exactes et bits half sont dans la trace.

| Draw | Sommet 0 | Sommet 1 | Sommet 2 | Sommet 3 |
|---|---|---|---|---|
| 0 | -79.889122, 39.8422775, -16.721159 | -78.4997864, 24.5031586, -20.8312702 | -70.032135, 25.2187424, -20.6395321 | -71.4214706, 40.5578613, -16.5294209 |
| 1 | -79.8891296, 39.2211113, -14.4029408 | -78.4138184, 22.9327812, -18.7673931 | -69.946167, 23.648365, -18.5756531 | -71.4214783, 39.9366951, -14.2112007 |
| 2 | -74.4598694, 38.8905334, -11.3339272 | -73.0006332, 22.7796879, -15.6508217 | -73.0006332, 24.9796543, -23.8611908 | -74.4598694, 41.0904999, -19.5442963 |
| 3 | -76.8507309, 38.688488, -11.3880653 | -75.4980469, 23.7540245, -15.3897486 | -75.4980469, 25.9539909, -23.6001167 | -76.8507309, 40.8884544, -19.5984344 |
| 4 | -73.5387497, 38.2920532, -16.9084835 | -72.6063156, 28.001564, -19.6658173 | -71.9332809, 28.0584641, -19.6505699 | -72.865715, 38.3489532, -16.8932362 |
| 5 | -73.20224, 38.4284897, -17.3034725 | -72.2734146, 28.1744308, -20.0538216 | -72.2733994, 27.9584579, -19.2485962 | -73.2022247, 38.2125168, -16.4982471 |
| 6 | -74.3152618, 36.3660965, -17.9043293 | -73.4180679, 26.4871883, -20.5513783 | -74.172142, 26.4232922, -20.5684986 | -75.0693359, 36.3022003, -17.9214497 |
| 7 | -74.6922989, 36.2287407, -17.5195198 | -73.8455505, 26.8801727, -20.0245705 | -73.8455505, 27.0909882, -20.8113098 | -74.6922989, 36.4395561, -18.3062592 |
| 8 | -75.7201233, 36.851635, -18.3330364 | -74.8859863, 27.6034431, -20.8110867 | -74.2217255, 27.6593437, -20.7961102 | -75.0558624, 36.9075356, -18.3180599 |
| 9 | -75.38797, 36.971035, -18.6677971 | -74.41436, 26.2197838, -21.5405464 | -74.4144058, 26.0368843, -20.8560486 | -75.3880157, 36.7881355, -17.9832993 |
| 10 | -76.2266464, 36.4284058, -17.8190536 | -75.3059006, 26.3147373, -20.529007 | -75.9908829, 26.2565556, -20.5445976 | -76.9116287, 36.370224, -17.8346443 |
| 11 | -76.5690994, 36.5188904, -18.2748604 | -75.5757599, 25.5489769, -21.2026367 | -75.5758362, 25.3098259, -20.3066139 | -76.5691757, 36.2797394, -17.3788376 |
| 12 | -73.7238998, 37.3900185, -23.1052036 | -72.6771088, 25.9914856, -26.1594353 | -73.223999, 25.9446259, -26.1719933 | -74.2707901, 37.3431587, -23.1177616 |
| 13 | -73.9973526, 37.303524, -22.8757 | -73.0100021, 26.4012489, -25.7916317 | -73.0099869, 26.5273781, -26.2631969 | -73.9973373, 37.4296532, -23.3472652 |
| 14 | -79.8126144, 36.0100098, -25.9016685 | -78.3468781, 19.8274555, -30.2377777 | -69.8792267, 20.5430393, -30.0460396 | -71.3449631, 36.7255936, -25.7099304 |
| 15 | -79.8126144, 35.3888474, -23.5834484 | -78.502243, 20.9215927, -27.4599438 | -70.0345917, 21.6371765, -27.2682056 | -71.3449631, 36.1044312, -23.3917103 |
| 16 | -74.3833618, 35.0582657, -20.5144348 | -73.0168457, 19.9711609, -24.5570183 | -73.0168457, 22.1711273, -32.7673874 | -74.3833618, 37.2582321, -28.7248039 |
| 17 | -76.7742233, 34.8562126, -20.5685749 | -75.4090195, 19.783556, -24.6072884 | -75.4090195, 21.9835224, -32.8176575 | -76.7742233, 37.056179, -28.778944 |
| 18 | -75.5417328, 35.2865372, -23.8612747 | -74.5455017, 24.2633972, -26.8149204 | -76.0640411, 24.1353531, -26.8492298 | -77.0602722, 35.158493, -23.8955841 |
| 19 | -76.3010025, 35.3553085, -24.3740997 | -75.2735367, 24.0113831, -27.4132175 | -75.2735367, 23.7457962, -26.4218769 | -76.3010025, 35.0897217, -23.3827591 |
| 20 | -76.1598511, 35.1208611, -24.5330544 | -75.1863937, 24.4104004, -27.4029179 | -74.0242844, 24.5089493, -27.3765125 | -74.9977417, 35.2194099, -24.506649 |
| 21 | -75.5788116, 35.2669029, -24.8802032 | -74.7078094, 25.6519241, -27.4622421 | -74.7077789, 25.4583893, -26.741539 | -75.5787811, 35.0733681, -24.1595001 |
| 22 | -75.4959412, 34.9840431, -25.473259 | -74.573204, 24.859623, -28.1860924 | -73.3557968, 24.9631462, -28.1583557 | -74.2785339, 35.0875664, -25.4455223 |
| 23 | -74.8872452, 35.1869354, -26.0231304 | -73.9953842, 25.3405762, -28.6627865 | -73.995369, 25.0383148, -27.5353069 | -74.8872299, 34.8846741, -24.8956509 |

## Constantes VS et placement caméra

**Aucune différence de bits VS `[36..85]` entre les 24 draws**. Le placement par draw réside donc ici dans les positions des sommets, pas dans une matrice par instance différente. Groupement ci-dessous selon les expressions effectives du GLSL, sans transposition implicite du viewer.

`q = M * (position,1)`, VS `[37..48]` :

| x | y | z | translation |
|---|---|---|---|
| 1 | 0 | 0 | 0 |
| 0 | 1 | 0 | 0 |
| 0 | 0 | 1 | 0 |

`c = V * (q,1)`, VS `[54..69]` :

| x | y | z | translation |
|---|---|---|---|
| 0.889487982 | 0 | -0.456958413 | 56.1831169 |
| -0.195780903 | 0.903568566 | -0.38109535 | -50.9424477 |
| 0.412893295 | 0.428443491 | 0.803713381 | 44.6532555 |
| 0 | 0 | 0 | 1 |

`clip = P * c`, VS `[70..85]` :

| cx | cy | cz | cw |
|---|---|---|---|
| -1.3032254 | 0 | -0 | 0 |
| 0 | 2.31684518 | 0 | 0 |
| 0 | 0 | 1.00004804 | -0.240011528 |
| 0 | 0 | 1 | 0 |

Ces deux dernières matrices ont la structure vue/projection et relient directement le repère temple au clip. Par exemple, le sommet 0 du draw 0 devient environ `c=(-7.23642270,7.07090227,15.29871786,1)`. Le validateur conserve aussi `camera` et `clip` pour les 96 sommets ; ses calculs Python servent de lecture algébrique du GLSL, sans prétendre reproduire son arrondi GPU exact. Certaines parties des grands quads passent derrière le plan caméra ; leur visibilité finale relève du clipping et du test profondeur/PS, pas de leur seule boîte englobante.

| Indices VS | Valeurs | Usage algébrique observé |
|---|---|---|
| 36 | 12.5066671 | Temps/phase multiplié par [51..53], puis fract ; signification moteur non établie |
| 49 | 0.5 | out_attr6.z, facteur de profondeur douce |
| 50 | 0.349999994 | Échelle spatiale et demi-épaisseur du champ échantillonné |
| 51,52,53 | 0, 0.075000003, 0 | Vitesses/phase spatiale avant fract |

Le shader normalise `d=VS[62..64]`, puis fournit `abs(d)` en attr5 ; `attr3=0.5*VS[50]*abs(d)`, `attr4=VS[50]*q+fract(VS[36]*VS[51..53])`. Il conserve `q.xyz` et `clip.w` en attr2. Cela établit le lien avec la caméra et l'échantillonnage volumétrique sans inventer d'orientation ou d'unité du viewer.

## Constantes PS

**Aucune différence de bits PS entre les draws**. Divergence avec le cadrage : le GLSL existant lit aussi **[58..59]**, capturés en complément de [42..57].

| Index | Bits | Float |
|---|---|---:|
| 42 | `00000000` | 0 |
| 43 | `00000000` | 0 |
| 44 | `3a888889` | 0.00104166672 |
| 45 | `3af2b9d6` | 0.00185185182 |
| 46 | `3f800193` | 1.00004804 |
| 47 | `be75c595` | -0.240011528 |
| 48 | `00000000` | 0 |
| 49 | `00000000` | 0 |
| 50 | `3d3f9016` | 0.0467682704 |
| 51 | `beef740d` | -0.467682272 |
| 52 | `3da9d973` | 0.0829342827 |
| 53 | `bf294c68` | -0.661322117 |
| 54 | `00000000` | 0 |
| 55 | `00000000` | 0 |
| 56 | `bf45c794` | -0.772576571 |
| 57 | `c2a717b4` | -83.5462952 |
| 58 | `3e4ccccd` | 0.200000003 |
| 59 | `3f4ccccd` | 0.800000012 |

Lecture des expressions du PS fourni : [42..45] décalent et normalisent les coordonnées écran pour `fs_img2` ; [46..47] reconstruisent une profondeur par `PS47/(sample(fs_img2).x-PS46)`. La différence à `clip.w`, divisée par `2*VS49`, est clampée pour la transition douce. [50..53] et [56..57] alimentent des termes d'atténuation en fonction de `clip.w` et `q.y`, puis les exponentielles ; [58..59] font le mélange final `0.2*min(exp(...),exp(...))+0.8`. [48..49] et [54..55] sont capturés mais non lus dans ces expressions. `fs_img1` est échantillonnée avec les UV du quad ; son RGB est multiplié par `attr1.rgb`. `fs_img0` est échantillonnée sur trois plans à partir d'attr3/attr4 et pondérée par `abs(d)` ; son canal Y contribue à l'intensité. `attr1.w` module ce résultat avant clamp. La sortie alpha vaut zéro ; l'addition provient du blend One/One observé.

## Textures et dump brut

Les trois descripteurs T# sont identiques sur les 24 draws ; les huit dwords bruts, les adresses et tous les paramètres mip sont dans la trace. Le format Vulkan indiqué est celui calculé par le chemin `ImageInfo` du renderer à partir du descripteur, sans lecture des texels Vulkan.

| Ressource | Adresse guest | Dimensions | GNM data / number | Vulkan | Pitch / tiling | Mips | Taille mip0 / ressource |
|---|---|---|---|---|---|---|---|
| fs_img0 | `0x115ef90000` | 512×512 | 38 BC4 / 0 UNORM | 139 BC4_UNORM_BLOCK | 512 / 13 | 0..9 | 131072 / 177152 |
| fs_img1 | `0x115ee4c000` | 128×128 | 35 BC1 / 9 SRGB | 134 BC1_RGBA_SRGB_BLOCK | 128 / 13 | 0..7 | 8192 / 13312 |
| fs_img2 | `0x1133c10000` | 960×540 | 4 Format32 / 7 FLOAT | 100 R32_SFLOAT | 1024 / 0 | 0 | 2621440 / 2621440 |

Chaque image est 2D, une couche. Pour fs_img2, la disposition mip0 calculée contient une hauteur allouée de 640 et un pitch de 1024 ; ne pas confondre cette allocation avec les dimensions utiles 960×540. Aucun dump de fs_img0/fs_img2 demandé ni effectué. L'identité mémoire de fs_img2 ne prouve pas à elle seule que les octets guest reflètent les écritures GPU ; seul son usage de profondeur dans le shader est décrit ici.

`fs_img1` : une seule copie au draw_idx 0, mip de base 0, offset 0, pitch mip0 128, hauteur mip0 128, taille provenant de `ImageInfo::mips_layout[0]`. `bounded=1 readable=1 written=8192`. Il s'agit de la mémoire guest brute tuilée, **sans désentrelacement ni décodage**. Taille cohérente avec 32×32 blocs BC1 de 8 octets. Ce fichier n'est pas un framebuffer ni une image linéaire validée.

Dump : **8192 octets**, **6538 octets non nuls**, SHA-256 `ff1ba1a4340946ee29498558e2ea563e57c5bae02744cb16d059ac0920f9fd9c`. Le contenu non nul et la taille sont vérifiés par script, pas déduits du seul succès d'ouverture du fichier.

## Build, capture, restauration et revalidation

- Baseline réutilisée : validation C31 du même rasterizer propre (SHA sauvegardé ci-dessous) ; HEAD courant relevé indépendamment, sans modifier la branche.
- [Build diagnostic](../scratch/c33-diagnostic-build.log) : recompilation du rasterizer et liens réussis, `Build and deployment successful!`. Deux builds instrumentés, le second ajoutant PS [58..59] avant l'unique exécution de capture. [SHA du binaire instrumenté](../scratch/c33-instrumented-exe-sha256.json).
- [Runner diagnostic 18 s](../scratch/c33-diagnostic-test-18.log) puis [runtime conservé](../scratch/c33-diagnostic-runtime-18.log) : SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT. Comme en C28/C31, le runner laisse un processus survivant : lancement observé à 23:34:28 UTC et capture à 23:34:59 UTC le 14 novembre (00:34:59 heure de Paris le 15). Les fichiers ont été produits **après les 18 s nominales**, puis bb-probe a été arrêté explicitement via `Get-Process ... | Stop-Process -Force` après vérification de la clôture. Ne pas attribuer la capture aux seules 18 secondes du runner.
- `git checkout --` sur le chemin réel tenté mais refusé : création de `.git/index.lock` interdite dans cet environnement. Restauration alternative depuis la sauvegarde initiale, avec **égalité octet pour octet** vérifiée. Aucune modification de permission ou de l'index Git.
- [Build final](../scratch/c33-final-build.log) : rasterizer effectivement recompilé, liens et déploiement réussis. Les scripts PowerShell de build renvoient 1 malgré le message de succès et les liens terminés, comme déjà constaté en C28 ; l'exécution et les SHA des binaires compilé/déployé complètent cette preuve.
- [Test final 6 s](../scratch/c33-final-test-6.log), [runtime 6 s](../scratch/c33-final-runtime-6.log) : STOPPED_AFTER_TIMEOUT sans crash, mais arrêt avant les SelfTest ; insuffisant pour les compteurs exigés, donc test prolongé justifié.
- [Test final complémentaire 18 s](../scratch/c33-final-test-18.log), [runtime final](../scratch/c33-final-runtime-18.log) : **SelfTest 886**, **full-body 831**, **EngineTest 829/829**, **STOPPED_AFTER_TIMEOUT**. Aucun crash, Guest fault, Fault: ou nouvelle assertion détectés dans les journaux. Processus résiduels arrêtés après chaque test final.
- `git diff --check` réussi ; `git diff --ignore-submodules --exit-code -- gpu/ src/` vide. Le seul statut préexistant de `gpu/` reste le sous-module `gpu/third_party/fsr-vulkan` modifié, préservé. Aucun test natif/viewer supplémentaire : aucun changement natif ni visuel persistant.

SHA-256 source initiale et restaurée : `312f602819d1fcbacd4aac72d11cabb3966260ebbe0e3d91723be5e1e1fef8a6`. Binaire final compilé et déployé : `a886dc4f5d8edb5dfb1ded40a8e1f73e1be1696f51b0bc2da55bbe5826c74795`. Le manifeste identifie explicitement le hash de source instrumentée comme une reconstruction depuis le générateur conservé ; la preuve directe des changements exécutés reste le patch et le SHA du binaire instrumenté.

## Limites et prochaine expérience

Cette étape capture une seule frame, ses ressources et sa géométrie. Elle ne prouve pas le nom d'effet original, le nombre d'émetteurs logiques, le propriétaire PAK ni les transformations d'autres frames. « God rays » désigne la cible demandée ; l'algèbre d'échantillonnage et le blend observés en sont les preuves techniques disponibles. Aucun rendu natif modifié, aucune image générée ou retouchée, aucune nouvelle capture dans `docs/preuves_avancement/`.

Prochaine expérience : désentrelacer puis décoder le mip0 BC1 sRGB en se fondant sur le tiling 13 du renderer ; comparer son contenu aux assets candidats et préparer une reproduction des 24 quads avec les matrices capturées. Garder distincts un asset décodé, une reconstruction viewer et un framebuffer réel. Les fichiers protégés et les preuves antérieures restent intacts. Aucun commit.
