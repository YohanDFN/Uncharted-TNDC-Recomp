# C13 — paramètres de feuillage et translucidité originale

Audit du 14 novembre 2026, branche `dev-native`, référence `b8825b7` (C12).
Résultat partiel validé : paramètres numériques conservés par le décodeur natif.
L'implémentation visuelle de la translucidité reste en attente de ses entrées runtime.

## Hypothèse et critère

Hypothèse : les feuilles claires de `title-vine-d` peuvent être corrigées en
restituant un terme de transmission commun aux feuillages du temple.
Critère : relier le matériau PAK à une technique précise, sa réflexion et son
arithmétique GPU, puis établir les données consommées avant de changer le rendu.
L'audit réfute l'application indifférenciée d'un même paramètre aux deux assets.
Il ne démontre pas la cause des feuilles crème de C12.

## Preuves ELF et PAK

Les adresses ELF suivantes sont des offsets virtuels ; pour ces routines du
premier segment, offset fichier = VA + `4000h`. ELF SHA-256 :
`09546f611636dd642fceab51469714e1a7ffd529fa3a009525659902882bad18`.
Les offsets PAK ci-dessous désignent leur **page 0 non relocalisée**.

- ELF `C33AE0..C33AF9` : définition matériau `+20h` = pointeur des paramètres,
  `+34h` = compte, transfert à `C24F40`.
- `C25240..C252AD` : entrée de 24 octets, nom `+0`, données `+8`, compte de
  mots de 4 octets `+10h`. Le compte multiplié par quatre doit égaler la taille
  réfléchie. Ce champ n'est pas un enum de type.
- `C253FD..C2543F` : copie des octets dans le constant buffer ; aucune conversion
  colorimétrique dans cette copie. Un override incompatible utilise le défaut réfléchi.
- `C3324F..C332AC` : noms de features, table `+10h`, compte `+30h`, stride 8.
  Les noms seuls ne prouvent pas une opération d'éclairage.

| Asset | Définition | Paramètres | Effet / clé |
|---|---|---|---|
| `title-vine-d` | `1720B0` | `171FA0`, 9 entrées | `color-bump-specular.fx`, `A8BF805CE93D699C` |
| `menu-temple`, matériau 9 | `1E5FA8` | `1E58D0`, 10 entrées | `leaf-color-bump-specular.fx`, `311816934DD66682` |

Le vine possède les features `BP_AMBIENT_ENVIRONMENT`, `ND_SPECULAR_MASK` et
les textures `g_tColorMap`, `g_tSpecMaskMap`, `g_tNormalMap` (willow).
Ses quatre meshes ont les attributs 0/1/2/3 ; l'attribut 3 contient des vecteurs
signés, avec quatrième composante entre -1 et 1. Aucune couleur vertex n'est
attribuée arbitrairement à ce flux. La sémantique complète reste à établir.

Le matériau 9 du temple ajoute `ND_TRANSPARENCY_1SIDED`, une texture
`g_tTransparencyMap` et deux lightmaps dans ses références d'asset. Son entrée
`1E5990` désigne les données `1748E0` :
`g_cTranslucencyColor_fTranslucencyScale = (0.75, 0.75, 0.75, 1)`.
Le vine ne possède pas cet override. Tous deux ont `_Default_Maya_Color_`
égal à `(0.5,0.5,0.5)` ; son nom ne justifie pas de multiplier l'albedo par ce triplet.

## Technique High et arithmétique GPU

Les binaires GCN sont embarqués dans les PAK : 14 paires code/`OrbShdr` dans
le vine, 71 dans le temple. Les premiers gros blocs sont des variantes de debug.
La technique `High` correspond aux enregistrements de 208 octets suivants :

| Asset | Technique | Code VS | Code PS | Réflexion PS |
|---|---|---|---|---|
| vine, `DefaultFg` | `7A50` | `7798` | `6FEC` | `84D0` |
| leaf, `DefaultBg` | `62DE0` | `628BC` | `62150` | `63A60` |

La réflexion leaf `66B40` relie le paramètre de translucidité au buffer 2,
offset 32, taille 16 ; buffer total 48 octets. Le buffer 2 du vine fait 32 octets
et ne contient pas cette variable. Le shader leaf lit le vec4 à `PS+0538`.
Aux offsets `057C..0584`, `05E0..05EC`, `05F4..05FC`, ses composantes RGB
sont multipliées par W, par les registres lumineux puis par la porte scalaire.
Le sous-terme additionnel décodé est, composante par composante :

```text
deltaRGB = gate * transRGB * transScale * lightRGB * diffuseColorFactor
           * (1 - 0.9 * v3)
```

Ici `gate` est le registre v4 après `05B8..05C4` : 1 si l'entrée uint v4 vaut
zéro, 0 sinon. Le header pixel active frontFace (`1302h`, front_face_all_bits) ;
ceci correspond à une porte de face arrière si le runtime conserve ces registres.
Le binding effectivement soumis reste à observer. `lightRGB` est exactement
`(v14,v9,v1)` avant la fin du shader. `diffuseColorFactor` désigne `(v15,v6,v5)`
à `0568..0574`, soit la texture couleur multipliée par `(1-0.5*S*F)` ; S est
la propriété smoothness remappée, F le facteur angulaire interne v16.
Le facteur `(1-0.9*v3)` emploie la propriété metallic remappée M.
Les noms des remaps sont reliés par réflexion aux paramètres byte0/4 et byte8/12.
La transmission est donc modulée par l'albedo, et non ajoutée comme une couleur
indépendante de la texture. Ces termes ne sont pas remplacés par des grandeurs
du viewer. Le `0.9` est le littéral float32
`BF666666` du code original, pas un réglage visuel choisi.

Le chemin comporte un lobe `saturate(-dot(direction,normal))` à `03A0..03C8`.
Ses données proviennent du buffer 1, octets 248..343, nommé
`g_leGameLightDatabase`, chargé à `0370` après le pointeur à `0314`.
RGB = ses mots 0..2, direction = mots 4..6 ; leur origine runtime n'est pas
encore établie. Le nom ne suffit pas à identifier une lumière solaire.

La réflexion des textures de **cette technique** donne les slots : IBL, normales
monde écran, éclairage diffus écran, couleur, propriété spéculaire, AO dynamique.
Les lightmaps de la définition ne prouvent donc pas leur emploi dans High.
L'addition `+0.5` dans High vine `05F0` porte sur une propriété remappée de
texture ; elle ne prouve pas un wrap sur le produit scalaire normal/lumière.

## Modification et limites

`geometry_preview.h/.cpp` conservent maintenant `material_parameters`, chaque
nom et ses valeurs float32 possédés après destruction des pages. Le sous-ensemble
observé de 1 à 4 composantes est contrôlé : taille, alignement, bornes, compte,
valeurs finies et budgets cumulés. Une entrée non supportée fait échouer la
publication complète sans modifier les anciens résultats ni les données guest.
Il s'agit d'une politique de snapshot, pas du système de types complet original.

Treize assertions ajoutées dans `u2_engine_tests.cpp` vérifient les deux PAK réels,
les tailles scalaire/float2/float3/float4, le zéro signé, la propriété des données,
les bornes exactes et les rejets tardifs atomiques.

**Aucune formule de transmission n'est appliquée au viewer.** `temple.frag`,
`preview_depth.h` et le SPIR-V sont inchangés. Ses SH direct+indirect actuels ne
fournissent ni le bloc runtime de 96 octets ni les ressources écran du shader
original. Ajouter `E(-N)` ou réutiliser sa direction de lumière conventionnelle
inventerait les entrées manquantes. Aucune évolution d'image et aucune nouvelle
capture ne sont revendiquées ; la preuve visuelle C12 reste la référence.

## Validation et reproduction

- `git diff --check` : réussi.
- `powershell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : retour 0,
  deux exécutables compilés/déployés. Avertissements CMake préexistants
  CMP0167, CMP0218 et miniz ; aucune erreur ou warning de compilation.
- `scratch/run_native_test.ps1 6` via PowerShell : `828/828`, Vulkan,
  scène de 33 meshes, sortie 0.
- Ensuite, seul, `scratch/run_test.ps1 30` via PowerShell : SelfTest 886,
  full-body 831, EngineTest `822/822`, `STOPPED_AFTER_TIMEOUT`.
- Aucune faute guest, crash ou nouvelle assertion dans ces journaux. Les deux
  exécutables n'ont pas été lancés simultanément. Logs complets conservés sous
  `scratch/c13-{build,native,hybrid,hybrid-runtime}.log`.

L'[audit PAK et réflexion](preuves_avancement/2026-11-14/c13-material-audit.json)
est reproductible avec `C:/msys64/clang64/bin/python.exe scratch/c13_audit.py`.
Les [extraits ELF](preuves_avancement/2026-11-14/c13-elf-evidence.txt),
[désassemblages High](preuves_avancement/2026-11-14/c13-shader-evidence.txt) et
[résultats des tests](preuves_avancement/2026-11-14/c13-validation.txt) sont conservés.
`scratch/c13-shader-audit.py` extrait les binaires ; le décodeur diagnostic
`scratch/c13-shader-decode.cpp` réutilise le décodeur GCN du dépôt sans modifier
le GPU de production. Commandes : [note de reproduction](preuves_avancement/2026-11-14/c13-shader-method.md).

## Partie 2 — Capture live Pass #21, direction solaire `LIGHT_TABLE_1` et translucidité Vulkan (2026-11-14)

- **Capture live `bb-probe.exe` (Passe #21, `frame_1794683326.txt`)** :
  - `g_leGameLightDatabase` observé sur les 35 draws : `ldb=(89.14 69.86 46.22 1 | 0.06432 -1 0.1766 0)` → chromaticité solaire chaude normalisée `(1.0, 0.7837, 0.5185)` et direction descendante cohérente avec `LIGHT_TABLE_1` `meta+0x58` (`0x60f0+0x18` : `0.06289577, -0.9827445, 0.1739460`).
  - L'inspection de la référence originale (`reference-titre-hybride-2026-11-11.png`) confirme que les feuilles pâles de `title-vine-d` sont déjà crème pâle à l'origine, tandis que `tmp-hanging-vine` (`leaf-color-bump-specular.fx`, `g_cTranslucencyColor_fTranslucencyScale = (0.75, 0.75, 0.75, 1.0)`) rayonne en vert-doré chaud sur ses faces arrière.
- **Implémentation native** :
  - `src/u2_engine/game/loading/level_resources.{h,cpp}` : ajout de `has_sun_direction` et `sun_direction[3]` sur `U2NativeLightTable`, décodés depuis `LIGHT_TABLE_1` `meta+0x58 + 0x18` avec vérifications de bornes, finitude et norme.
  - `src/u2_standalone/vulkan_temple_renderer.h`, `src/u2_standalone/temple_preview.h` et `src/u2_standalone/shaders/temple.frag` : passage de `-lights.sun_direction` dans `toward_light`, propagation de `g_cTranslucencyColor_fTranslucencyScale` via `pc.flags.w`, calcul de `frontSunDot` avant retournement de la normale et ajout de `pc.flags.w * vec3(1.0, 0.7837, 0.5185) * frontSunDot` sur `!gl_FrontFacing`.
  - `src/u2_engine/u2_engine_tests.cpp` : assertions sur `actual.has_sun_direction` pour `menu-temple` et test synthétique `sun_page[192]` pour `meta+0x58` + rejet `NaN`.
- **Validation (build MSYS2 + C13 Partie 2)** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **831/831**, `realtime frame=1 gpu-ms=9.15`, capture `native-menu-temple-c13.png` (SHA-256 `FB2647533127022CD966C17363BAC72834115EE37A47DB692D9F0E305554320C`), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
- **Limites** : la chromaticité solaire utilise la valeur mesurée dans la passe #21 de `bb-probe.exe` et un facteur scalaire ; la teinte RGB complète du paramètre matériel et les termes hémisphériques ciel/sol restent simplifiés.
