# C116l — Brouillard plein écran PS4 #29

## Hypothèse et critère

Le pixel shader `0x84adaaea` extrait de `bin.psarc` (`OrbShdr`, 616 octets) peut composer le brouillard sur le HDR du menu avec la profondeur native et les constantes exactes du draw 82. Le shader doit se recompiler en SPIR-V 1.5 avec un buffer, deux images et deux samplers, écrire RGBA à la location 0 et produire le marqueur `ADR-007 PS4 #29 fog rendered (1920x1080)` après la fin du travail GPU. La validation finale demande une exécution sans VUID Khronos et une capture du menu. [Trace et constantes C36](C36_FOG_TONEMAP_TRACE.md#brouillard--ps-0x84adaaea-draw-82)

## Interface et composition

| Liaison Vulkan | Ressource | Provenance GCN |
|---|---|---|
| 0 | `ssbo_1`, 72 dwords (288 octets) transférés bit pour bit | V# dans la SRT, offset 12, stride 16, 18 enregistrements |
| 1 | `fs_img0`, vue profondeur D32 du rendu opaque, 1920×1080 | T# `Format32/Float` directement dans `s[0:7]` |
| 2 | `fs_img1`, masque RGBA16F blanc 1×1 | T# dans la SRT, offset 0 |
| 3 | `fs_samp0`, normalisé, au plus proche | S# directement dans `s[8:11]` |
| 4 | `fs_samp1`, normalisé, bilinéaire | S# dans la SRT, offset 8 |

`s[12:13]` pointe sur la SRT de 16 dwords utilisée pendant la recompilation. Le shader emploie `PerVertexKHR`, `BaryCoordKHR` et les deux masques d’entrée `0x0002`. Le format d’export GCN 4 (`ABGR_FP16`) produit une sortie SPIR-V `vec4` de float32 vers l’attachement RGBA16F. L’offset de buffer est fourni par des push constants à zéro.

Après les opaques, la profondeur devient lisible par `#29` et godrays. `#29` réutilise la passe HDR à `LOAD_OP_LOAD` de godrays, sur `r.images[3]` (`R16G16B16A16_SFLOAT`, layout initial et final `SHADER_READ_ONLY_OPTIMAL`). Le blend RGB et alpha utilise `ONE / ONE_MINUS_SRC_ALPHA / ADD`, sans attachement de profondeur. Le layout de profondeur revient en mode attachement avant les particules. Bloom et `#48` lisent ensuite le HDR composé.

Le renderer n’active `#29` que pour le menu ensoleillé avec la chaîne ADR-007 active et le pipeline de brouillard prêt. Dans ce cas, `flags.y = 2` conserve l’éclairage SH et désactive la branche de brouillard dans `temple.frag`, avec un bloc `Push` de 128 octets. Le repli conserve le brouillard par matériau si le shader ou le pipeline `#29` est indisponible. Les tests orthographiques de brouillard et le test d’arête FXAA utilisent des noms de scènes synthétiques explicites pour isoler leur comportement.

## Limites

Le masque `fs_img1` vaut `(1,1,1,1)`. C116m doit fournir le masque de modulation 480×270 produit par `#24` (`0xe743d3d2`). La déprojection utilise les constantes et la pose capturées en C36. La passe vise le menu de référence.

## Validation

```powershell
git diff --check
powershell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1 -Target Native
$env:BB_ADR007_RECOMPILE = '1'
$env:BB_ADR007_TONEMAP = '1'
$env:BB_ADR007_SRT_CAPTURE = (Resolve-Path 'scratch/c116d_3371ae8d_srt.bin').Path
$env:BB_ADR007_FOG_SPIRV_OUTPUT = Join-Path $PWD 'out/gpu/c116l-84adaaea.spv'
powershell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6 -Expect 'ADR-007 PS4 #29 fog rendered (1920x1080)'
& 'C:/msys64/clang64/bin/spirv-val.exe' --target-env vulkan1.2 $env:BB_ADR007_FOG_SPIRV_OUTPUT
& 'C:/msys64/clang64/bin/spirv-dis.exe' $env:BB_ADR007_FOG_SPIRV_OUTPUT
```

Le test d’extraction et de recompilation est exécuté si `bin.psarc` est accessible et si l’une des deux variables ADR-007 vaut `1`. Le build natif, `git diff --check` et la validation statique SPIR-V passent. Le désassemblage confirme les bindings 0 à 4 et les quatre écritures de composantes à la location 0. Les 72 dwords du code correspondent à la table C36.

- Opt-in local avec les deux variables ADR-007, 1222/1222 assertions et sortie 0. Le marqueur `#29` apparaît pendant le rendu du menu avec la texture directe SDL. [Journal opt-in](../out/test-runs/native-85hw108k/runtime.log)
- Natif standard, 1214/1214 assertions et sortie 0. [Journal standard](../out/test-runs/native-e4e63k76/runtime.log)

Pour la session principale, reprendre les variables ci-dessus et exécuter le scénario avec la couche Khronos et la capture du framebuffer.

```powershell
$env:VK_INSTANCE_LAYERS = 'VK_LAYER_KHRONOS_validation'
powershell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 10 -Expect 'ADR-007 PS4 #29 fog rendered (1920x1080)','ADR-007 PS4 #48 -> #51 -> #52 -> #53 FXAA rendered (1920x1080)','zero-readback direct texture active' -Capture
```

Vérifier le verdict du runner et l’absence de VUID ou d’erreur Khronos dans le `runtime.log` qu’il indique. La validation Khronos et la preuve visuelle restent à réaliser dans la session principale.
