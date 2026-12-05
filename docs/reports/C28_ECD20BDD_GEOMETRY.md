# C28 — géométrie et texture PS 0xecd20bdd

Clôture UTC : 2026-11-14T23:08:49.789264+00:00. Branche `dev-native`, HEAD `da0d4454a2b6485fad7172a3dea9c95bd2be1336`. Aucun commit effectué.

## Hypothèse et résultat

Hypothèse falsifiable : les cinq premiers draws du PS exposent six indices et quatre sommets par draw, avec positions float3, couleurs half4 et UV half2 à stride 24 ; le T# de fs_img1 permet une copie bornée de 65 536 octets de mip0 BC1.

Résultat : confirmé sur la capture finale. Exactement cinq draws, VS `0xe1b17168`, PS `0xecd20bdd`, six indices uint16 chacun (`index_type=0`), séquence `0,1,2,0,2,3`, `first_vertex=0`, `index_offset=0`. Trente références capturées, vingt couples distincts (draw, index), quatre sommets par draw ; toutes les lectures portent `readable=1,1,1`. Les doublons sont présents dans la [trace complète](../scratch/c28_quads.log). Les conversions half ont été revérifiées avec `struct.unpack('<e')` à partir des bits enregistrés.

## Descripteurs réellement observés et bornes

Une divergence avec la formulation initiale a été vérifiée : `UserData()[0..11]` ne contient pas les trois V# de sommets. Les ressources VS guest 0, 1, 2 résolvent leurs quatre dwords dans `FlatUserData()[16..19]`, `[20..23]`, `[24..27]` (masque 15). Les ressources 3 et 4 sont spéciales. L'ordre des ressources est celui de `EmitContext::DefineBuffers` ; le GLSL C27 lit les positions, couleurs et UV dans les trois SSBO correspondants. Aucun offset guest n'a été supposé à partir d'un nom.

Chaque V# observé a stride 24, quatre records, taille calculée en 64 bits de 96 octets, type buffer, sans swizzle. Les adresses couleur et UV valent respectivement position +12 et +20 : ce sont des adresses issues des descripteurs capturés, pas des offsets appliqués à l'aveugle. Pour chaque référence, lecture à `base_V# + vertex*24`, de 12, 8 et 4 octets respectivement. Vérification préalable de l'index signé, de la taille du descripteur et de chaque plage.

Le helper refuse les tailles nulles ou supérieures à 65 536, les adresses nulles, les dépassements de l'espace 40 bits et les défauts d'alignement (indices 2/4, attributs 4, image 256). `IsValidGpuMapping` ne contrôle ici que l'espace 40 bits ; `ClampRangeSize` contrôle les VMA guest réellement mappées. `ReadProcessMemory` sur le processus courant, avec vérification de la longueur copiée, contrôle la lisibilité sans déréférencement guest direct. Aucune écriture guest, aucun changement de protection ni pointeur conservé : copie immédiatement consommée dans le draw. Les spans flat et les offsets de SharpFetch sont bornés avant résolution des descripteurs. Voir le [patch temporaire retiré](../scratch/c28-diagnostic.patch).

| Draw | Adresse des 12 octets d'indices | Bases V# position / couleur / UV |
|---|---|---|
| 1 | `0x10161724dc` | `0x1016171b30` / `0x1016171b3c` / `0x1016171b44` |
| 2 | `0x1016172554` | `0x1016171ef0` / `0x1016171efc` / `0x1016171f04` |
| 3 | `0x10161724ac` | `0x10161719b0` / `0x10161719bc` / `0x10161719c4` |
| 4 | `0x101617250c` | `0x1016171cb0` / `0x1016171cbc` / `0x1016171cc4` |
| 5 | `0x10161724f4` | `0x1016171bf0` / `0x1016171bfc` / `0x1016171c04` |

## Constantes VS

Les vingt dwords `[32..51]` sont identiques sur les cinq draws ; bits hex et floats dans la trace. Teinte `[32..35]` : `(1,1,1,1)`. Matrice `[36..51]`, groupée suivant les quatre expressions du GLSL C27 :

| x | y | z | translation |
|---|---|---|---|
| 0.889487982 | 0 | -0.456958413 | 56.1831169 |
| -0.195780903 | 0.903568566 | -0.38109535 | -50.9424477 |
| 0.412893295 | 0.428443491 | 0.803713381 | 44.6532555 |
| 0 | 0 | 0 | 1 |

Cette présentation décrit les expressions du shader ; elle ne fixe aucune convention de caméra ou de viewer.

## Sommets uniques par draw

Valeurs avant les transformations du VS. L'espace de coordonnées et le propriétaire pak ne sont pas établis.

### Draw 1

| Sommet | Position float3 | Couleur float4 | UV float2 |
|---|---|---|---|
| 0 | -71.8272705,35.7237129,-18.1480618 | 0,0,0,0.00172042847 | 0.5,1 |
| 1 | -71.8275146,35.7168388,-18.1442738 | 0,0,0,0.00172042847 | 0.5,0 |
| 2 | -71.8346558,35.7185936,-18.1415386 | 0,0,0,0.00172042847 | 0.625,0 |
| 3 | -71.8344116,35.7254677,-18.1453266 | 0,0,0,0.00172042847 | 0.625,1 |
### Draw 2

| Sommet | Position float3 | Couleur float4 | UV float2 |
|---|---|---|---|
| 0 | -76.1676559,34.2483063,-19.0648613 | 0,0,0,0.00145626068 | 0.75,1 |
| 1 | -76.1562271,34.2486725,-19.0709229 | 0,0,0,0.00145626068 | 0.75,0 |
| 2 | -76.1533279,34.2369919,-19.0661812 | 0,0,0,0.00145626068 | 0.875,0 |
| 3 | -76.1647568,34.2366257,-19.0601196 | 0,0,0,0.00145626068 | 0.875,1 |
### Draw 3

| Sommet | Position float3 | Couleur float4 | UV float2 |
|---|---|---|---|
| 0 | -77.2529068,34.7107582,-16.8914318 | 0,0,0,0.00121116638 | 0.875,1 |
| 1 | -77.2455978,34.7142143,-16.8970242 | 0,0,0,0.00121116638 | 0.875,0 |
| 2 | -77.2404251,34.7060356,-16.8953228 | 0,0,0,0.00121116638 | 1,0 |
| 3 | -77.2477341,34.7025795,-16.8897305 | 0,0,0,0.00121116638 | 1,1 |
### Draw 4

| Sommet | Position float3 | Couleur float4 | UV float2 |
|---|---|---|---|
| 0 | -73.3119583,33.7123375,-19.2377014 | 0,0,0,0.00573348999 | 0.75,1 |
| 1 | -73.316185,33.7196236,-19.239418 | 0,0,0,0.00573348999 | 0.75,0 |
| 2 | -73.3095932,33.7223091,-19.244236 | 0,0,0,0.00573348999 | 0.875,0 |
| 3 | -73.3053665,33.715023,-19.2425194 | 0,0,0,0.00573348999 | 0.875,1 |
### Draw 5

| Sommet | Position float3 | Couleur float4 | UV float2 |
|---|---|---|---|
| 0 | -75.836113,32.4768829,-18.0570278 | 0,0,0,0.00826263428 | 0.125,1 |
| 1 | -75.8382339,32.4666519,-18.0504856 | 0,0,0,0.00826263428 | 0.125,0 |
| 2 | -75.8492661,32.4710541,-18.0471668 | 0,0,0,0.00826263428 | 0.25,0 |
| 3 | -75.8471451,32.4812851,-18.053709 | 0,0,0,0.00826263428 | 0.25,1 |

## Texture

`fs_img1 addr=115f06c000 width=1024 height=128 format=35 tiling=13 base_level=0 readable=1 written=65536`

[Dump brut guest](../scratch/c28_img1_bc1.bin) : exactement 65 536 octets (`1024/4 * 128/4 * 8`), uniquement au premier draw, après validation des dimensions, du format BC1 et du mip de base 0. SHA-256 `104f286cc332b1ff296374dc05f82c3e7260d40f15d031e0e21c90fbd54b0866`.

Limite : `tiling=13`, copie brute à partir de l'adresse du T#, sans désentrelacement ni décodage. Le fichier n'est ni une image linéaire vérifiée, ni un framebuffer. Aucun changement visuel natif/viewer, donc aucune nouvelle preuve framebuffer requise. Les intervalles UV de largeur 1/8 suggèrent des cellules d'atlas ; leur contenu et l'identité de l'effet restent à établir. Les RGB nuls et alphas faibles sont des observations, pas un diagnostic de corruption.

## Exécution et validation

- Build instrumenté final : `powershell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1`, recompilation et liens des deux exécutables, `Build and deployment successful!` dans [journal](../scratch/c28-diagnostic-build-final.log). SHA du binaire instrumenté dans [fichier](../scratch/c28-instrumented-exe-hash.json).
- `powershell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : [runner diagnostic](../scratch/c28-diagnostic-test-final-18.log), [runtime conservé après capture](../scratch/c28-diagnostic-runtime-final.log). Le runner annonce `STOPPED_AFTER_TIMEOUT`, mais son `taskkill` laisse survivre bb-probe. La capture a été constatée à 00:06:15 heure Europe/Paris, pour un processus démarré à 00:05:29, puis le survivant PID 19060 a été arrêté par `Stop-Process -Force`. La capture ne doit donc pas être attribuée aux seules 18 secondes nominales ; délai exact du premier draw non mesuré.
- Deux tentatives intermédiaires conservées : `c28-attempt1-*` (mauvaise interprétation des user data, données de sommets rejetées), `c28-attempt2-*` (décalage dans la liste des ressources, capture de sommets refusée). Elles ont permis de vérifier les offsets de descripteurs ; leurs valeurs ne sont pas utilisées dans les tableaux. Processus PID 30724 et 12372 arrêtés avant relance. Trois exécutions diagnostiques au total, au plus cinq draws ciblés chacune.
- Instrumentation intégralement retirée de `gpu/` par restauration byte à byte de la source initiale. Aucune différence Git dans `vk_rasterizer.cpp`. [Build nettoyé](../scratch/c28-clean-build.log) recompilé, lié et déployé avec succès. Les appels PowerShell de build rendent 1 à l'outil malgré le message de succès et les liens terminés (avertissements CMake sur stderr ; cause du code de retour non établie) ; la validation repose aussi sur l'exécution du binaire nettoyé et l'identité SHA des exécutables compilé/déployé.
- Revalidation `run_test.ps1 18` : [runner final](../scratch/c28-final-test-18.log), [runtime final](../scratch/c28-final-runtime-18.log). SelfTest **886**, full-body **831**, EngineTest **829/829**, **STOPPED_AFTER_TIMEOUT**. Aucun crash, `Guest fault`, `Fault:` ou nouvelle assertion observé. Nettoyage PowerShell des survivants après timeout, vérification qu'aucun bb-probe ne reste.
- `git diff --check` réussi. Source initiale/restaurée et fichiers utiles : [SHA-256](../scratch/c28-sha256.json). Sous-module `gpu/third_party/fsr-vulkan`, `.agents/` et fichiers préexistants préservés. Aucun test natif supplémentaire : aucun changement natif/viewer persistant.

## Limite et prochaine expérience

La capture diagnostique est terminée ; elle n'identifie pas encore le mesh ou l'effet d'origine et ne reproduit pas ces draws en natif. Prochaine expérience : désentrelacement BC1 fondé sur le tiling observé, comparaison avec les textures candidates du pak et corrélation des cellules UV ; aucune attribution `GEOMETRY_1` n'est prouvée par cette capture.
